#include "../wrsr_gui_client.h"

static const TsmHost* host;

static const wchar_t* label(void* user, void* game)
{
    (void)user;
    (void)game;
    return L"C binding test";
}

static void activate(void* user, void* game)
{
    (void)user;
    (void)game;
    host->log("gui C example  native menu entry activated");
}

__declspec(dllexport) unsigned TsmPluginApiVersion(void) { return TSM_API_VERSION; }

__declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "WRSR GUI C example";
    info->version = "1.0";
    return 0;
}

__declspec(dllexport) int TsmPluginStart(void)
{
    const WrsrGuiApi* gui = wrsr_gui_connect(host);
    const WrsrGuiMenuEntry entry = {"example.c.menu", 100, NULL, label, activate};
    return WRSR_GUI_HAS(gui, addMainMenuEntry) && gui->addMainMenuEntry(&entry) ? 0 : 1;
}
