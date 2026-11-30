#pragma once

#include "../c/wrsr_gui_client.h"

namespace wrsr {

class Gui {
public:
    static Gui connect(const TsmHost* host) { return Gui(wrsr_gui_connect(host)); }

    explicit Gui(const WrsrGuiApi* api) : api_(api) {}
    explicit operator bool() const { return api_ != nullptr; }
    const WrsrGuiApi* native() const { return api_; }

    bool add(WrsrGuiToolbarAnchor anchor, const WrsrGuiButton& button) const
    {
        return WRSR_GUI_HAS(api_, addButton) && api_->addButton(anchor, &button);
    }

    bool add(const WrsrGuiMenuEntry& entry) const
    {
        return WRSR_GUI_HAS(api_, addMainMenuEntry) && api_->addMainMenuEntry(&entry);
    }

    bool add(const WrsrGuiMenuPage& page) const
    {
        return WRSR_GUI_HAS(api_, addMainMenuPage) && api_->addMainMenuPage(&page);
    }

    bool open_menu_page(const char* id) const
    {
        return WRSR_GUI_HAS(api_, openMainMenuPage) && api_->openMainMenuPage(id);
    }

    void close_menu_page() const
    {
        if (WRSR_GUI_HAS(api_, closeMainMenuPage)) api_->closeMainMenuPage();
    }

    bool on_draw(unsigned return_rva, WrsrGuiDrawHook hook, void* context = nullptr) const
    {
        return WRSR_GUI_HAS(api_, hookDraw) && api_->hookDraw(return_rva, hook, context);
    }

    bool on_hit_test(unsigned return_rva, WrsrGuiHitHook hook, void* context = nullptr) const
    {
        return WRSR_GUI_HAS(api_, hookHitTest) && api_->hookHitTest(return_rva, hook, context);
    }

    bool on_label(unsigned return_rva, WrsrGuiLabelHook hook, void* context = nullptr) const
    {
        return WRSR_GUI_HAS(api_, hookLabel) && api_->hookLabel(return_rva, hook, context);
    }

    bool on_popup_body(unsigned body_rva, WrsrGuiPopupBodyHook hook, void* context = nullptr) const
    {
        return WRSR_GUI_HAS(api_, hookPopupBody) && api_->hookPopupBody(body_rva, hook, context);
    }

    template<size_t N>
    bool on_call(unsigned call_rva, const unsigned char (&bytes)[N], WrsrGuiCallHook hook,
                 void* context = nullptr) const
    {
        static_assert(N == 5 || N == 6, "expected a direct call or RIP-relative indirect call");
        return WRSR_GUI_HAS(api_, hookCall) && api_->hookCall(call_rva, bytes, N, hook, context);
    }

    void draw(const WrsrGuiQuad& quad) const
    {
        if (WRSR_GUI_HAS(api_, draw)) api_->draw(&quad);
    }

    bool hit_test(const WrsrGuiHitTest& hit) const
    {
        return WRSR_GUI_HAS(api_, hitTest) && api_->hitTest(&hit);
    }

    bool rectangle(void* panel, WrsrGuiRect& out) const
    {
        if (!WRSR_GUI_HAS(api_, getRectangle)) return false;
        api_->getRectangle(panel, &out);
        return true;
    }

    void set_rectangle(void* panel, const WrsrGuiRect& rectangle) const
    {
        if (WRSR_GUI_HAS(api_, setRectangle)) api_->setRectangle(panel, &rectangle);
    }

private:
    const WrsrGuiApi* api_;
};

class Menu {
public:
    static Menu connect(const TsmHost* host) { return Menu(wrsr_gui_connect_menu(host)); }
    explicit Menu(const WrsrGuiMenuApi* api) : api_(api) {}
    explicit operator bool() const { return api_ && api_->size >= sizeof(WrsrGuiMenuApi); }

    bool add_after_workshop(const WrsrGuiMenuEntry& entry) const
    {
        return *this && api_->addAfterWorkshop && api_->addAfterWorkshop(&entry);
    }

    bool add_canvas(const char* id, WrsrGuiMenuDraw callback, void* context = nullptr) const
    {
        return *this && api_->addCanvas && api_->addCanvas(id, callback, context);
    }

private:
    const WrsrGuiMenuApi* api_;
};

class MenuStyle {
public:
    static MenuStyle connect(const TsmHost* host) { return MenuStyle(wrsr_gui_connect_menu_style(host)); }
    explicit MenuStyle(const WrsrGuiMenuStyleApi* api) : api_(api) {}
    explicit operator bool() const
    {
        return api_ && api_->size >= sizeof(WrsrGuiMenuStyleApi) &&
               api_->draw && api_->heading && api_->mainMenuColumn;
    }

    bool main_menu_column(WrsrGuiMenuColumn& bounds) const
    {
        return *this && api_->mainMenuColumn(&bounds);
    }

    bool draw(WrsrGuiMenuStock kind, float x, float y, float width, float height,
              unsigned tint = 0xffffffff) const
    {
        return *this && api_->draw(kind, x, y, width, height, tint);
    }

    bool heading(float center_x, float y, const wchar_t* text) const
    {
        return *this && api_->heading(center_x, y, text);
    }

private:
    const WrsrGuiMenuStyleApi* api_;
};

class Construction {
public:
    static Construction connect(const TsmHost* host)
    {
        return Construction(wrsr_gui_connect_construction(host));
    }

    explicit Construction(const WrsrGuiConstructionApi* api) : api_(api) {}
    explicit operator bool() const { return api_ && api_->size >= sizeof(WrsrGuiConstructionApi); }

    bool move(const char* category, const char* tool, const char* before = nullptr) const
    {
        return *this && api_->moveTool && api_->moveTool(category, tool, before);
    }

    bool add_stock(const char* category, const char* tool, const char* before = nullptr) const
    {
        return *this && api_->addStockTool && api_->addStockTool(category, tool, before);
    }

private:
    const WrsrGuiConstructionApi* api_;
};

inline bool is_russian(const TsmHost* host)
{
    const auto* locale = wrsr_gui_connect_locale(host);
    return locale && locale->isRussian && locale->isRussian();
}

} // namespace wrsr
