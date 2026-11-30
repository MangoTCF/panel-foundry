// An optional TesmioLoader consumer for testing the library in an isolated game.
#include "../gui/wrsr_gui.h"
#include "../vendor/tesmio_api.h"
#include "gui_profile.h"

extern "C" { int _fltused = 0; }

namespace {
const TsmHost* host = nullptr;
const WrsrGuiApi* gui = nullptr;
bool drew = false;
bool checkedHit = false;
bool sawFont = false;
bool sawDispatch = false;
bool sawPopupFamily = false;
bool sawPopupBody = false;

namespace profile = wrsr_profile;

const wchar_t* menuLabel(void*, void*) { return L"GUI library test"; }
void menuActivate(void*, void*)
{
    host->log("gui probe  native main menu entry activated");
    gui->openMainMenuPage("example.gui_page");
}
const wchar_t* pageTitle(void*, void*) { return L":: GUI library test ::"; }
unsigned pageCount(void*, void*) { return 2; }
const wchar_t* pageLabel(void*, void*, unsigned row)
{
    return row == 0 ? L"Native subpage" : L"Test this action";
}
void pageActivate(void*, void*, unsigned row)
{
    host->log("gui probe  native subpage action %u activated", row);
}

const wchar_t* toolbarTooltip(void*, const WrsrGuiBuildingWindow*) { return L"GUI probe"; }
void toolbarActivate(void*, const WrsrGuiBuildingWindow* window)
{
    host->log("gui probe  common building toolbar entry activated");
    // This probe uses the supported 1.2.0.9 stock popup creation path.
    if (profile::timestamp != 0x6b05a574) return;
    using Byte = unsigned char;
    auto* game = static_cast<Byte*>(window->game);
    auto* popup = *reinterpret_cast<Byte**>(game + 0x13ca8);
    if (!popup || popup[0x14]) return;
    reinterpret_cast<void(*)(void*)>(host->exeBase + 0x3f000)(popup);
    auto* geometry = reinterpret_cast<float*>(popup);
    geometry[0] = 80.0f;
    geometry[1] = 90.0f;
    geometry[2] = 330.0f;
    popup[0x17] = 1;
    popup[0x16] = 0;
    using Text = void(*)(void*, const wchar_t*);
    reinterpret_cast<Text>(host->exeBase + 0x627e50)(popup, L"GUI probe");
    reinterpret_cast<Text>(host->exeBase + 0x71c460)(popup, L"Native popup body and stock shell");
    reinterpret_cast<void(*)(void*, void*)>(host->exeBase + 0x3ec50)(popup, nullptr);
}

int popupFamily(void*, const WrsrGuiPopupBody* body)
{
    if (!sawPopupFamily) host->log("gui probe  shared popup receiving body %08x", body->bodyRva);
    sawPopupFamily = true;
    return 1;
}

int popupExact(void*, const WrsrGuiPopupBody* body)
{
    if (!sawPopupBody) host->log("gui probe  filtered native popup body wrapped");
    sawPopupBody = true;
    body->stockBody(body->popup);
    return 0;
}

const wchar_t* settingsLabel(void*, unsigned, int id, const wchar_t*)
{
    return id == 602 ? L"Settings (GUI test)" : nullptr;
}

int customGame(void*, unsigned, WrsrGuiCall* call)
{
    static constexpr wchar_t title[] = L"Custom game (call hook)";
    call->result = reinterpret_cast<unsigned long long>(title);
    return 0;
}

int font(void*, unsigned, WrsrGuiCall*)
{
    if (!sawFont) host->log("gui probe  native main menu font call preserved");
    sawFont = true;
    return 1;
}

int menuDispatch(void*, unsigned, WrsrGuiCall* call)
{
    if (!sawDispatch && call->target) host->log("gui probe  direct main menu dispatcher preserved");
    sawDispatch = true;
    return 1;
}

int draw(void*, unsigned, WrsrGuiQuad* quad)
{
    if (!drew) {
        WrsrGuiRect rect{};
        gui->getRectangle(quad->panel, &rect);
        gui->setRectangle(quad->panel, &rect);
        host->log("gui probe  stock button draw and rectangle reached");
        drew = true;
    }
    return 1;
}

int hit(void*, unsigned, WrsrGuiHitTest*)
{
    if (!checkedHit) host->log("gui probe  stock button hit test reached");
    checkedHit = true;
    return 1;
}

constexpr WrsrGuiMenuEntry testEntry{"example.gui_test", 0, nullptr, menuLabel, menuActivate};
constexpr WrsrGuiMenuPage testPage{
    "example.gui_page", nullptr, pageTitle, pageCount, pageLabel, pageActivate,
};
constexpr WrsrGuiButton toolbarEntry{
    "example.toolbar_test", "editor/relocation_in_random.png", 0, nullptr,
    nullptr, toolbarTooltip, toolbarActivate,
};
} // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "WRSR GUI Probe";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    gui = static_cast<const WrsrGuiApi*>(host->consume(WRSR_GUI_SERVICE, WRSR_GUI_VERSION));
    if (!gui || gui->size < sizeof(WrsrGuiApi)) return 1;
    if (gui->hookCall(profile::main_menu_title_label_call_rva, profile::main_menu_title_label_call_bytes,
                      sizeof(profile::main_menu_title_label_call_bytes), customGame, nullptr)) return 1;
    if (!gui->addMainMenuEntry(&testEntry) || !gui->addMainMenuPage(&testPage) ||
        !gui->addButton(WRSR_GUI_BUILDING_TOOLBAR_END, &toolbarEntry) ||
        !gui->hookLabel(profile::main_menu_settings_label_call_rva + sizeof(profile::main_menu_settings_label_call_bytes),
                         settingsLabel, nullptr) ||
        !gui->hookCall(profile::main_menu_custom_game_label_call_rva, profile::main_menu_custom_game_label_call_bytes,
                       sizeof(profile::main_menu_custom_game_label_call_bytes), customGame, nullptr) ||
        !gui->hookCall(profile::main_menu_footer_font_call_rva, profile::main_menu_footer_font_call_bytes,
                       sizeof(profile::main_menu_footer_font_call_bytes), font, nullptr) ||
        !gui->hookCall(profile::main_menu_dispatch_call_rva, profile::main_menu_dispatch_call_bytes,
                       sizeof(profile::main_menu_dispatch_call_bytes), menuDispatch, nullptr) ||
        !gui->hookDraw(profile::toolbar_guidance_rva, draw, nullptr) ||
        !gui->hookHitTest(profile::toolbar_collision_resume_rva, hit, nullptr) ||
        !gui->hookPopupBody(0, popupFamily, nullptr) ||
        !gui->hookPopupBody(profile::popup_default_body_rva, popupExact, nullptr)) return 1;
    return 0;
}
