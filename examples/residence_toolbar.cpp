#include "../bindings/cpp/wrsr_gui.hpp"

namespace {
const TsmHost* host;

const wchar_t* tooltip(void*, const WrsrGuiBuildingWindow*)
{
    return wrsr::is_russian(host) ? L"Проверить кнопку Panel Foundry" : L"Test the Panel Foundry button";
}

void clicked(void*, const WrsrGuiBuildingWindow*)
{
    host->log("foundry example  residence action clicked");
}
} // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "Panel Foundry residence toolbar example";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const WrsrGuiButton button{
        "foundry.example.residence-action", "editor/button_plus.png", 100, nullptr,
        nullptr, tooltip, clicked,
    };
    return wrsr::Gui::connect(host).add(WRSR_GUI_BEFORE_RESIDENCE_RELOCATE, button) ? 0 : 1;
}
