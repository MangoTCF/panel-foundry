#include <stdio.h>
#include "../c/wrsr_gui_client.h"

#define SIZE(type) printf("%s %zu\n", #type, sizeof(type))
#define OFFSET(type, field) printf("%s.%s %zu\n", #type, #field, offsetof(type, field))

int main(void)
{
    SIZE(WrsrGuiBuildingWindow);
    OFFSET(WrsrGuiBuildingWindow, game);
    OFFSET(WrsrGuiBuildingWindow, window);
    OFFSET(WrsrGuiBuildingWindow, building);
    SIZE(WrsrGuiButton);
    OFFSET(WrsrGuiButton, id);
    OFFSET(WrsrGuiButton, iconPath);
    OFFSET(WrsrGuiButton, priority);
    OFFSET(WrsrGuiButton, user);
    OFFSET(WrsrGuiButton, state);
    OFFSET(WrsrGuiButton, tooltip);
    OFFSET(WrsrGuiButton, activate);
    SIZE(WrsrGuiMenuEntry);
    OFFSET(WrsrGuiMenuEntry, id);
    OFFSET(WrsrGuiMenuEntry, priority);
    OFFSET(WrsrGuiMenuEntry, user);
    OFFSET(WrsrGuiMenuEntry, label);
    OFFSET(WrsrGuiMenuEntry, activate);
    SIZE(WrsrGuiMenuPage);
    OFFSET(WrsrGuiMenuPage, id);
    OFFSET(WrsrGuiMenuPage, user);
    OFFSET(WrsrGuiMenuPage, title);
    OFFSET(WrsrGuiMenuPage, itemCount);
    OFFSET(WrsrGuiMenuPage, itemLabel);
    OFFSET(WrsrGuiMenuPage, activate);
    SIZE(WrsrGuiMenuFrame);
    OFFSET(WrsrGuiMenuFrame, width);
    OFFSET(WrsrGuiMenuFrame, height);
    OFFSET(WrsrGuiMenuFrame, pointerX);
    OFFSET(WrsrGuiMenuFrame, pointerY);
    OFFSET(WrsrGuiMenuFrame, clicked);
    OFFSET(WrsrGuiMenuFrame, escapePressed);
    OFFSET(WrsrGuiMenuFrame, fill);
    OFFSET(WrsrGuiMenuFrame, text);
    SIZE(WrsrGuiMenuApi);
    OFFSET(WrsrGuiMenuApi, size);
    OFFSET(WrsrGuiMenuApi, addAfterWorkshop);
    OFFSET(WrsrGuiMenuApi, addCanvas);
    SIZE(WrsrGuiMenuColumn);
    OFFSET(WrsrGuiMenuColumn, x);
    OFFSET(WrsrGuiMenuColumn, y);
    OFFSET(WrsrGuiMenuColumn, width);
    OFFSET(WrsrGuiMenuColumn, height);
    OFFSET(WrsrGuiMenuColumn, headingY);
    OFFSET(WrsrGuiMenuColumn, contentY);
    SIZE(WrsrGuiMenuStyleApi);
    OFFSET(WrsrGuiMenuStyleApi, size);
    OFFSET(WrsrGuiMenuStyleApi, draw);
    OFFSET(WrsrGuiMenuStyleApi, heading);
    OFFSET(WrsrGuiMenuStyleApi, mainMenuColumn);
    SIZE(WrsrGuiRect);
    OFFSET(WrsrGuiRect, x);
    OFFSET(WrsrGuiRect, y);
    OFFSET(WrsrGuiRect, z);
    OFFSET(WrsrGuiRect, width);
    OFFSET(WrsrGuiRect, height);
    SIZE(WrsrGuiQuad);
    OFFSET(WrsrGuiQuad, panel);
    OFFSET(WrsrGuiQuad, u0);
    OFFSET(WrsrGuiQuad, v0);
    OFFSET(WrsrGuiQuad, u1);
    OFFSET(WrsrGuiQuad, v1);
    OFFSET(WrsrGuiQuad, rotation);
    OFFSET(WrsrGuiQuad, clip);
    SIZE(WrsrGuiHitTest);
    OFFSET(WrsrGuiHitTest, panel);
    OFFSET(WrsrGuiHitTest, x);
    OFFSET(WrsrGuiHitTest, y);
    OFFSET(WrsrGuiHitTest, z);
    OFFSET(WrsrGuiHitTest, xMargin);
    OFFSET(WrsrGuiHitTest, yMargin);
    SIZE(WrsrGuiCall);
    OFFSET(WrsrGuiCall, integer);
    OFFSET(WrsrGuiCall, vector);
    OFFSET(WrsrGuiCall, stackArguments);
    OFFSET(WrsrGuiCall, result);
    OFFSET(WrsrGuiCall, vectorResult);
    OFFSET(WrsrGuiCall, target);
    SIZE(WrsrGuiPopupBody);
    OFFSET(WrsrGuiPopupBody, popup);
    OFFSET(WrsrGuiPopupBody, stockBody);
    OFFSET(WrsrGuiPopupBody, bodyRva);

    SIZE(WrsrGuiApi);
    OFFSET(WrsrGuiApi, size);
    OFFSET(WrsrGuiApi, addButton);
    OFFSET(WrsrGuiApi, hookDraw);
    OFFSET(WrsrGuiApi, hookHitTest);
    OFFSET(WrsrGuiApi, hookLabel);
    OFFSET(WrsrGuiApi, draw);
    OFFSET(WrsrGuiApi, hitTest);
    OFFSET(WrsrGuiApi, getRectangle);
    OFFSET(WrsrGuiApi, setRectangle);
    OFFSET(WrsrGuiApi, hookCall);
    OFFSET(WrsrGuiApi, addMainMenuEntry);
    OFFSET(WrsrGuiApi, addMainMenuPage);
    OFFSET(WrsrGuiApi, openMainMenuPage);
    OFFSET(WrsrGuiApi, closeMainMenuPage);
    OFFSET(WrsrGuiApi, hookPopupBody);

    OFFSET(TsmHost, structSize);
    OFFSET(TsmHost, log);
    OFFSET(TsmHost, consume);
    SIZE(TsmPluginInfo);
    OFFSET(TsmPluginInfo, name);
    OFFSET(TsmPluginInfo, version);
    printf("TSM_API_VERSION %u\n", TSM_API_VERSION);
    return 0;
}
