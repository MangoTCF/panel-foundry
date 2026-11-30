#!/usr/bin/env python3
"""Build and query a catalog of WRSR native GUI calls, text, and resources."""
import argparse
from collections import Counter
from contextlib import closing
from functools import lru_cache
import json
from pathlib import Path
import re
import sqlite3
import struct
from tempfile import TemporaryDirectory

import capstone

from extract_gui import Image, ProfileError, extract


KINDS = {
    "C3D_PANEL2D": "panel",
    "C3D_FONT": "text",
    "C3D_FONTMANAGER": "text",
    "C3D_BITMAP_FONTMANAGER": "text",
    "C3D_LANGUAGE": "language",
    "C3D_INPUT": "input",
    "C3D_XINPUT": "input",
}
EXTRA = {"CreateManagedTexture", "CreateManagedFontBitmap", "GetCurrentAPI"}
LAYOUT_FUNCTIONS = {
    "register_stock_action": "RegisterStockAction",
    "building_toolbar": "BuildBuildingToolbar",
    "main_menu": "BuildMainMenu",
    "load_gui_textures": "LoadGuiTextures",
}
RIP = re.compile(r"\[rip(?: ([+-]) (0x[0-9a-f]+))?\]$")
IMM = re.compile(r"0x[0-9a-f]+$")
TEXT_ARG = re.compile(r"edx, (0x[0-9a-f]+|[0-9]+)$")
PATH = re.compile(rb"[a-zA-Z0-9_./\\%() -]+\.(?:png|dds|bmp|tga|tif|jpg|jpeg|ttf|fnt|btf)$", re.IGNORECASE)
ACTION_ID = re.compile(rb"[a-zA-Z_][a-zA-Z0-9_:-]{2,127}$")


def labels(path):
    data = path.read_bytes()
    count, size, chars = struct.unpack_from(">III", data)
    start = 12 + count * 10
    if len(data) != size or start + chars * 2 != size:
        raise ValueError(f"Unexpected language table {path}")
    for index in range(count):
        text_id, offset, length = struct.unpack_from(">IIH", data, 12 + index * 10)
        if offset + length > chars:
            raise ValueError(f"Text ID {text_id} leaves language table {path}")
        first = start + offset * 2
        yield text_id, data[first:first + length * 2].decode("utf-16-be", errors="replace")


def disassembly(image):
    """Yield individual unwind regions and heuristic ranges for leaf code."""
    start = image.code_start
    end = start + len(image.code_bytes)
    concrete = sorted((low, high) for low, (high, _) in image.ranges.items()
                      if start <= low < high <= end)
    ip = start
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    decoder.skipdata = True
    for low, high in [*concrete, (end, end)]:
        if ip < low:
            yield ip, low, ip, 0, decoder.disasm_lite(image.code_slice(ip, low - ip), ip)
        if max(low, ip) < high:
            first = max(low, ip)
            yield first, high, image.owner(low), 1, decoder.disasm_lite(image.code_slice(first, high - first), first)
        ip = max(high, ip)


def operand_target(operand, following):
    target = RIP.search(operand)
    if target is None:
        return None
    displacement = int(target[2], 16) if target[2] else 0
    return following + displacement * (-1 if target[1] == "-" else 1)


def classify_import(raw):
    if raw.startswith(("??0", "??1")):
        owner = raw[3:].split("@", 1)[0]
        member = owner if raw[2] == "0" else "~" + owner
    else:
        parts = raw.split("@")
        owner = parts[1] if len(parts) > 1 else ""
        member = parts[0].lstrip("?")
    kind = KINDS.get(owner, "resource" if member in EXTRA else None)
    return (kind, f"{owner}::{member}", raw) if kind else None


def scanner(image, gui, label_ids, media):
    imports = {}
    for directory in image.pe.DIRECTORY_ENTRY_IMPORT:
        for entry in directory.imports:
            if entry.name and (details := classify_import(entry.name.decode("ascii"))):
                imports[entry.address - image.pe.OPTIONAL_HEADER.ImageBase] = details

    index = gui["symbols"]
    layout = {index[key]: ("layout", name, name) for key, name in LAYOUT_FUNCTIONS.items() if key in index}
    registration = index.get("register_stock_action")
    rdata = next(section for section in image.pe.sections if section.Name.rstrip(b"\0") == b".rdata")
    rdata_bytes = rdata.get_data()
    rdata_rva = rdata.VirtualAddress

    @lru_cache(maxsize=8192)
    def literals(target):
        offset = target - rdata_rva
        if offset < 0 or offset >= len(rdata_bytes):
            return None, None
        candidate = rdata_bytes[offset:offset + 256]
        end = candidate.find(b"\0")
        if end < 0:
            return None, None
        ascii_value = candidate[:end]
        action = ascii_value.decode("ascii") if ACTION_ID.fullmatch(ascii_value) else None
        if PATH.fullmatch(ascii_value):
            return action, ascii_value.decode("ascii").replace("\\", "/")
        # UTF-16 filenames also appear in data. Code references to text that
        # does not look like a resource path are cataloged through GetString.
        if len(candidate) >= 4 and candidate[1] == 0 and candidate[3] == 0:
            wide = candidate[:len(candidate) // 2 * 2].decode("utf-16-le", errors="replace").split("\0", 1)[0]
            if PATH.fullmatch(wide.encode("ascii", errors="replace")):
                return action, wide.replace("\\", "/")
        return action, None

    engine_calls = []
    direct_calls = []
    regions = []
    thunks = {}
    references = []
    stock_actions = []
    resource_refs = []
    for segment, end, owner, unwind, instructions in disassembly(image):
        regions.append((segment, end, owner, unwind))
        possible_id = None
        possible_action = None
        rax_value = None
        for address, size, mnemonic, operands in instructions:
            following = address + size
            if mnemonic == "mov" and (match := TEXT_ARG.fullmatch(operands)):
                possible_id = (address, int(match[1], 0))
            elif operands.startswith(("edx,", "rdx,", "dx,", "dl,")) and mnemonic not in ("test", "cmp"):
                possible_id = None
            rip = operand_target(operands, following)
            if rip is not None:
                if rip in imports:
                    if mnemonic == "jmp" and address == segment:
                        thunks[address] = rip
                    if mnemonic in ("call", "jmp"):
                        engine_calls.append((address, following, owner, segment, rip, mnemonic, possible_id))
                    else:
                        references.append((address, owner, rip, mnemonic, operands))
                elif mnemonic in ("lea", "mov"):
                    name, resource = literals(rip)
                    if resource:
                        resource_refs.append((address, owner, rip, resource))
                    if mnemonic == "lea" and operands.startswith("rax,"):
                        rax_value = name
            if (operands.startswith(("rax,", "eax,", "ax,", "al,"))
                    and not (mnemonic == "lea" and rip is not None)
                    and mnemonic not in ("test", "cmp")):
                rax_value = None
            if mnemonic == "mov" and operands.startswith("qword ptr [rsp + 0x30],"):
                possible_action = rax_value if operands.endswith(", rax") else None
            if (mnemonic in ("call", "jmp") and IMM.fullmatch(operands)
                    and 0 < int(operands, 16) < image.pe.OPTIONAL_HEADER.SizeOfImage):
                target = int(operands, 16)
                direct_calls.append((address, following, owner, segment, target, mnemonic))
                if target in layout:
                    engine_calls.append((address, following, owner, segment, target, mnemonic, possible_id))
                if target == registration:
                    stock_actions.append((address, owner, possible_action))
            if mnemonic in ("call", "jmp", "ret") or mnemonic.startswith("j"):
                possible_action = possible_id = rax_value = None

    for address, following, owner, segment, target, mnemonic in direct_calls:
        if target in thunks:
            engine_calls.append((address, following, owner, segment, thunks[target], mnemonic, None))
    primitives = {**imports, **layout}
    native_sites = []
    for address, following, owner, segment, target, mnemonic, arg in engine_calls:
        label_id = (arg[1] if arg and address - arg[0] < 64
                    and primitives[target][1].endswith("::GetString") and arg[1] in label_ids else None)
        raw = image.code_slice(address, following - address)
        hookable = mnemonic == "call" and ((len(raw) == 5 and raw[0] == 0xE8)
                                            or (len(raw) == 6 and raw[:2] == b"\xff\x15"))
        native_sites.append((address, following, owner, segment, target, label_id, mnemonic,
                             raw.hex(" "), hookable))

    @lru_cache(maxsize=8192)
    def on_disk(resource):
        path = Path(resource)
        if path.parts and path.parts[0].lower() == "media_soviet":
            path = Path(*path.parts[1:])
        return (not path.is_absolute() and ".." not in path.parts and (media / path).is_file())

    resources = [(address, owner, target, path, on_disk(path))
                 for address, owner, target, path in resource_refs]
    return primitives, native_sites, direct_calls, regions, stock_actions, references, resources


SCHEMA = """
DROP VIEW IF EXISTS components;
DROP VIEW IF EXISTS sites;
DROP TABLE IF EXISTS meta;
DROP TABLE IF EXISTS functions;
DROP TABLE IF EXISTS primitives;
DROP TABLE IF EXISTS native_calls;
DROP TABLE IF EXISTS other_references;
DROP TABLE IF EXISTS calls;
DROP TABLE IF EXISTS labels;
DROP TABLE IF EXISTS localized_text;
DROP TABLE IF EXISTS stock_actions;
DROP TABLE IF EXISTS resource_refs;
DROP TABLE IF EXISTS engine_exports;
CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT);
CREATE TABLE functions (rva INTEGER PRIMARY KEY, end_rva INTEGER, owner INTEGER, has_unwind INTEGER);
CREATE TABLE primitives (rva INTEGER PRIMARY KEY, kind TEXT, name TEXT, symbol TEXT);
CREATE TABLE native_calls (rva INTEGER PRIMARY KEY, return_rva INTEGER, owner INTEGER, segment INTEGER,
                           primitive INTEGER, text_id INTEGER, mnemonic TEXT, bytes TEXT, hookable INTEGER);
CREATE TABLE other_references (rva INTEGER PRIMARY KEY, owner INTEGER, primitive INTEGER, mnemonic TEXT, operands TEXT);
CREATE TABLE calls (rva INTEGER PRIMARY KEY, return_rva INTEGER, owner INTEGER, segment INTEGER,
                    target INTEGER, mnemonic TEXT);
CREATE TABLE localized_text (language TEXT, id INTEGER, text TEXT, PRIMARY KEY (language, id));
CREATE TABLE stock_actions (rva INTEGER PRIMARY KEY, owner INTEGER, id TEXT);
CREATE TABLE resource_refs (rva INTEGER PRIMARY KEY, owner INTEGER, target INTEGER, path TEXT, local_file INTEGER);
CREATE TABLE engine_exports (rva INTEGER, kind TEXT, name TEXT, symbol TEXT PRIMARY KEY);
CREATE INDEX native_owner ON native_calls(owner);
CREATE INDEX native_primitive ON native_calls(primitive);
CREATE INDEX call_target ON calls(target);
CREATE INDEX call_owner ON calls(owner);
CREATE INDEX resource_owner ON resource_refs(owner);
CREATE INDEX locale_id ON localized_text(id);
CREATE INDEX action_text ON stock_actions(id);
CREATE VIEW sites AS
    SELECT c.rva, c.return_rva, c.owner, p.kind, p.name, c.text_id, l.text, c.segment,
           c.bytes, c.hookable, a.id AS action_id
    FROM native_calls AS c JOIN primitives AS p ON p.rva = c.primitive
    LEFT JOIN localized_text AS l ON l.id = c.text_id AND l.language = 'English'
    LEFT JOIN stock_actions AS a ON a.rva = c.rva;
CREATE VIEW components AS
    SELECT owner, count(*) AS sites, sum(hookable) AS hookable,
           sum(kind = 'panel') AS panel_ops, sum(kind = 'input') AS input_ops,
           sum(text IS NOT NULL) AS english_labels, group_concat(DISTINCT action_id) AS action_ids
    FROM sites GROUP BY owner;
"""


def build(game, database):
    image = Image(game / "SOVIET64.exe", [1, 3])
    engine = Image(game / "C3DDLL64.dll", [0])
    try:
        gui = extract(game)
        profile_status = "validated"
    except ProfileError as exc:
        gui = {"symbols": {}, "game": image.build_identity(), "engine": engine.build_identity()}
        profile_status = f"unresolved: {exc}"
        print(f"Cataloging named engine primitives. Adapter profile {profile_status}.")
    media = game / "media_soviet"
    texts = []
    for table in sorted(media.glob("soviet*.btf")):
        locale = table.stem.removeprefix("soviet")
        if locale == "Comments":
            continue
        texts.extend((locale, key, text) for key, text in labels(table))
    english = {key for locale, key, _ in texts if locale == "English"}
    primitives, sites, calls, regions, actions, refs, resources = scanner(image, gui, english, media)
    exports = []
    for entry in engine.pe.DIRECTORY_ENTRY_EXPORT.symbols:
        if entry.name and (details := classify_import(entry.name.decode("ascii"))):
            exports.append((entry.address, *details))

    database.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="gui-catalog-", dir=database.parent) as work:
        replacement = Path(work) / database.name
        with closing(sqlite3.connect(replacement)) as db, db:
            db.executescript(SCHEMA)
            db.executemany("INSERT INTO meta VALUES (?,?)", [
                ("catalog_schema", "2"),
                ("pe_timestamp", hex(image.pe.FILE_HEADER.TimeDateStamp)),
                ("image_base", hex(image.pe.OPTIONAL_HEADER.ImageBase)),
                ("executable_sha256", gui["game"]["sha256"]),
                ("engine_sha256", gui["engine"]["sha256"]),
                ("profile_status", profile_status),
            ])
            db.executemany("INSERT OR IGNORE INTO functions VALUES (?,?,?,?)", regions)
            db.executemany("INSERT INTO primitives VALUES (?,?,?,?)", [(key, *value) for key, value in primitives.items()])
            db.executemany("INSERT OR REPLACE INTO localized_text VALUES (?,?,?)", texts)
            db.executemany("INSERT OR IGNORE INTO native_calls VALUES (?,?,?,?,?,?,?,?,?)", sites)
            db.executemany("INSERT OR IGNORE INTO other_references VALUES (?,?,?,?,?)", refs)
            db.executemany("INSERT OR IGNORE INTO calls VALUES (?,?,?,?,?,?)", calls)
            db.executemany("INSERT OR IGNORE INTO stock_actions VALUES (?,?,?)", actions)
            db.executemany("INSERT OR IGNORE INTO resource_refs VALUES (?,?,?,?,?)", resources)
            db.executemany("INSERT INTO engine_exports VALUES (?,?,?,?)", exports)
            summarize(db)
        replacement.replace(database)


def summarize(db):
    kinds = Counter(dict(db.execute("SELECT kind, COUNT(*) FROM sites GROUP BY kind")))
    components = db.execute("SELECT COUNT(*) FROM components").fetchone()[0]
    labels_count = db.execute("SELECT COUNT(*) FROM sites WHERE text IS NOT NULL").fetchone()[0]
    local_files = db.execute("SELECT COUNT(DISTINCT path) FROM resource_refs WHERE local_file").fetchone()[0]
    actions = db.execute("SELECT COUNT(DISTINCT id) FROM stock_actions").fetchone()[0]
    locales = db.execute("SELECT COUNT(DISTINCT language) FROM localized_text").fetchone()[0]
    print(f"{sum(kinds.values()):,} GUI-related native sites in {components:,} logical code groups.")
    print(", ".join(f"{kind} {number:,}" for kind, number in sorted(kinds.items())))
    print(f"{labels_count:,} statically identified English label lookups, {actions:,} named stock actions, "
          f"{local_files:,} referenced resource paths on disk, and {locales:,} language tables.")


def query(database, args):
    with closing(sqlite3.connect(f"{database.resolve().as_uri()}?mode=ro", uri=True)) as db:
        db.row_factory = sqlite3.Row
        if args.stats:
            summarize(db)
            return
        if args.find is not None:
            rows = db.execute(
                "SELECT s.*, COALESCE(l.text, s.text) AS matching_text "
                "FROM sites AS s LEFT JOIN localized_text AS l ON l.id=s.text_id AND l.language=? "
                "WHERE COALESCE(l.text, s.text) LIKE ? OR s.action_id LIKE ? ORDER BY s.owner, s.rva",
                (args.language, f"%{args.find}%", f"%{args.find}%"),
            )
        elif args.symbol is not None:
            rows = db.execute("SELECT * FROM sites WHERE name LIKE ? OR kind = ? ORDER BY owner, rva",
                              (f"%{args.symbol}%", args.symbol))
        elif args.resource is not None:
            rows = db.execute("SELECT * FROM resource_refs WHERE path LIKE ? ORDER BY path, rva",
                              (f"%{args.resource}%",))
        elif args.callers is not None:
            rows = db.execute("SELECT * FROM calls WHERE target = ? ORDER BY owner, rva", (args.callers,))
        elif args.function is not None:
            rows = db.execute("SELECT * FROM sites WHERE owner = ? OR segment = ? ORDER BY rva",
                              (args.function, args.function))
        elif args.components:
            rows = db.execute("SELECT * FROM components ORDER BY sites DESC, owner")
        else:
            rows = db.execute("SELECT * FROM sites WHERE rva = ?", (args.site,))

        if args.json:
            print(json.dumps([dict(row) for row in rows], indent=2, ensure_ascii=False))
            return
        for row in rows:
            item = dict(row)
            if args.components:
                print(f"{item['owner']:08x}  {item['sites']:5} calls  {item['panel_ops']:4} panel  "
                      f"{item['input_ops']:4} input  {item['english_labels']:4} labels  "
                      f"{item['action_ids'] or ''}")
                continue
            headline = f"{item['owner']:08x}  {item['rva']:08x}"
            if "kind" in item:
                label = item.get("matching_text", item["text"]) or item["action_id"]
                tail = f" [{item['text_id']}] {label}" if item["text_id"] is not None else f" {label or ''}"
                ready = f" bytes={item['bytes']}" if item["hookable"] else ""
                print(f"{headline}  return={item['return_rva']:08x}  {item['kind']:<8} {item['name']}{tail}{ready}")
            elif "path" in item:
                print(f"{headline}  {item['path']}", "(present)" if item["local_file"] else "")
            else:
                print(f"{headline}  {item['mnemonic']} {item['target']:08x}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--db", type=Path, required=True)
    parser.add_argument("--json", action="store_true", help="write query rows as JSON")
    parser.add_argument("--language", default="English", help="language for --find")
    operation = parser.add_mutually_exclusive_group(required=True)
    operation.add_argument("--game", type=Path, help="build from a directory containing SOVIET64.exe")
    operation.add_argument("--find", help="search localized labels and registered stock action IDs")
    operation.add_argument("--symbol", help="search a native primitive or kind such as panel, input, or layout")
    operation.add_argument("--resource", help="search native resource path references")
    operation.add_argument("--callers", type=lambda s: int(s, 0), help="trace stock direct calls to a function RVA")
    operation.add_argument("--function", type=lambda s: int(s, 0), help="show GUI calls in a function or fragment")
    operation.add_argument("--site", type=lambda s: int(s, 0), help="show exact bytes at a GUI call")
    operation.add_argument("--components", action="store_true", help="list native functions by GUI use")
    operation.add_argument("--stats", action="store_true", help="summarize an existing catalog")
    args = parser.parse_args()
    try:
        if args.game:
            build(args.game, args.db)
        else:
            query(args.db, args)
    except (OSError, ValueError, sqlite3.Error, struct.error) as exc:
        parser.exit(1, f"GUI catalog failed: {exc}\n")


if __name__ == "__main__":
    main()
