#!/usr/bin/env python3
"""Resolve the WRSR GUI and relocation adapters for a local game build."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from tempfile import NamedTemporaryFile

import capstone as cs
from capstone import x86_const as x
import pefile

from gui_signatures import FUNCTION_ANCHORS, SITE_ANCHORS, TARGET_GUARDS


ENGINE = "c3ddll64.dll"
IMPORTS = {
    "begin_panel": (ENGINE, "?BeginDraw@C3D_PANEL2D@@QEAAXPEBD_N@Z"),
    "end_panel": (ENGINE, "?EndDraw@C3D_PANEL2D@@QEAAXXZ"),
    "set_panel_color": (ENGINE, "?SetColor@C3D_PANEL2D@@QEAAXAEBVC3DFCOLOR@@@Z"),
    "mouse_position": (ENGINE, "?GetMouseSolid@C3D_INPUT@@QEAA?AVC3DVECTOR3@@XZ"),
    "key_down": (ENGINE, "?GetKeyDown@C3D_INPUT@@QEAA_NH@Z"),
    "key_press": (ENGINE, "?GetKeyPress@C3D_INPUT@@QEAA_NH@Z"),
    "print_all_text": (ENGINE, "?PrintAllTexts@C3D_FONTMANAGER@@QEAAXPEAD@Z"),
    "print_center_unicode": (ENGINE, "?PrintCenterUnicode@C3D_FONTMANAGER@@QEAAXPEAVC3D_FONT@@MMKPEB_WZZ"),
    "print_plain_text": (ENGINE, "?PrintLeftUnicodeNoArg@C3D_FONTMANAGER@@QEAAXPEAVC3D_FONT@@MMKPEB_W@Z"),
    "draw": (ENGINE, "?Draw@C3D_PANEL2D@@QEAAXMMMMM_N@Z"),
    "hit_test": (ENGINE, "?Collision@C3D_PANEL2D@@QEAA_NVC3DVECTOR3@@MM@Z"),
    "get_string": (ENGINE, "?GetString@C3D_LANGUAGE@@QEAAPEA_WH@Z"),
    "set_position": (ENGINE, "?SetPosition@C3D_PANEL2D@@QEAAXAEBVC3DVECTOR3@@@Z"),
    "set_dimensions": (ENGINE, "?SetDimensions@C3D_PANEL2D@@QEAAXMM@Z"),
    "create_managed_texture": (ENGINE, "?CreateManagedTexture@C3D_MIDDLEPOINT@@QEAAPEAVC3DAPI_TEXTURE@@PEBD@Z"),
    "rendering_get_shader": (ENGINE, "?RenderingGetShader@C3D_MIDDLEPOINT@@QEAAPEAVC3DAPI_SHADERS@@XZ"),
    "left_press": (ENGINE, "?GetMouseLeftPressAOff@C3D_INPUT@@QEAA_NXZ"),
    "read_left_press": (ENGINE, "?GetMouseLeftPress@C3D_INPUT@@QEAA_NXZ"),
    "print_left_unicode": (ENGINE, "?PrintLeftUnicode@C3D_FONTMANAGER@@QEAAXPEAVC3D_FONT@@MMKPEB_WZZ"),
    "collision_ray": (ENGINE, "?CollisionRay@C3D_BUILDING@@QEAA_NVC3DVECTOR3@@0PEAH1PEAV2@2_N3333@Z"),
    "collision_bounds": (ENGINE, "?Collision2DBBox@C3D_BUILDING@@QEAA_NVC3DVECTOR3@@PEAH1HH_NM@Z"),
    "random": ("api-ms-win-crt-utility-l1-1-0.dll", "rand"),
}
PROLOGUE_SIZES = {"load_gui_textures": 16, "relocation_click": 16, "transfer_resident": 15, "world_gui": 18}
# These markers follow already anchored instructions. A menu makes repeated
# entries using the same index and buffer calculation.
NEAR_SITES = {
    "main_menu_item_shape": ("main_menu_settings_label_call", 6),
    "main_menu_selection_shape": ("main_menu_end", -31),
}
BETWEEN_SITES = {
    "toolbar_texture": ("toolbar_insert", "toolbar_tooltip"),
    "toolbar_action_id": ("toolbar_texture", "toolbar_tooltip"),
    "toolbar_activate": ("toolbar_tooltip", "toolbar_advance"),
    "toolbar_guidance": ("toolbar_activate", "toolbar_advance"),
}
SCHEMA = 1


class ProfileError(ValueError):
    pass


def require(condition, explanation):
    if not condition:
        raise ProfileError(explanation)


def unique(name, values):
    if len(values) != 1:
        locations = ", ".join(f"0x{value:x}" for value in values[:8]) or "none"
        raise ProfileError(f"{name}: expected one match, found {len(values)} ({locations})")
    return values[0]


class Pattern:
    """Fixed instruction bytes plus wildcarded PC-relative offsets."""
    def __init__(self, recipe):
        self.tokens = [None if token == "??" else int(token, 16) for token in recipe.split()]
        self.fixed = [(i, byte) for i, byte in enumerate(self.tokens) if byte is not None]
        runs = []
        current = bytearray()
        for i, byte in enumerate([*self.tokens, None]):
            if byte is not None:
                current.append(byte)
            elif current:
                runs.append((i - len(current), bytes(current)))
                current.clear()
        self.offset, self.needle = max(runs, key=lambda run: len(run[1]))

    def matches(self, data, offset=0):
        return (0 <= offset <= len(data) - len(self.tokens)
                and all(data[offset + i] == byte for i, byte in self.fixed))

    def find(self, data):
        place = data.find(self.needle)
        while place != -1:
            start = place - self.offset
            if self.matches(data, start):
                yield start
            place = data.find(self.needle, place + 1)


class Image:
    def __init__(self, path, directories):
        self.raw = path.read_bytes()
        self.pe = pefile.PE(data=self.raw, fast_load=True)
        require(self.pe.FILE_HEADER.Machine == 0x8664, f"{path.name}: expected an x86-64 PE")
        self.pe.parse_data_directories(directories=directories)
        self.decoder = cs.Cs(cs.CS_ARCH_X86, cs.CS_MODE_64)
        self.decoder.detail = True
        self.code = next(section for section in self.pe.sections if section.Name.rstrip(b"\0") == b".text")
        self.code_start = self.code.VirtualAddress
        self.code_bytes = self.code.get_data()[:self.code.Misc_VirtualSize]
        self.ranges = {}
        self.ranges_by_owner = {}
        for entry in getattr(self.pe, "DIRECTORY_ENTRY_EXCEPTION", []):
            low, high = entry.struct.BeginAddress, entry.struct.EndAddress
            parent = getattr(entry.unwindinfo, "FunctionEntry", low)
            if low < high:
                self.ranges[low] = (high, parent)
        for low, (high, _) in self.ranges.items():
            self.ranges_by_owner.setdefault(self.owner(low), []).append((low, high))

    def owner(self, start):
        visited = set()
        while start in self.ranges and start not in visited:
            visited.add(start)
            parent = self.ranges[start][1]
            if parent == start:
                return start
            start = parent
        return start

    def code_slice(self, address, length):
        offset = address - self.code_start
        require(0 <= offset <= len(self.code_bytes) - length, f"0x{address:x}: range leaves executable code")
        return self.code_bytes[offset:offset + length]

    def instruction(self, address, mnemonic=None):
        size = min(self.code_start + len(self.code_bytes) - address, 15)
        require(size > 0, f"0x{address:x}: instruction leaves executable code")
        result = next(self.decoder.disasm(self.code_slice(address, size), address, count=1), None)
        require(result and (mnemonic is None or result.mnemonic == mnemonic),
                f"0x{address:x}: expected {mnemonic or 'an instruction'}")
        return result

    def check(self, name, recipe, address):
        pattern = Pattern(recipe)
        require(pattern.matches(self.code_slice(address, len(pattern.tokens))),
                f"{name}: structure changed at 0x{address:x}")

    def find(self, name, recipe, owner=None, low=None, high=None):
        pattern = Pattern(recipe)
        if owner is None:
            return unique(name, [self.code_start + offset for offset in pattern.find(self.code_bytes)
                                 if self.code_start + offset in self.ranges
                                 and self.owner(self.code_start + offset) == self.code_start + offset])
        ranges = self.ranges_by_owner[owner]
        return unique(name, [start + offset for start, end in ranges
                             for offset in pattern.find(self.code_slice(start, end - start))
                             if (low is None or low <= start + offset)
                             and (high is None or start + offset < high)])

    def target(self, address, mnemonic, operand=0):
        instruction = self.instruction(address, mnemonic)
        require(len(instruction.operands) > operand,
                f"0x{address:x}: operand missing for {mnemonic}")
        arg = instruction.operands[operand]
        if (arg.type == x.X86_OP_IMM and instruction.group(cs.CS_GRP_BRANCH_RELATIVE)):
            value = arg.imm
        elif arg.type == x.X86_OP_MEM and arg.mem.base == x.X86_REG_RIP:
            value = instruction.address + instruction.size + arg.mem.disp
        else:
            raise ProfileError(f"0x{address:x}: expected a relative operand in {mnemonic}")
        require(0 < value < self.pe.OPTIONAL_HEADER.SizeOfImage, f"0x{address:x}: target outside image")
        return value

    def displacement(self, address, mnemonic, operand, register):
        instruction = self.instruction(address, mnemonic)
        arg = instruction.operands[operand]
        require(arg.type == x.X86_OP_MEM and arg.mem.base == register and not arg.mem.index,
                f"0x{address:x}: expected member access in {mnemonic}")
        return arg.mem.disp

    def spelling(self, address, spelling):
        wanted = spelling.encode("ascii") + b"\0"
        require(self.pe.get_data(address, len(wanted)) == wanted,
                f"0x{address:x}: wanted native identifier {spelling!r}")

    def data_address(self, address, name, writable):
        section = self.pe.get_section_by_rva(address)
        require(section is not None and not section.Characteristics & 0x20000000,
                f"{name}: address is not in a data section")
        require(bool(section.Characteristics & 0x80000000) == writable,
                f"{name}: unexpected data access flags")

    def build_identity(self):
        return {
            "timestamp": self.pe.FILE_HEADER.TimeDateStamp,
            "image_size": self.pe.OPTIONAL_HEADER.SizeOfImage,
            "image_base": self.pe.OPTIONAL_HEADER.ImageBase,
            "sha256": sha256(self.raw).hexdigest(),
            "text_sha256": sha256(self.code_bytes).hexdigest(),
        }


def extract(game):
    image = Image(game / "SOVIET64.exe", [1, 3])
    engine = Image(game / "C3DDLL64.dll", [0])
    functions = {name: image.find(name, pattern) for name, pattern in FUNCTION_ANCHORS.items()}
    locations = {}
    stolen_sizes = dict(PROLOGUE_SIZES)
    # Resolve independent identities before narrowing the repeated button shapes
    # to the interval belonging to the stock move-out action.
    names = [name for name in SITE_ANCHORS if name not in BETWEEN_SITES] + list(BETWEEN_SITES)
    for name in names:
        owner, offset, size, pattern = SITE_ANCHORS[name]
        if name in NEAR_SITES:
            anchor, delta = NEAR_SITES[name]
            address = locations[anchor] + delta
            image.check(name, pattern, address - offset)
        elif name in BETWEEN_SITES:
            first, last = BETWEEN_SITES[name]
            address = image.find(name, pattern, functions[owner], locations[first], locations[last]) + offset
        else:
            address = image.find(name, pattern, functions[owner]) + offset
        locations[name] = address
        if size:
            stolen_sizes[name] = size

    imports = {}
    for directory in image.pe.DIRECTORY_ENTRY_IMPORT:
        for entry in directory.imports:
            if entry.name:
                key = (directory.dll.decode("ascii").lower(), entry.name.decode("ascii"))
                imports.setdefault(key, []).append(entry.address - image.pe.OPTIONAL_HEADER.ImageBase)
    symbols = {**functions, **locations}
    for name, key in IMPORTS.items():
        symbols[name] = unique(name, imports.get(key, []))

    def end(name):
        return symbols[name] + stolen_sizes[name]

    def target(name, offset, opcode, operand=0):
        return image.target(symbols[name] + offset, opcode, operand)

    def check_flow(name, actual, expected):
        require(actual == expected, f"{name}: expected target 0x{expected:x}, found 0x{actual:x}")

    s = symbols
    check_flow("construction factory call", target("construction_factory_call", 0, "call"), s["construction_factory"])
    s["construction_append"] = target("construction_entry_append_call", 0, "call")
    s["construction_bind"] = target("construction_entry_bind_call", 0, "call")
    s["construction_categories"] = image.instruction(s["construction_category_vector"], "add").operands[1].imm
    check_flow("in-world GUI frame call", target("world_gui_call", 0, "call"), s["world_gui"])
    s["popup_body"] = s["popup_dispatch"] + 14
    stolen_sizes["popup_body"] = 24
    s["popup_body_resume"] = end("popup_body")
    s["popup_default_body"] = target("popup_body", 19, "call")
    check_flow("popup fallback branch", target("popup_body", 13, "je"), s["popup_body"] + 19)
    check_flow("popup callback continuation", target("popup_body", 17, "jmp"), s["popup_body_resume"])
    image.instruction(s["popup_body"] + 15, "call")
    image.instruction(s["popup_body_resume"], "mov")
    s["relocation_resume"] = end("toolbar_insert")
    s["slot_layout"] = s["relocation_resume"] + image.instruction(s["relocation_resume"], "jne").size
    check_flow("toolbar visible count", target("toolbar_insert", 20, "jne"), s["toolbar_advance"])
    check_flow("toolbar visible texture", target("slot_layout", 19, "jl"), s["toolbar_texture"])
    s["texture_manager"] = target("toolbar_texture", 10, "lea", 1)
    s["bind_texture"] = end("toolbar_texture")
    check_flow("toolbar native shader", target("bind_texture", 0, "call"), s["rendering_get_shader"])
    s["stock_action_id"] = target("toolbar_action_id", 12, "lea", 1)
    s["action_id_resume"] = end("toolbar_action_id")
    s["register_stock_action"] = target("toolbar_action_id", 54, "call")
    require(s["register_stock_action"] in image.ranges,
            "register stock action: target is not a native function entry")
    s["toolbar_collision_resume"] = s["toolbar_tooltip"] - 28
    check_flow("toolbar native hit test", target("toolbar_collision_resume", -6, "call"), s["hit_test"])
    s["language"] = target("toolbar_tooltip", 5, "lea", 1)
    s["tooltip_resume"] = end("toolbar_tooltip")
    check_flow("toolbar native tooltip", target("toolbar_tooltip", 12, "call"), s["get_string"])
    s["stock_tool_name"] = target("toolbar_activate", 0, "lea", 1)
    s["find_tool"] = target("toolbar_activate", 10, "call")
    s["click_resume"] = end("toolbar_activate")
    s["draw_slot"] = target("toolbar_activate", -2, "je")
    check_flow("toolbar alternate draw", target("toolbar_activate", -9, "je"), s["draw_slot"])
    check_flow("toolbar button input", target("toolbar_activate", -17, "call"), s["left_press"])
    check_flow("toolbar draw import", target("toolbar_guidance", -6, "call"), s["draw"])
    s["tutorial_flag"] = target("toolbar_guidance", 0, "cmp")
    s["tutorial_tool"] = target("toolbar_guidance", 9, "lea", 1)
    s["tutorial_resume"] = end("toolbar_guidance")
    s["advance_slot"] = target("toolbar_guidance", 7, "je")
    check_flow("toolbar advance continuation", s["toolbar_advance"] - 32, s["advance_slot"])
    s["educated_slot"] = end("toolbar_advance")
    s["after_educated_slot"] = target("toolbar_advance", 8, "jne")
    s["overflow_button"] = target("toolbar_append", 2, "jne")
    check_flow("toolbar overflow fallthrough", end("toolbar_append"), s["overflow_button"])
    s["toolbar_end"] = target("toolbar_append", 11, "je")
    check_flow("main menu dispatch", target("main_menu_dispatch_call", 0, "call"), s["main_menu"])
    s["main_menu_after_workshop_resume"] = end("main_menu_after_workshop")
    check_flow("after Workshop Settings label", s["main_menu_after_workshop_resume"], s["main_menu_settings_label_call"])
    check_flow("after Workshop language", target("main_menu_after_workshop", 6, "lea", 1), s["language"])
    s["menu_canvas_resume"] = end("menu_canvas")
    s["menu_panel"] = target("menu_canvas", 3, "lea", 1)
    check_flow("menu cursor panel start", target("menu_canvas", 12, "call"), s["begin_panel"])
    s["menu_font_manager"] = target("menu_canvas", -13, "lea", 1)
    s["menu_font_shader"] = target("menu_canvas", -20, "lea", 1)
    check_flow("menu font flush", target("menu_canvas", -6, "call"), s["print_all_text"])
    image.check("menu screen dimensions", "66 0f 6e 05 ?? ?? ?? ?? 48 8d 0d ?? ?? ?? ?? 66 0f 6e 0d",
                s["menu_screen_shape"])
    s["menu_width"] = target("menu_screen_shape", 0, "movd", 1)
    s["menu_height"] = target("menu_screen_shape", 15, "movd", 1)
    s["menu_font"] = target("menu_font_shape", 0, "mov", 1)
    s["menu_heading_font"] = target("menu_heading_shape", 15, "mov", 1)
    check_flow("save browser heading font manager", target("menu_heading_shape", 8, "lea", 1), s["menu_font_manager"])
    check_flow("save browser heading renderer", target("menu_heading_shape", 60, "call"), s["print_center_unicode"])
    # Recover the stock front-end panel dimensions and center from the native draw.
    s["menu_column_scale"] = target("menu_column_layout", 0, "movss", 1)
    check_flow("layout canvas panel", target("menu_column_layout", 8, "lea", 1), s["menu_panel"])
    check_flow("layout viewport width", target("menu_column_layout", 15, "movd", 1), s["menu_width"])
    s["menu_column_width"] = target("menu_column_layout", 26, "mulss", 1)
    s["menu_column_size_factor"] = target("menu_column_layout", 58, "mulss", 1)
    s["menu_column_height"] = target("menu_column_layout", 90, "mulss", 1)
    check_flow("menu column height factor", target("menu_column_layout", 103, "mulss", 1), s["menu_column_size_factor"])
    s["menu_column_center_y"] = target("menu_column_layout", 135, "mulss", 1)
    s["menu_column_viewport_factor"] = target("menu_column_factors", 0, "movss", 1)
    s["menu_column_left_offset"] = target("menu_column_factors", 22, "movss", 1)
    check_flow("stock column title scale", target("menu_column_title", 14, "movss", 1), s["menu_column_scale"])
    check_flow("stock column title font", target("menu_column_title", 22, "mov", 1), s["menu_heading_font"])
    s["menu_column_title_y"] = target("menu_column_title", 32, "mulss", 1)
    s["main_menu_resume"] = end("main_menu_end")
    s["main_menu_stock_title_resume"] = end("main_menu_entry")
    s["main_menu_footer"] = s["main_menu_end"] + image.instruction(s["main_menu_end"], "inc").size
    check_flow("main menu shader manager", target("main_menu_footer", 0, "mov", 1), s["texture_manager"])
    check_flow("main menu language instance", target("main_menu_entry", 5, "lea", 1), s["language"])
    check_flow("main menu title import", target("main_menu_entry", 12, "call"), s["get_string"])
    s["main_menu_title_label_call"] = s["main_menu_entry"] + 12
    stolen_sizes["main_menu_title_label_call"] = 6
    check_flow("main menu custom game label import", target("main_menu_custom_game_label_call", 0, "call"), s["get_string"])
    check_flow("main menu settings label import", target("main_menu_settings_label_call", 0, "call"), s["get_string"])
    check_flow("main menu footer font import", target("main_menu_footer_font_call", 0, "call"), s["print_left_unicode"])
    s["format_unicode"] = target("relocation_tooltip_format_call", 0, "call")
    check_flow("relocation language instance", target("relocation_tooltip_format_call", -35, "lea", 1), s["language"])
    s["engine_input"] = target("toolbar_activate", -24, "lea", 1)
    s["gui_scale"] = target("toolbar_scale_ref", 0, "movss", 1)
    s["world_ray_direction"] = target("relocation_world_trace", 0, "movss", 1)
    s["world_engine"] = target("relocation_world_trace", 42, "mov", 1)
    s["building_at_world_point"] = target("relocation_world_fallback", 0, "call")
    s["relocation_highlight"] = target("relocation_highlight_call", 0, "call")
    check_flow("native world collision ray", target("relocation_world_trace", 112, "call"), s["collision_ray"])
    image.spelling(s["stock_tool_name"], "worker_relocate")
    image.spelling(s["stock_action_id"], "building_moveworkers_normal")
    image.spelling(s["tutorial_tool"], "MoveResidents")
    for name in ("texture_manager", "language", "tutorial_flag", "engine_input", "gui_scale",
                 "world_engine", "world_ray_direction", "menu_panel", "menu_width", "menu_height",
                 "menu_font_manager", "menu_font", "menu_heading_font", "menu_column_scale"):
        image.data_address(s[name], name, writable=True)
    for name in ("stock_tool_name", "stock_action_id", "tutorial_tool"):
        image.data_address(s[name], name, writable=False)

    for name in ("menu_column_width", "menu_column_height", "menu_column_size_factor",
                 "menu_column_center_y", "menu_column_title_y", "menu_column_viewport_factor",
                 "menu_column_left_offset"):
        image.data_address(s[name], name, writable=False)

    find_tool_owner = image.owner(s["find_tool"])
    s["tool_record_iterator"] = image.find("tool_record_iterator", TARGET_GUARDS["tool_record_iterator"], find_tool_owner)
    for name, pattern in TARGET_GUARDS.items():
        image.check(name, pattern, s[name])

    offsets, engine_guards = get_offsets(image, engine, s)
    code_guards = collect_code_guards(image, s)
    patches = {}
    for name, size in stolen_sizes.items():
        address = s[name]
        raw = image.code_slice(address, size)
        instructions = list(image.decoder.disasm(raw, address))
        require(sum(inst.size for inst in instructions) == size, f"{name}: overwrite splits an instruction")
        if name in PROLOGUE_SIZES:
            require(not any(inst.group(cs.CS_GRP_BRANCH_RELATIVE) or
                            any(arg.type == x.X86_OP_MEM and arg.mem.base == x.X86_REG_RIP
                                for arg in inst.operands) for inst in instructions),
                    f"{name}: stolen prologue is not position independent")
        patches[name] = {"rva": address, "expected": raw.hex(" "),
                         "resume_rva": address + size}

    return {
        "schema": SCHEMA,
        "game": image.build_identity(),
        "engine": engine.build_identity(),
        "symbols": symbols,
        "offsets": offsets,
        "patches": patches,
        "code_guards": code_guards,
        "engine_guards": engine_guards,
        "structure_sha256": sha256(json.dumps([code_guards, engine_guards], sort_keys=True).encode()).hexdigest(),
    }


def guard(image, name, address, size):
    return {"name": name, "rva": address, "expected": image.code_slice(address, size).hex(" ")}


def collect_code_guards(image, symbols):
    guards = [guard(image, name, symbols[name], len(recipe.split()))
              for name, recipe in sorted(FUNCTION_ANCHORS.items())]
    for name, (_, offset, _, recipe) in sorted(SITE_ANCHORS.items()):
        # Optional consumers verify these call bytes when they install a hook.
        # A mod can claim the inspector's frame call before Panel Foundry starts.
        if name in ("main_menu_dispatch_call", "main_menu_custom_game_label_call", "main_menu_footer_font_call",
                    "main_menu_settings_label_call", "main_menu_item_shape", "world_gui_call"):
            continue
        guards.append(guard(image, name, symbols[name] - offset, len(recipe.split())))
    # Only the three instructions after the label lookup carry the menu record ABI.
    guards.append(guard(image, "main_menu_item_shape", symbols["main_menu_item_shape"],
                        len(SITE_ANCHORS["main_menu_item_shape"][3].split())))
    guards.extend(guard(image, name, symbols[name], len(recipe.split()))
                  for name, recipe in sorted(TARGET_GUARDS.items()))
    return guards


def get_offsets(game, engine, symbols):
    exports = {entry.name.decode("ascii"): entry.address
               for entry in engine.pe.DIRECTORY_ENTRY_EXPORT.symbols if entry.name}
    memory_texture = exports.get("?Load2DFromFileInMemory@C3DAPI_D3D11_TEXTURE@@UEAAHPEAXIHHIW4_C3DFORMAT@@@Z")
    require(memory_texture, "cannot find engine texture memory loader")
    texture_signature = "40 53 55 56 41 56 48 81 ec d8 00 00 00 48 8b 05 ?? ?? ?? ?? 48 33 c4"
    engine.check("texture memory loader", texture_signature, memory_texture)
    symbols["engine_load_icon"] = memory_texture
    measure = exports.get("?CalcRectLeftUnicodeNoArg@C3D_BITMAP_FONT@@UEAA?AUC3DRECT@@MMPEB_W@Z")
    require(measure, "cannot find engine bitmap font measurement export")
    measure_signature = "48 8b c4 53 57 48 81 ec ?? ?? ?? ?? 0f 29 70 d8 0f 29 78 c8 48 8b 05 ?? ?? ?? ??"
    engine.check("bitmap font measurement", measure_signature, measure)
    symbols["engine_measure_label"] = measure
    char_exports = {
        "engine_char_active": ("?GetActCharActive@C3D_INPUT@@QEAA_NXZ", "0f b6 81 ?? ?? ?? ?? c3"),
        "engine_read_char": ("?GetActChar@C3D_INPUT@@QEAA_WXZ", "0f b7 81 ?? ?? ?? ?? c6 81 ?? ?? ?? ?? 00 c3"),
        "engine_consume_key": ("?GetKeyPressOff@C3D_INPUT@@QEAA_NH@Z", "48 63 c2 4c 8b c1 0f b6 8c 08 ?? ?? ?? ?? 42 c6 84 00 ?? ?? ?? ?? 00 0f b6 c1 c3"),
        "engine_keyboard_enabled": ("?GetKeyboardEnabled@C3D_INPUT@@QEAA_NXZ", "0f b6 81 ?? ?? ?? ?? c3"),
        "engine_enable_keyboard": ("?SetKeyboardEnabled@C3D_INPUT@@QEAAX_N@Z", "88 91 ?? ?? ?? ?? c3"),
    }
    char_guards = []
    for name, (export, signature) in char_exports.items():
        address = exports.get(export)
        require(address, f"missing engine export {export}")
        engine.check(name, signature, address)
        symbols[name] = address
        char_guards.append(guard(engine, name, address, len(signature.split())))
    position = exports.get(IMPORTS["set_position"][1])
    dimensions = exports.get(IMPORTS["set_dimensions"][1])
    require(position and dimensions, "cannot find engine panel position and dimension exports")
    width = engine.displacement(dimensions, "movss", 0, x.X86_REG_RCX)
    height_store = dimensions + engine.instruction(dimensions, "movss").size
    height = engine.displacement(height_store, "movss", 0, x.X86_REG_RCX)
    engine.instruction(height_store + engine.instruction(height_store, "movss").size, "ret")
    xy_store = position + engine.instruction(position, "movsd").size
    xy = engine.displacement(xy_store, "movsd", 0, x.X86_REG_RCX)
    z_load = xy_store + engine.instruction(xy_store, "movsd").size
    z_store = z_load + engine.instruction(z_load, "mov").size
    z = engine.displacement(z_store, "mov", 0, x.X86_REG_RCX)
    require(z == xy + 8, "engine panel: position is not a contiguous three-float member")
    engine.instruction(z_store + engine.instruction(z_store, "mov").size, "ret")
    s = symbols
    menu_index = game.displacement(s["main_menu_item_shape"], "movsxd", 1, x.X86_REG_RBX)
    menu_items = game.displacement(s["main_menu_item_shape"] + 7, "lea", 1, x.X86_REG_RBX)
    menu_stride = game.instruction(s["main_menu_item_shape"] + 14, "imul").operands[2].imm
    menu_title = game.displacement(s["main_menu_stock_title_resume"], "lea", 1, x.X86_REG_RBX)
    require((menu_title - menu_items) % menu_stride == 0,
            "main menu: title does not follow an integral number of records")
    engine_guards = [
        *char_guards,
        guard(engine, "texture_memory", memory_texture, len(texture_signature.split())),
        guard(engine, "bitmap_font_measurement", measure, len(measure_signature.split())),
        guard(engine, "panel_dimensions", dimensions, height_store + engine.instruction(height_store).size + 1 - dimensions),
        guard(engine, "panel_position", position, z_store + engine.instruction(z_store).size + 1 - position),
    ]
    offsets = {
        "popup_body_offset": game.displacement(s["popup_body"], "mov", 1, x.X86_REG_RBX),
        "panel_width_offset": width,
        "panel_height_offset": height,
        "panel_position_offset": xy,
        "menu_item_count_offset": menu_index,
        "menu_items_offset": menu_items,
        "menu_item_stride": menu_stride,
        "menu_item_capacity": (menu_title - menu_items) // menu_stride,
        "menu_title_offset": menu_title,
        "menu_pressed_offset": game.displacement(s["main_menu_selection_shape"], "cmp", 0, x.X86_REG_RBX),
        "menu_selected_offset": game.displacement(s["main_menu_selection_shape"] + 15, "cmp", 0, x.X86_REG_RBX),
        "tool_record_stride": game.instruction(s["tool_record_iterator"] + 10, "imul").operands[2].imm,
    }
    return offsets, engine_guards


def header(profile):
    lines = [
        "// Generated by tools/extract_gui.py. Regenerate from the executable being modded.",
        "#pragma once",
        "",
        "namespace wrsr_profile {",
        f"inline constexpr unsigned schema = {profile['schema']};",
    ]
    lines.append(f'inline constexpr char structure_sha256[] = "{profile["structure_sha256"]}";')
    for module in ("game", "engine"):
        for key in ("timestamp", "image_size"):
            name = key if module == "game" else f"engine_{key}"
            lines.append(f"inline constexpr unsigned {name} = 0x{profile[module][key]:x};")
    for name, value in sorted(profile["symbols"].items()):
        lines.append(f"inline constexpr unsigned {name}_rva = 0x{value:x};")
    for name, value in sorted(profile["offsets"].items()):
        lines.append(f"inline constexpr unsigned {name} = 0x{value:x};")
    for name, patch in sorted(profile["patches"].items()):
        expected = ", ".join("0x" + byte for byte in patch["expected"].split())
        lines.append(f"inline constexpr unsigned char {name}_bytes[] = {{{expected}}};")
    lines.append("struct CodeGuard { unsigned rva; const unsigned char* bytes; unsigned size; const char* name; };")
    for table in ("code_guards", "engine_guards"):
        for entry in profile[table]:
            expected = ", ".join("0x" + byte for byte in entry["expected"].split())
            lines.append(f'inline constexpr unsigned char guard_{entry["name"]}[] = {{{expected}}};')
        lines.append(f"inline constexpr CodeGuard {table}[] = {{")
        for entry in profile[table]:
            name = entry["name"]
            lines.append(f'    {{0x{entry["rva"]:x}, guard_{name}, sizeof(guard_{name}), "{name}"}},')
        lines.append("};")
    return "\n".join([*lines, "} // namespace wrsr_profile", ""])


def write_if_changed(path, output):
    path.parent.mkdir(parents=True, exist_ok=True)
    encoded = output.encode("utf-8")
    if not path.is_file() or path.read_bytes() != encoded:
        with NamedTemporaryFile(dir=path.parent, prefix=f".{path.name}.", delete=False) as temp:
            temp.write(encoded)
        Path(temp.name).replace(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--header", type=Path, required=True)
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()
    try:
        require(args.header.resolve() != args.report.resolve(), "header and report must use separate paths")
        profile = extract(args.game)
        write_if_changed(args.header, header(profile))
        write_if_changed(args.report, json.dumps(profile, indent=2, sort_keys=True) + "\n")
    except (OSError, ProfileError, pefile.PEFormatError, KeyError, IndexError) as exc:
        parser.exit(1, f"GUI profile extraction failed: {exc}\n")
    print(f"GUI profile 0x{profile['game']['timestamp']:x}. "
          f"{len(profile['symbols'])} symbols, {len(profile['patches'])} validated patch spans.")


if __name__ == "__main__":
    main()
