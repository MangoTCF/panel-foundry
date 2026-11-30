#include "../bindings/cpp/wrsr_gui.hpp"

extern "C" { int _fltused = 0; }

namespace {
constexpr char pageId[] = "foundry.example.styled-menu";
const TsmHost* host;
wrsr::Gui gui(nullptr);
wrsr::MenuStyle style(nullptr);
int value = 5;

struct Button {
    float x, y, size;

    bool hovered(const WrsrGuiMenuFrame& frame) const
    {
        return frame.pointerX >= x && frame.pointerX < x + size &&
               frame.pointerY >= y && frame.pointerY < y + size;
    }
};

bool icon(const WrsrGuiMenuFrame& frame, Button box, WrsrGuiMenuStock graphic, bool enabled = true)
{
    const bool hover = enabled && box.hovered(frame);
    style.draw(graphic, box.x, box.y, box.size, box.size,
               !enabled ? 0x60ffffff : hover ? 0xffffdcab : 0xffffffff);
    return hover && frame.clicked;
}

void draw(void*, const WrsrGuiMenuFrame* frame)
{
    WrsrGuiMenuColumn column{};
    if (!style.main_menu_column(column)) return;

    // Keep controls proportional to the stock column as the resolution changes.
    const float scale = column.height / 430;
    const float left = column.x + 16 * scale;
    const float top = column.contentY + 8 * scale;
    const float size = 38 * scale;
    const bool russian = wrsr::is_russian(host);
    style.draw(WRSR_GUI_MENU_COLUMN, column.x, column.y, column.width, column.height);
    style.heading(column.x + column.width / 2, column.headingY,
                  russian ? L"Пример Panel Foundry" : L"Panel Foundry example");

    if (frame->escapePressed || icon(*frame, {left, top, size}, WRSR_GUI_MENU_PREVIOUS)) {
        gui.close_menu_page();
        return;
    }

    const float controls = top + 82 * scale;
    frame->text(left, top + 58 * scale, 0xff743723, russian ? L"Демо-счётчик" : L"Demo counter");
    const int before = value;
    if (icon(*frame, {left, controls, size}, WRSR_GUI_MENU_DECREASE, value > 0)) --value;
    if (icon(*frame, {left + 86 * scale, controls, size}, WRSR_GUI_MENU_INCREASE, value < 9)) ++value;
    const wchar_t label[]{static_cast<wchar_t>(L'0' + value), L'\0'};
    frame->text(left + 58 * scale, controls + 9 * scale, 0xff33261c, label);
    if (value != before) host->log("foundry example  counter is %d", value);
}

const wchar_t* label(void*, void*)
{
    return wrsr::is_russian(host) ? L"Пример Foundry" : L"Foundry example";
}

void open(void*, void*)
{
    value = 5;
    gui.open_menu_page(pageId);
}
} // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "Panel Foundry styled menu example";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    gui = wrsr::Gui::connect(host);
    style = wrsr::MenuStyle::connect(host);
    const auto menu = wrsr::Menu::connect(host);
    const WrsrGuiMenuEntry entry{pageId, 100, nullptr, label, open};
    if (!gui || !style || !menu.add_canvas(pageId, draw) || !menu.add_after_workshop(entry)) {
        host->log("foundry example  could not register the styled page");
        return 1;
    }
    return 0;
}
