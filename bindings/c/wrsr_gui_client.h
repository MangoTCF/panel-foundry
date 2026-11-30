#ifndef WRSR_GUI_CLIENT_H
#define WRSR_GUI_CLIENT_H

#include "../../gui/menu.h"
#include "../../vendor/tesmio_api.h"

#define WRSR_GUI_HAS(api, member) \
    ((api) && (api)->size >= offsetof(WrsrGuiApi, member) + sizeof((api)->member) && (api)->member)

// Call during TsmPluginStart, after all providers have registered.
static inline const WrsrGuiApi* wrsr_gui_connect(const TsmHost* host)
{
    if (!host || host->structSize < offsetof(TsmHost, consume) + sizeof(host->consume) || !host->consume) {
        return NULL;
    }
    return (const WrsrGuiApi*)host->consume(WRSR_GUI_SERVICE, WRSR_GUI_VERSION);
}

static inline const WrsrGuiMenuApi* wrsr_gui_connect_menu(const TsmHost* host)
{
    if (!host || host->structSize < offsetof(TsmHost, consume) + sizeof(host->consume) || !host->consume) {
        return NULL;
    }
    const WrsrGuiMenuApi* menu = (const WrsrGuiMenuApi*)host->consume(WRSR_GUI_MENU_SERVICE, WRSR_GUI_MENU_VERSION);
    return menu && menu->size >= sizeof(WrsrGuiMenuApi) ? menu : NULL;
}

#endif
