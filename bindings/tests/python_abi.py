"""Compare ctypes to the canonical C ABI and exercise registered callbacks."""

import ctypes as C
import gc
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "python"))
import wrsr_gui as gui


def snake(name):
    return re.sub(r"[A-Z]", lambda match: "_" + match[0].lower(), name)


def c_layout(c_report):
    types = {
        "WrsrGuiBuildingWindow": gui.BuildingWindow,
        "WrsrGuiButton": gui._Button,
        "WrsrGuiMenuEntry": gui._MenuEntry,
        "WrsrGuiMenuPage": gui._MenuPage,
        "WrsrGuiMenuFrame": gui.MenuFrame,
        "WrsrGuiMenuApi": gui._MenuApi,
        "WrsrGuiMenuColumn": gui.MenuColumn,
        "WrsrGuiMenuStyleApi": gui._MenuStyleApi,
        "WrsrGuiRect": gui.Rect,
        "WrsrGuiQuad": gui.Quad,
        "WrsrGuiHitTest": gui.HitTest,
        "WrsrGuiCall": gui.Call,
        "WrsrGuiPopupBody": gui.PopupBody,
        "WrsrGuiApi": gui._Api,
    }
    received = set()
    for line in c_report.read_text().splitlines():
        row, expected = line.split()
        name, _, field = row.partition(".")
        if name not in types:
            continue
        cls = types[name]
        actual = getattr(cls, snake(field)).offset if field else C.sizeof(cls)
        assert int(expected) == actual, (line, actual)
        received.add(row)
    expected = {
        row
        for name, cls in types.items()
        for row in (name, *(f"{name}.{n}" for n, _ in cls._fields_))
    }
    assert len(received) == len(expected)


def fake_client():
    captured = {}
    messages = []
    api = gui._Api()
    api.size = C.sizeof(api)
    types = dict(api._fields_)

    def capture(name, descriptor):
        # Like the DLL, copy raw field values without retaining Python objects.
        captured[name] = C.string_at(descriptor, C.sizeof(descriptor.contents))
        return 1

    api.add_button = types["add_button"](lambda anchor, obj: capture("button", obj))
    api.add_main_menu_entry = types["add_main_menu_entry"](lambda obj: capture("entry", obj))
    api.add_main_menu_page = types["add_main_menu_page"](lambda obj: capture("page", obj))
    api.open_main_menu_page = types["open_main_menu_page"](lambda id: id == b"test.page")
    api.close_main_menu_page = types["close_main_menu_page"](lambda: messages.append("close"))

    def call_hook(rva, expected, length, bridge, _):
        assert rva == 0x100 and C.string_at(expected, length) == b"\xe8\x01\x02\x03\x04"
        captured["call"] = C.cast(bridge, gui.Object).value
        return 1

    def label_hook(rva, bridge, _):
        captured["label"] = C.cast(bridge, gui.Object).value
        return 1

    def popup_body_hook(rva, bridge, _):
        captured[f"popup:{rva}"] = C.cast(bridge, gui.Object).value
        return 1

    api.hook_call = types["hook_call"](call_hook)
    api.hook_label = types["hook_label"](label_hook)
    api.hook_popup_body = types["hook_popup_body"](popup_body_hook)
    log = gui._Log(lambda message: messages.append(message.decode("utf-8")))
    client = gui.Gui(C.addressof(api), C.cast(log, gui.Object).value)

    assert client.add_toolbar_button(
        gui.Anchor.BUILDING_TOOLBAR_END, "test.button", "editor/test.png",
        lambda window: "Tooltip 😀", lambda window: messages.append(f"building {window.building}"),
        state=lambda window: gui.Visibility.DISABLED,
    )

    def fail(_):
        raise RuntimeError("expected exception")

    assert client.add_main_menu_entry("test.entry", lambda _: "Menu item", fail)
    assert client.add_main_menu_page("test.page", lambda _: "Page", lambda _: 2,
                                     lambda _, index: f"Plugin {index}", lambda _, i: messages.append(i))
    assert client.open_main_menu_page("test.page")
    assert not client.open_main_menu_page("unknown.page")
    client.close_main_menu_page()

    def redirect(rva, frame):
        frame.integer[0] = 14
        frame.target = 0x246
        return True

    assert client.hook_call(0x100, b"\xe8\x01\x02\x03\x04", redirect)
    assert client.hook_label(0x100, lambda rva, id, original: f"{original} {id}")
    assert client.supports("hook_popup_body")

    def handle_popup(body):
        assert body.body_rva == 0x123
        body.stock_body(body.popup)
        return False

    assert client.hook_popup_body(0, handle_popup)
    assert client.hook_popup_body(0x123, lambda body: True)
    api.size = gui._Api.hook_popup_body.offset
    old_client = gui.Gui(C.addressof(api))
    assert old_client.supports("hook_label")
    assert not old_client.supports("hook_popup_body")
    try:
        old_client.hook_popup_body(0, handle_popup)
    except NotImplementedError:
        pass
    else:
        raise AssertionError("optional popup hook dispatched on an old provider")

    assert not client.supports("draw")
    try:
        client.draw(gui.Quad())
    except NotImplementedError:
        pass
    else:
        raise AssertionError("unavailable native method dispatched")

    del client
    gc.collect()

    button = gui._Button.from_buffer_copy(captured["button"])
    entry = gui._MenuEntry.from_buffer_copy(captured["entry"])
    page = gui._MenuPage.from_buffer_copy(captured["page"])
    window = gui.BuildingWindow(12, 34, 56)
    assert button.state(None, C.byref(window)) == gui.Visibility.DISABLED
    assert C.wstring_at(button.tooltip(None, C.byref(window))) == "Tooltip 😀"
    button.activate(None, C.byref(window))
    assert C.wstring_at(entry.label(None, 17)) == "Menu item"
    entry.activate(None, 17)
    entry.activate(None, 17)
    assert C.wstring_at(page.title(None, 17)) == "Page"
    assert page.item_count(None, 17) == 2
    assert C.wstring_at(page.item_label(None, 17, 1)) == "Plugin 1"
    page.activate(None, 17, 0)

    call = gui.Call()
    bridge = gui._CallHook(captured["call"])
    assert bridge(None, 0x100, C.byref(call))
    assert call.integer[0] == 14 and call.target == 0x246

    stock = C.create_unicode_buffer("Stock")
    bridge = gui._LabelHook(captured["label"])
    first = bridge(None, 0x100, 3, C.addressof(stock))
    second = bridge(None, 0x100, 4, C.addressof(stock))
    assert C.wstring_at(first) == "Stock 3"
    assert C.wstring_at(second) == "Stock 4"

    calls = []
    stock_body = dict(gui.PopupBody._fields_)["stock_body"](calls.append)
    body = gui.PopupBody(56, stock_body, 0x123)
    whole_family = gui._PopupBodyHook(captured["popup:0"])
    one_body = gui._PopupBodyHook(captured["popup:291"])
    assert whole_family(None, C.byref(body)) == 0 and calls == [56]
    assert one_body(None, C.byref(body)) == 1 and calls == [56]

    assert messages[0:2] == ["close", "building 56"], messages
    assert "expected exception" in messages[2], messages
    assert messages[3:] == [0], messages


def menu_style():
    api = gui._Api()
    api.size = C.sizeof(api)
    client = gui.Gui(C.addressof(api))
    assert not client.supports("main_menu_column")

    style = gui._MenuStyleApi()
    style.size = C.sizeof(style)
    calls = []
    types = dict(gui._MenuStyleApi._fields_)

    @types["main_menu_column"]
    def column(out):
        out[0] = gui.MenuColumn(120, 260, 340, 430, 280, 306)
        return 1

    @types["draw"]
    def draw(*args):
        calls.append(args)
        return 1

    @types["heading"]
    def heading(*args):
        calls.append(args)
        return 1

    style.main_menu_column = column
    style.draw = draw
    style.heading = heading
    client = gui.Gui(C.addressof(api), style_address=C.addressof(style))
    bounds = client.main_menu_column()
    assert bounds.content_y == 306
    assert client.draw_menu_stock(gui.MenuStock.COLUMN, bounds.x, bounds.y, bounds.width, bounds.height)
    assert client.menu_heading(bounds.x + bounds.width / 2, bounds.heading_y, "Title")
    assert calls == [(1, 120, 260, 340, 430, 0xffffffff), (290, 280, "Title")]


if __name__ == "__main__":
    c_layout(Path(sys.argv[1]))
    fake_client()
    menu_style()
    print("C, C++, Rust and Python bindings passed")
