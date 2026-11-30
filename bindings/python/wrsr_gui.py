"""In-process Windows x64 bindings for the WRSR native GUI service."""

import ctypes as C
from enum import IntEnum
import traceback

__all__ = [
    "Anchor", "Visibility", "BuildingWindow", "Rect", "Quad", "HitTest",
    "Call", "PopupBody", "MenuFrame", "MenuColumn", "MenuStock", "Gui", "connect", "log",
]

Object = C.c_void_p
UInt = C.c_uint
Int = C.c_int
Size = C.c_size_t
U64 = C.c_uint64
Float = C.c_float


class Anchor(IntEnum):
    BEFORE_RESIDENCE_RELOCATE = 1
    BUILDING_TOOLBAR_END = 2


class Visibility(IntEnum):
    HIDDEN = 0
    DISABLED = 1
    ENABLED = 2


class BuildingWindow(C.Structure):
    _fields_ = [("game", Object), ("window", Object), ("building", Object)]


class Rect(C.Structure):
    _fields_ = [(name, Float) for name in ("x", "y", "z", "width", "height")]


class Quad(C.Structure):
    _fields_ = [
        ("panel", Object), ("u0", Float), ("v0", Float), ("u1", Float), ("v1", Float),
        ("rotation", Float), ("clip", Int),
    ]


class HitTest(C.Structure):
    _fields_ = [
        ("panel", Object), ("x", Float), ("y", Float), ("z", Float),
        ("x_margin", Float), ("y_margin", Float),
    ]


class Call(C.Structure):
    _fields_ = [
        ("integer", U64 * 4), ("vector", (U64 * 2) * 4),
        ("stack_arguments", C.POINTER(U64)), ("result", U64), ("vector_result", U64 * 2),
        ("target", Object),
    ]


class PopupBody(C.Structure):
    """Borrowed popup and stock renderer for the current body callback."""

    _fields_ = [("popup", Object), ("stock_body", C.CFUNCTYPE(None, Object)), ("body_rva", UInt)]


class MenuFrame(C.Structure):
    """Borrowed native menu frame, valid only during the draw callback."""

    _fields_ = [
        ("width", Float), ("height", Float), ("pointer_x", Float), ("pointer_y", Float),
        ("clicked", Int), ("escape_pressed", Int),
        ("fill", C.CFUNCTYPE(None, Float, Float, Float, Float, UInt)),
        ("text", C.CFUNCTYPE(None, Float, Float, UInt, C.c_wchar_p)),
    ]


class MenuStock(IntEnum):
    PAPER = 0
    COLUMN = 1
    PREVIOUS = 2
    NEXT = 3
    DECREASE = 4
    INCREASE = 5


class MenuColumn(C.Structure):
    _fields_ = [(name, Float) for name in ("x", "y", "width", "height", "heading_y", "content_y")]


_MenuDraw = C.CFUNCTYPE(None, Object, C.POINTER(MenuFrame))
_ButtonState = C.CFUNCTYPE(Int, Object, C.POINTER(BuildingWindow))
_ButtonTooltip = C.CFUNCTYPE(Object, Object, C.POINTER(BuildingWindow))
_ButtonActivate = C.CFUNCTYPE(None, Object, C.POINTER(BuildingWindow))
_MenuLabel = C.CFUNCTYPE(Object, Object, Object)
_MenuActivate = C.CFUNCTYPE(None, Object, Object)
_MenuCount = C.CFUNCTYPE(UInt, Object, Object)
_MenuItemLabel = C.CFUNCTYPE(Object, Object, Object, UInt)
_MenuItemActivate = C.CFUNCTYPE(None, Object, Object, UInt)
_DrawHook = C.CFUNCTYPE(Int, Object, UInt, C.POINTER(Quad))
_HitHook = C.CFUNCTYPE(Int, Object, UInt, C.POINTER(HitTest))
_LabelHook = C.CFUNCTYPE(Object, Object, UInt, Int, Object)
_CallHook = C.CFUNCTYPE(Int, Object, UInt, C.POINTER(Call))
_PopupBodyHook = C.CFUNCTYPE(Int, Object, C.POINTER(PopupBody))
_Log = C.CFUNCTYPE(None, C.c_char_p)


class _Button(C.Structure):
    _fields_ = [
        ("id", C.c_char_p), ("icon_path", C.c_char_p), ("priority", Int), ("user", Object),
        ("state", _ButtonState), ("tooltip", _ButtonTooltip), ("activate", _ButtonActivate),
    ]


class _MenuEntry(C.Structure):
    _fields_ = [
        ("id", C.c_char_p), ("priority", Int), ("user", Object),
        ("label", _MenuLabel), ("activate", _MenuActivate),
    ]


class _MenuPage(C.Structure):
    _fields_ = [
        ("id", C.c_char_p), ("user", Object), ("title", _MenuLabel), ("item_count", _MenuCount),
        ("item_label", _MenuItemLabel), ("activate", _MenuItemActivate),
    ]


class _Api(C.Structure):
    _fields_ = [
        ("size", Size),
        ("add_button", C.CFUNCTYPE(Int, Int, C.POINTER(_Button))),
        ("hook_draw", C.CFUNCTYPE(Int, UInt, _DrawHook, Object)),
        ("hook_hit_test", C.CFUNCTYPE(Int, UInt, _HitHook, Object)),
        ("hook_label", C.CFUNCTYPE(Int, UInt, _LabelHook, Object)),
        ("draw", C.CFUNCTYPE(None, C.POINTER(Quad))),
        ("hit_test", C.CFUNCTYPE(Int, C.POINTER(HitTest))),
        ("get_rectangle", C.CFUNCTYPE(None, Object, C.POINTER(Rect))),
        ("set_rectangle", C.CFUNCTYPE(None, Object, C.POINTER(Rect))),
        ("hook_call", C.CFUNCTYPE(Int, UInt, C.POINTER(C.c_ubyte), Size, _CallHook, Object)),
        ("add_main_menu_entry", C.CFUNCTYPE(Int, C.POINTER(_MenuEntry))),
        ("add_main_menu_page", C.CFUNCTYPE(Int, C.POINTER(_MenuPage))),
        ("open_main_menu_page", C.CFUNCTYPE(Int, C.c_char_p)),
        ("close_main_menu_page", C.CFUNCTYPE(None)),
        ("hook_popup_body", C.CFUNCTYPE(Int, UInt, _PopupBodyHook, Object)),
    ]


class _MenuApi(C.Structure):
    _fields_ = [
        ("size", Size),
        ("add_after_workshop", C.CFUNCTYPE(Int, C.POINTER(_MenuEntry))),
        ("add_canvas", C.CFUNCTYPE(Int, C.c_char_p, _MenuDraw, Object)),
    ]


_EditTool = C.CFUNCTYPE(Int, C.c_char_p, C.c_char_p, C.c_char_p)


class _MenuStyleApi(C.Structure):
    _fields_ = [
        ("size", Size),
        ("draw", C.CFUNCTYPE(Int, Int, Float, Float, Float, Float, UInt)),
        ("heading", C.CFUNCTYPE(Int, Float, Float, C.c_wchar_p)),
        ("main_menu_column", C.CFUNCTYPE(Int, C.POINTER(MenuColumn))),
    ]


_STYLE_METHODS = {
    "draw_menu_stock": "draw",
    "menu_heading": "heading",
    "main_menu_column": "main_menu_column",
}


class _ConstructionApi(C.Structure):
    _fields_ = [("size", Size), ("move_tool", _EditTool), ("add_stock_tool", _EditTool)]


class _LocaleApi(C.Structure):
    _fields_ = [("size", Size), ("is_russian", C.CFUNCTYPE(Int))]


# Native registration outlives every Gui wrapper or script module reference.
_registrations = []
_default_gui = None


def _narrow(value):
    encoded = value.encode("utf-8")
    if not encoded or b"\0" in encoded:
        raise ValueError("expected a nonempty string without NUL")
    return encoded


def _unsigned(value):
    if not isinstance(value, int) or not 0 <= value <= 0xffffffff:
        raise ValueError("expected a 32-bit unsigned integer")
    return value


class _BorrowedText:
    def __init__(self, *, process_lifetime=False):
        self.buffer = None
        self.cache = {} if process_lifetime else None

    def store(self, value):
        if value is None:
            return None
        if not isinstance(value, str) or "\0" in value:
            raise ValueError("label must be a string without NUL, or None")
        if self.cache is not None and value in self.cache:
            return C.addressof(self.cache[value])
        if C.sizeof(C.c_wchar) == 2:
            units = len(value.encode("utf-16-le")) // 2
        else:
            units = len(value)
        self.buffer = C.create_unicode_buffer(value, units + 1)
        if self.cache is not None:
            self.cache[value] = self.buffer
        return C.addressof(self.buffer)


def _protect(gui, label, fallback, callback):
    reported = False

    def handle(*args):
        nonlocal reported
        try:
            return callback(*args)
        except BaseException:
            if not reported:
                reported = True
                gui.log(f"{label}: {traceback.format_exc()}")
            return fallback

    return handle


class Gui:
    """A versioned GUI service inside this game process."""

    def __init__(self, address, logger_address=0, menu_address=0, construction_address=0,
                 locale_address=0, style_address=0):
        if not address:
            raise RuntimeError("WRSR GUI service v1 is unavailable")
        self._api = _Api.from_address(address)
        self._size = self._api.size
        if self._size < C.sizeof(Size):
            raise RuntimeError("WRSR GUI service v1 has an invalid method table")
        self._logger = _Log(logger_address) if logger_address else None
        menu = _MenuApi.from_address(menu_address) if menu_address else None
        self._menu = menu if menu and menu.size >= C.sizeof(_MenuApi) else None
        construction = _ConstructionApi.from_address(construction_address) if construction_address else None
        self._construction = construction if construction and construction.size >= C.sizeof(_ConstructionApi) else None
        locale = _LocaleApi.from_address(locale_address) if locale_address else None
        self._locale = locale if locale and locale.size >= C.sizeof(_LocaleApi) else None
        style = _MenuStyleApi.from_address(style_address) if style_address else None
        self._style = style if style and style.size >= C.sizeof(_MenuStyleApi) else None

    def supports(self, name):
        """Report whether the provider exposes the named ABI method."""
        if name in ("add_after_workshop", "add_canvas"):
            return bool(self._menu and getattr(self._menu, name))
        if name in ("move_tool", "add_stock_tool"):
            return bool(self._construction and getattr(self._construction, name))
        if name == "is_russian":
            return bool(self._locale and self._locale.is_russian)
        if name in _STYLE_METHODS:
            return bool(self._style and getattr(self._style, _STYLE_METHODS[name]))
        for field, field_type in _Api._fields_[1:]:
            if field == name:
                end = getattr(_Api, name).offset + C.sizeof(field_type)
                return end <= self._size and bool(getattr(self._api, name))
        return False

    def _method(self, name):
        if not self.supports(name):
            raise NotImplementedError(f"WRSR GUI provider does not expose {name}")
        if name in _STYLE_METHODS:
            return getattr(self._style, _STYLE_METHODS[name])
        api = self._menu if name in ("add_after_workshop", "add_canvas") else self._api
        return getattr(api, name)

    def main_menu_column(self):
        """Return stock menu bounds in a canvas callback, or None outside it."""
        bounds = MenuColumn()
        return bounds if self._method("main_menu_column")(C.byref(bounds)) else None

    def draw_menu_stock(self, kind, x, y, width, height, tint=0xffffffff):
        """Draw a MenuStock graphic during a canvas callback."""
        return bool(self._method("draw_menu_stock")(MenuStock(kind), x, y, width, height, tint))

    def menu_heading(self, center_x, y, text):
        """Draw a centered stock heading during a canvas callback."""
        return bool(self._method("menu_heading")(center_x, y, text))

    def log(self, message):
        if self._logger:
            self._logger(str(message).encode("utf-8", errors="backslashreplace").replace(b"\0", b"\\0"))

    def _register(self, method, obj, *prefix):
        if not method(*prefix, C.byref(obj)):
            return False
        _registrations.append(obj)
        return True

    def add_toolbar_button(self, anchor, id, icon_path, tooltip, activate, *, state=None, priority=0):
        """Register a button. Callbacks receive a BuildingWindow for this frame."""
        borrowed = _BorrowedText()
        tip = _ButtonTooltip(_protect(
            self, id, None, lambda _, window: borrowed.store(tooltip(window.contents))
        ))
        active = _ButtonActivate(_protect(
            self, id, None, lambda _, window: activate(window.contents)
        ))
        visible = (_ButtonState(_protect(
            self, id, Visibility.HIDDEN, lambda _, window: Visibility(state(window.contents))
        )) if state is not None else _ButtonState())
        button = _Button(_narrow(id), _narrow(icon_path), priority, None, visible, tip, active)
        return self._register(self._method("add_button"), button, Anchor(anchor))

    def add_main_menu_entry(self, id, label, activate, *, priority=0, after_workshop=False):
        """Register a stock main menu entry. Label and activation receive the game handle."""
        borrowed = _BorrowedText()
        text = _MenuLabel(_protect(self, id, None, lambda _, game: borrowed.store(label(game))))
        active = _MenuActivate(_protect(self, id, None, lambda _, game: activate(game)))
        method = "add_after_workshop" if after_workshop else "add_main_menu_entry"
        return self._register(self._method(method), _MenuEntry(
            _narrow(id), priority, None, text, active
        ))

    def add_main_menu_page(self, id, title, item_count, item_label, activate):
        """Register a native subpage. Item callbacks receive game handle and zero-based index."""
        title_text, item_text = _BorrowedText(), _BorrowedText()
        return self._register(self._method("add_main_menu_page"), _MenuPage(
            _narrow(id), None,
            _MenuLabel(_protect(self, id, None, lambda _, game: title_text.store(title(game)))),
            _MenuCount(_protect(self, id, 0, lambda _, game: _unsigned(item_count(game)))),
            _MenuItemLabel(_protect(
                self, id, None, lambda _, game, index: item_text.store(item_label(game, index))
            )),
            _MenuItemActivate(_protect(self, id, None, lambda _, game, index: activate(game, index))),
        ))

    def add_canvas(self, id, draw):
        """Register a scene rendered by draw(frame). Open it like a native page."""
        name = _narrow(id)
        bridge = _MenuDraw(_protect(self, id, None, lambda _, frame: draw(frame.contents)))
        if not self._method("add_canvas")(name, bridge, None):
            return False
        _registrations.append((name, bridge))
        return True

    def move_tool(self, category, tool, before=None):
        """Queue a reorder when the native compact construction palette is built."""
        if not self.supports("move_tool"):
            return False
        return bool(self._construction.move_tool(_narrow(category), _narrow(tool), _narrow(before) if before else None))

    def add_stock_tool(self, category, tool, before=None):
        """Queue a stock tool in another native category."""
        if not self.supports("add_stock_tool"):
            return False
        return bool(self._construction.add_stock_tool(_narrow(category), _narrow(tool), _narrow(before) if before else None))

    def is_russian(self):
        """Read the effective game language on the GUI thread."""
        return self.supports("is_russian") and bool(self._locale.is_russian())

    def open_main_menu_page(self, id):
        return bool(self._method("open_main_menu_page")(_narrow(id)))

    def close_main_menu_page(self):
        self._method("close_main_menu_page")()

    def hook_draw(self, return_rva, callback):
        """Edit a live Quad and return True to run the draw, or False to omit it."""
        bridge = _DrawHook(_protect(
            self, "draw hook", True, lambda _, rva, quad: bool(callback(rva, quad.contents))
        ))
        return self._install(self._method("hook_draw"), (_unsigned(return_rva),), bridge)

    def hook_hit_test(self, return_rva, callback):
        """Edit a live HitTest and return True to run the stock hit test."""
        bridge = _HitHook(_protect(
            self, "hit test hook", True, lambda _, rva, hit: bool(callback(rva, hit.contents))
        ))
        return self._install(self._method("hook_hit_test"), (_unsigned(return_rva),), bridge)

    def hook_label(self, return_rva, callback):
        """Return replacement text or None to preserve the current native label.

        The game may retain label pointers. Use a finite set of replacement
        strings, with frame-dependent text reserved for composed menu items.
        """
        borrowed = _BorrowedText(process_lifetime=True)
        bridge = _LabelHook(_protect(
            self, "label hook", None,
            lambda _, rva, text_id, original: borrowed.store(
                callback(rva, text_id, C.wstring_at(original) if original else None)
            ),
        ))
        return self._install(self._method("hook_label"), (_unsigned(return_rva),), bridge)

    def hook_call(self, call_rva, expected, callback):
        """Edit register/stack arguments. Return True to call stock or False to substitute a result."""
        if not isinstance(expected, bytes) or len(expected) not in (5, 6):
            raise ValueError("expected must be the five or six original instruction bytes")
        original_bytes = (C.c_ubyte * len(expected)).from_buffer_copy(expected)
        bridge = _CallHook(_protect(
            self, "native call hook", True, lambda _, rva, call: bool(callback(rva, call.contents))
        ))
        return self._install(
            self._method("hook_call"), (_unsigned(call_rva), original_bytes, len(expected)), bridge
        )

    def hook_popup_body(self, body_rva, callback):
        """Handle a PopupBody, or return True to continue to native processing.

        Use zero to match the whole shared renderer. Return False if you call
        body.stock_body(body.popup) yourself.
        """
        bridge = _PopupBodyHook(_protect(
            self, "popup body hook", True, lambda _, body: bool(callback(body.contents))
        ))
        return self._install(self._method("hook_popup_body"), (_unsigned(body_rva),), bridge)

    def _install(self, method, args, bridge):
        if not method(*args, bridge, None):
            return False
        _registrations.append(bridge)
        return True

    def draw(self, quad):
        """Invoke the stock renderer directly from a GUI callback."""
        self._method("draw")(C.byref(quad))

    def hit_test(self, hit):
        return bool(self._method("hit_test")(C.byref(hit)))

    def get_rectangle(self, panel):
        result = Rect()
        self._method("get_rectangle")(panel, C.byref(result))
        return result

    def set_rectangle(self, panel, rect):
        self._method("set_rectangle")(panel, C.byref(rect))


def connect():
    """Return the in-game service. A normal Python shell has no game service."""
    global _default_gui
    if _default_gui is None:
        try:
            import _wrsr_gui_host as host
        except ImportError as error:
            raise RuntimeError("start scripts through the WRSR GUI Python TesmioLoader plugin") from error
        _default_gui = Gui(
            host.api_address, host.logger_address, getattr(host, "menu_api_address", 0),
            getattr(host, "construction_api_address", 0), getattr(host, "locale_api_address", 0),
            getattr(host, "menu_style_address", 0),
        )
    return _default_gui


def log(message):
    """Write to tesmioloader.log with the Python plugin prefix."""
    connect().log(message)
