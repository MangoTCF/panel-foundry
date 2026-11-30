#ifndef WRSR_GUI_CLIENT_H
#define WRSR_GUI_CLIENT_H

#include "../../gui/menu.h"
#include "../../gui/menu_style.h"
#include "../../gui/construction.h"
#include "../../gui/ui_locale.h"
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

static inline const WrsrGuiConstructionApi* wrsr_gui_connect_construction(const TsmHost* host)
{
    if (!host || host->structSize < offsetof(TsmHost, consume) + sizeof(host->consume) || !host->consume)
        return NULL;
    const WrsrGuiConstructionApi* api = (const WrsrGuiConstructionApi*)host->consume(
        WRSR_GUI_CONSTRUCTION_SERVICE, WRSR_GUI_CONSTRUCTION_VERSION);
    return api && api->size >= sizeof(WrsrGuiConstructionApi) ? api : NULL;
}

static inline const WrsrGuiMenuStyleApi* wrsr_gui_connect_menu_style(const TsmHost* host)
{
    if (!host || host->structSize < offsetof(TsmHost, consume) + sizeof(host->consume) || !host->consume)
        return NULL;
    const WrsrGuiMenuStyleApi* api = (const WrsrGuiMenuStyleApi*)host->consume(
        WRSR_GUI_MENU_STYLE_SERVICE, WRSR_GUI_MENU_STYLE_VERSION);
    return api && api->size >= sizeof(WrsrGuiMenuStyleApi) ? api : NULL;
}

static inline const WrsrGuiLocaleApi* wrsr_gui_connect_locale(const TsmHost* host)
{
    if (!host || host->structSize < offsetof(TsmHost, consume) + sizeof(host->consume) || !host->consume)
        return NULL;
    const WrsrGuiLocaleApi* api = (const WrsrGuiLocaleApi*)host->consume(
        WRSR_GUI_LOCALE_SERVICE, WRSR_GUI_LOCALE_VERSION);
    return api && api->size >= sizeof(WrsrGuiLocaleApi) ? api : NULL;
}

#endif
