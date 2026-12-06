#include "wrsr_gui.h"
#include "ui_locale.h"
#include "menu.h"
#include "menu_style.h"
#include "toolbar_icon.h"
#include "world_canvas.h"
#include "native_calls.h"
#include "profile_check.h"
#include "../engine/c3d_abi.h"
#include "../vendor/mod_metadata.h"
#include "../vendor/tesmio_api.h"

extern "C" {
int _fltused = 0;
__declspec(dllimport) void* CreateFileA(const char*, unsigned, unsigned, void*, unsigned, unsigned, void*);
__declspec(dllimport) int GetFileSizeEx(void*, long long*);
__declspec(dllimport) int ReadFile(void*, void*, unsigned, unsigned*, void*);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) void* GetProcessHeap();
__declspec(dllimport) void* HeapAlloc(void*, unsigned, size_t);
__declspec(dllimport) int HeapFree(void*, unsigned, void*);
}

bool provideConstruction(const TsmHost* loader);

using Byte = unsigned char;
using Object = Byte*;

extern "C" {
Object guiCurrentTexture = nullptr;
const char* guiCurrentId = nullptr;
const wchar_t* guiCurrentTooltip = nullptr;
int guiCurrentEnabled = 0;
int guiStockCount = 0;
int guiAnchor = 0;

Object guiSlotLayout, guiRelocationResume, guiTextureManager, guiBindTexture;
Object guiStockActionId, guiActionIdResume, guiLanguage, guiTooltipResume;
Object guiStockToolName, guiFindTool, guiClickResume, guiDrawSlot;
Object guiTutorialFlag, guiTutorialTool, guiTutorialResume, guiAdvanceSlot;
Object guiEducatedSlot, guiAfterEducatedSlot, guiOverflowButton, guiToolbarEnd;
Object guiMainMenuResume, guiMainMenuStockTitleResume;
Object guiMainMenuWorkshopResume, guiMenuCanvasResume;
Object guiPopupBodyResume;

void guiAtRelocation();
void guiAtToolbarEnd();
void guiAtTexture();
void guiAtActionId();
void guiAtTooltip();
void guiAtClick();
void guiAtTutorial();
void guiAtSlotEnd();
void guiAtMainMenuEnd();
void guiAtMainMenuEntry();
void guiAtMainMenuWorkshop();
void guiAtMenuCanvas();
void guiAtPopupBody();
}

namespace {
namespace profile = wrsr_profile;
namespace c3d = wrsr::c3d;
constexpr unsigned kLoadGuiTextures = wrsr_profile::load_gui_textures_rva;
constexpr unsigned kDraw = wrsr_profile::draw_rva;
constexpr unsigned kHitTest = wrsr_profile::hit_test_rva;
constexpr unsigned kGetString = wrsr_profile::get_string_rva;
constexpr unsigned kSetPosition = wrsr_profile::set_position_rva;
constexpr unsigned kSetDimensions = wrsr_profile::set_dimensions_rva;
constexpr unsigned kMaxButtons = 64;
constexpr unsigned kMaxHooks = 64;

const TsmHost* host = nullptr;
bool toolbarSupported = false;
bool menuSupported = false;
bool menuReady = false;
bool menuPageSupported = false;
bool menuPageReady = false;
bool workshopSupported = false;
bool canvasSupported = false;
bool toolbarReady = false;
bool popupSupported = false;

template<class T>
T& field(void* object, size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<Object>(object) + offset);
}

Object addr(unsigned rva) { return host->exeBase + rva; }

template<class Fn>
Fn imported(unsigned rva) { return field<Fn>(host->exeBase, rva); }

using LoadFn = void(*)(void*);

c3d::PanelDraw originalDraw = nullptr;
c3d::PanelCollision originalHit = nullptr;
c3d::LanguageGetString originalLabel = nullptr;
LoadFn originalLoad = nullptr;

template<class Fn>
struct Hook {
    unsigned returnRva;
    Fn callback;
    void* user;
};

Hook<WrsrGuiDrawHook> drawHooks[kMaxHooks];
Hook<WrsrGuiHitHook> hitHooks[kMaxHooks];
Hook<WrsrGuiLabelHook> labelHooks[kMaxHooks];
Hook<WrsrGuiPopupBodyHook> popupHooks[kMaxHooks];
unsigned drawCount = 0;
unsigned hitCount = 0;
unsigned popupCount = 0;
unsigned labelCount = 0;

struct HoveredControl {
    void* panel;
    unsigned hitSite, drawSite;
    const wchar_t* label;
    const char* action;
    WrsrGuiRect rectangle;
    float area;
};

bool inspectorEnabled;
bool inspectThisFrame;
HoveredControl hovered;
struct PaintedControl {
    void* panel;
    unsigned site;
    WrsrGuiRect rectangle;
};
constexpr unsigned kRecentDrawCount = 128;
PaintedControl recentDraws[kRecentDrawCount];
unsigned drawSequence;
void inspectDraw(void* panel, unsigned site);
void inspectHit(void* panel, unsigned site);
void inspectLabel(unsigned site, const wchar_t* text);

unsigned callerRva(void* caller)
{
    const auto delta = reinterpret_cast<size_t>(caller) - reinterpret_cast<size_t>(host->exeBase);
    return delta < host->exeSize ? static_cast<unsigned>(delta) : 0;
}

int hookPopupBody(unsigned bodyRva, WrsrGuiPopupBodyHook callback, void* user)
{
    if (!popupSupported || !callback || popupCount == kMaxHooks || bodyRva >= host->exeSize) return 0;
    popupHooks[popupCount++] = {bodyRva, callback, user};
    return 1;
}

template<class Fn>
bool applies(const Hook<Fn>& hook, unsigned site)
{
    return site && (!hook.returnRva || hook.returnRva == site);
}

void nativeDraw(const WrsrGuiQuad* quad)
{
    const auto fn = originalDraw ? originalDraw : imported<c3d::PanelDraw>(kDraw);
    fn(quad->panel, quad->u0, quad->v0, quad->u1, quad->v1, quad->rotation, quad->clip != 0);
}

int nativeHit(const WrsrGuiHitTest* hit)
{
    const auto fn = originalHit ? originalHit : imported<c3d::PanelCollision>(kHitTest);
    return fn(hit->panel, {hit->x, hit->y, hit->z}, hit->xMargin, hit->yMargin);
}

void draw(void* panel, float u0, float v0, float u1, float v1, float rotation, bool clip)
{
    const unsigned site = callerRva(__builtin_return_address(0));
    WrsrGuiQuad quad{panel, u0, v0, u1, v1, rotation, clip};
    for (unsigned i = 0; i < drawCount; ++i) {
        const auto& hook = drawHooks[i];
        if (applies(hook, site) && !hook.callback(hook.user, site, &quad)) return;
    }
    if (inspectThisFrame) inspectDraw(panel, site);
    nativeDraw(&quad);
}

bool hit(void* panel, c3d::Vector3 point, float xMargin, float yMargin)
{
    const unsigned site = callerRva(__builtin_return_address(0));
    WrsrGuiHitTest test{panel, point.x, point.y, point.z, xMargin, yMargin};
    for (unsigned i = 0; i < hitCount; ++i) {
        const auto& hook = hitHooks[i];
        if (applies(hook, site) && !hook.callback(hook.user, site, &test)) return false;
    }
    const bool collided = nativeHit(&test) != 0;
    if (collided && inspectThisFrame) inspectHit(panel, site);
    return collided;
}

const wchar_t* labelAt(void* language, int id, unsigned site)
{
    const auto fn = originalLabel ? originalLabel : imported<c3d::LanguageGetString>(kGetString);
    const wchar_t* text = fn(language, id);
    for (unsigned i = 0; i < labelCount; ++i) {
        const auto& hook = labelHooks[i];
        if (!applies(hook, site)) continue;
        if (const wchar_t* replacement = hook.callback(hook.user, site, id, text)) text = replacement;
    }
    if (inspectThisFrame) inspectLabel(site, text);
    return text;
}

int isRussian()
{
    if (!guiLanguage) return 0;
    const auto fn = originalLabel ? originalLabel : imported<c3d::LanguageGetString>(kGetString);
    const auto* text = fn(guiLanguage, 0x257);
    if (!text) return 0;
    constexpr wchar_t russianTitle[] = L":: Главное меню ::";
    for (size_t i = 0; i < sizeof(russianTitle) / sizeof(*russianTitle); ++i)
        if (text[i] != russianTitle[i]) return 0;
    return 1;
}

const WrsrGuiLocaleApi localeApi{sizeof(WrsrGuiLocaleApi), isRussian};

const wchar_t* label(void* language, int id)
{
    return labelAt(language, id, callerRva(__builtin_return_address(0)));
}

template<class HookFn, class NativeFn>
int registerHook(unsigned rva, HookFn callback, void* user, Hook<HookFn>* hooks, unsigned& count,
                 NativeFn detour, NativeFn& original, const char* symbol, const char* description)
{
    if (!callback || count == kMaxHooks || rva >= host->exeSize) return 0;
    if (!original) {
        void* next = nullptr;
        if (!host->patchIat(host->exeModule, "C3DDLL64.dll", symbol,
                            reinterpret_cast<void*>(detour), &next, description)) return 0;
        original = reinterpret_cast<NativeFn>(next);
    }
    hooks[count++] = {rva, callback, user};
    return 1;
}

int hookDraw(unsigned site, WrsrGuiDrawHook callback, void* user)
{
    return registerHook(site, callback, user, drawHooks, drawCount, draw, originalDraw,
                        "?Draw@C3D_PANEL2D@@QEAAXMMMMM_N@Z", "GUI native draws");
}

int hookHit(unsigned site, WrsrGuiHitHook callback, void* user)
{
    return registerHook(site, callback, user, hitHooks, hitCount, hit, originalHit,
                        "?Collision@C3D_PANEL2D@@QEAA_NVC3DVECTOR3@@MM@Z", "GUI native hit tests");
}

int hookLabel(unsigned site, WrsrGuiLabelHook callback, void* user)
{
    return registerHook(site, callback, user, labelHooks, labelCount, label, originalLabel,
                        "?GetString@C3D_LANGUAGE@@QEAAPEA_WH@Z", "GUI native labels");
}

void getRectangle(void* panel, WrsrGuiRect* rect)
{
    const c3d::Vector3 p = field<c3d::Vector3>(panel, profile::panel_position_offset);
    *rect = {p.x, p.y, p.z, field<float>(panel, profile::panel_width_offset), field<float>(panel, profile::panel_height_offset)};
}

void setRectangle(void* panel, const WrsrGuiRect* rect)
{
    const c3d::Vector3 p{rect->x, rect->y, rect->z};
    imported<c3d::PanelSetPosition>(kSetPosition)(panel, &p);
    imported<c3d::PanelSetDimensions>(kSetDimensions)(panel, rect->width, rect->height);
}

struct Button {
    WrsrGuiToolbarAnchor anchor;
    WrsrGuiButton api;
    Object texture;
    const void* iconBytes;
    unsigned iconByteCount;
};

Button buttons[kMaxButtons];
unsigned buttonCount = 0;
unsigned nextButton = 0;
Button* currentButton = nullptr;
WrsrGuiBuildingWindow window{};

bool sameString(const char* lhs, const char* rhs)
{
    while (*lhs && *lhs == *rhs) { ++lhs; ++rhs; }
    return *lhs == *rhs;
}

// The stock array can hold up to 30 items. Leave room for the varying stock list
// and for the native menu title, which starts immediately after the item array.
constexpr unsigned kMaxMenuEntries = 12;
struct MenuEntry {
    WrsrGuiMenuEntry api;
    bool afterWorkshop;
};
MenuEntry menuEntries[kMaxMenuEntries];
unsigned menuEntryCount = 0;

constexpr unsigned kMaxMenuPages = 24;
constexpr unsigned kMaxVisibleRows = 12;
constexpr unsigned kMenuIndex = wrsr_profile::menu_item_count_offset;
constexpr unsigned kMenuItems = wrsr_profile::menu_items_offset;
constexpr unsigned kItemStride = wrsr_profile::menu_item_stride;
constexpr unsigned kMenuTitle = wrsr_profile::menu_title_offset;
constexpr unsigned kMaxNativeIndex = wrsr_profile::menu_item_capacity - 1;
constexpr unsigned kTextChars = 256;
WrsrGuiMenuPage menuPages[kMaxMenuPages];
unsigned menuPageCount = 0;
const WrsrGuiMenuPage* currentPage = nullptr;

struct Canvas {
    const char* id;
    WrsrGuiMenuDraw draw;
    void* user;
};
Canvas canvases[kMaxMenuPages];
unsigned canvasCount;
const Canvas* currentCanvas;
bool canvasInputReady, canvasEscapeDown, drawingCanvas;
Object whiteTexture;

int addCanvas(const char* id, WrsrGuiMenuDraw draw, void* user)
{
    if (!canvasSupported || !menuPageSupported || !id || !*id || !draw || canvasCount == kMaxMenuPages) return 0;
    for (unsigned i = 0; i < canvasCount; ++i) {
        if (sameString(id, canvases[i].id)) return 0;
    }
    for (unsigned i = 0; i < menuPageCount; ++i) {
        if (sameString(id, menuPages[i].id)) return 0;
    }
    canvases[canvasCount++] = {id, draw, user};
    return 1;
}

int addMainMenuPage(const WrsrGuiMenuPage* page)
{
    if (!menuPageSupported || !page || !page->id || !*page->id || !page->title ||
        !page->itemCount || !page->itemLabel || !page->activate || menuPageCount == kMaxMenuPages) return 0;
    for (unsigned i = 0; i < menuPageCount; ++i) {
        if (sameString(page->id, menuPages[i].id)) return 0;
    }
    for (unsigned i = 0; i < canvasCount; ++i) {
        if (sameString(page->id, canvases[i].id)) return 0;
    }
    menuPages[menuPageCount++] = *page;
    return 1;
}

int openMainMenuPage(const char* id)
{
    if (!menuPageReady || !id) return 0;
    for (unsigned i = 0; canvasSupported && i < canvasCount; ++i) {
        if (!sameString(id, canvases[i].id)) continue;
        currentPage = nullptr;
        currentCanvas = &canvases[i];
        canvasInputReady = false;
        canvasEscapeDown = false;
        return 1;
    }
    for (unsigned i = 0; i < menuPageCount; ++i) {
        if (!sameString(id, menuPages[i].id)) continue;
        currentCanvas = nullptr;
        currentPage = &menuPages[i];
        return 1;
    }
    return 0;
}

void closeMainMenuPage()
{
    currentPage = nullptr;
    currentCanvas = nullptr;
}

void copyMenuText(void* game, unsigned offset, const wchar_t* source)
{
    auto* text = &field<wchar_t>(game, offset);
    unsigned length = 0;
    while (source && length < kTextChars - 1 && source[length]) {
        text[length] = source[length];
        ++length;
    }
    text[length] = L'\0';
}

int addMenuEntry(const WrsrGuiMenuEntry* entry, bool afterWorkshop)
{
    if (!(afterWorkshop ? workshopSupported : menuSupported) || !entry || !entry->id || !*entry->id || !entry->label ||
        !entry->activate || menuEntryCount == kMaxMenuEntries) return 0;
    for (unsigned i = 0; i < menuEntryCount; ++i) {
        if (sameString(entry->id, menuEntries[i].api.id)) return 0;
    }
    unsigned i = menuEntryCount++;
    while (i && menuEntries[i - 1].api.priority > entry->priority) {
        menuEntries[i] = menuEntries[i - 1];
        --i;
    }
    menuEntries[i] = {*entry, afterWorkshop};
    return 1;
}

int addMainMenuEntry(const WrsrGuiMenuEntry* entry) { return addMenuEntry(entry, false); }
int addAfterWorkshop(const WrsrGuiMenuEntry* entry) { return addMenuEntry(entry, true); }

int addButton(WrsrGuiToolbarAnchor anchor, const WrsrGuiButton* button)
{
    if (!toolbarSupported || !button || !button->id || !*button->id || !button->iconPath ||
        !*button->iconPath || !button->activate || !button->tooltip || buttonCount == kMaxButtons) return 0;
    if (anchor != WRSR_GUI_BEFORE_RESIDENCE_RELOCATE && anchor != WRSR_GUI_BUILDING_TOOLBAR_END) return 0;
    for (unsigned i = 0; i < buttonCount; ++i) {
        if (sameString(button->id, buttons[i].api.id)) return 0;
    }
    unsigned i = buttonCount++;
    while (i && buttons[i - 1].api.priority > button->priority) {
        buttons[i] = buttons[i - 1];
        --i;
    }
    buttons[i] = {anchor, *button, nullptr, nullptr, 0};
    return 1;
}

int setToolbarIcon(const char* id, const void* bytes, unsigned byteCount)
{
    if (!id || !bytes || !byteCount || byteCount > 8 * 1024 * 1024) return 0;
    for (unsigned i = 0; i < buttonCount; ++i) {
        if (!sameString(id, buttons[i].api.id)) continue;
        buttons[i].iconBytes = bytes;
        buttons[i].iconByteCount = byteCount;
        return 1;
    }
    return 0;
}

Object loadIconMemory(const char* key, const void* data, unsigned length)
{
    // The engine caches textures by name in a fixed-length field.
    unsigned long long hash = 14695981039346656037ull;
    for (const char* cursor = key; *cursor; ++cursor) {
        hash ^= static_cast<unsigned char>(*cursor);
        hash *= 1099511628211ull;
    }
    char name[] = "wrsr_icon_0000000000000000.png";
    for (unsigned i = 0; i < 16; ++i) {
        name[10 + i] = "0123456789abcdef"[(hash >> (i * 4)) & 15];
    }
    const auto texture = static_cast<Object>(
        imported<c3d::CreateManagedTexture>(profile::create_managed_texture_rva)(guiTextureManager, name));
    const auto load = reinterpret_cast<c3d::LoadTexture2DFromMemory>(
        static_cast<Object>(host->engineModule) + profile::engine_load_icon_rva);
    return texture && !load(texture, data, length, 0, 0, 1, 0) ? texture : nullptr;
}

Object loadExternalIcon(const char* path)
{
    const auto file = CreateFileA(path, 0x80000000, 7, nullptr, 3, 0x80, nullptr);
    if (file == reinterpret_cast<void*>(-1)) return nullptr;
    long long length = 0;
    void* heap = GetProcessHeap();
    void* data = nullptr;
    if (GetFileSizeEx(file, &length) && length > 0 && length <= 8 * 1024 * 1024)
        data = HeapAlloc(heap, 0, static_cast<size_t>(length));
    unsigned bytes = 0;
    const bool read = data && ReadFile(file, data, static_cast<unsigned>(length), &bytes, nullptr) && bytes == length;
    CloseHandle(file);

    const auto texture = read ? loadIconMemory(path, data, bytes) : nullptr;
    if (data) HeapFree(heap, 0, data);
    return texture;
}

Object loadIcon(const char* path)
{
    if ((path[0] && path[1] == ':') || path[0] == '\\') return loadExternalIcon(path);
    using Load = void(*)(Object, const char*, int, int, unsigned, int);
    const auto icon = static_cast<Object>(
        imported<c3d::CreateManagedTexture>(profile::create_managed_texture_rva)(guiTextureManager, path));
    if (!icon) return nullptr;
    field<Load*>(icon, 0)[2](icon, path, 0, 0, 1, 0);
    return icon;
}

void loadTextures(void* game)
{
    originalLoad(game);
    for (unsigned i = 0; i < buttonCount; ++i) {
        auto& entry = buttons[i];
        entry.texture = nullptr;
        if (entry.iconBytes) {
            entry.texture = loadIconMemory(entry.api.id, entry.iconBytes, entry.iconByteCount);
            if (!entry.texture) host->log("wrsr.gui  could not load in-memory icon for %s", entry.api.id);
        }
        if (!entry.texture) entry.texture = loadIcon(entry.api.iconPath);
        if (!entry.texture) host->log("wrsr.gui  could not load icon for %s", entry.api.id);
    }
}

void drawPanel(float x, float y, float width, float height, unsigned color,
               float u0, float v0, float u1, float v1)
{
    constexpr float unit = 1.0f / 255;
    const c3d::Color rgba{((color >> 16) & 255) * unit, ((color >> 8) & 255) * unit,
                         (color & 255) * unit, (color >> 24) * unit};
    void* panel = addr(profile::menu_panel_rva);
    const WrsrGuiRect rect{x + width / 2, y + height / 2, 0, width, height};
    setRectangle(panel, &rect);
    imported<c3d::PanelSetColor>(profile::set_panel_color_rva)(panel, &rgba);
    // The last native Draw flag commits the panel's color to the shader.
    const WrsrGuiQuad quad{panel, u0, v0, u1, v1, 0, 1};
    nativeDraw(&quad);
}

void fill(float x, float y, float width, float height, unsigned color)
{
    if (width > 0 && height > 0) drawPanel(x, y, width, height, color, 0, 0, 1, 1);
}

void printText(float x, float y, unsigned color, const wchar_t* text)
{
    imported<c3d::FontPrintLeft>(profile::print_plain_text_rva)(addr(profile::menu_font_manager_rva),
        field<void*>(host->exeBase, profile::menu_font_rva), x, y, color, text);
}

void bindCanvas(Object texture)
{
    void* shader = imported<c3d::GetRenderingShader>(profile::rendering_get_shader_rva)(guiTextureManager);
    field<void(**)(void*, int, void*)>(texture, 0)[14](texture, 0, shader);
}

constexpr float kColumnLeft = 40.f / 650;
constexpr float kColumnRight = 616.f / 650;
constexpr float kPaperHeader = 64.f;

float menuColumnScale()
{
    return field<float>(host->exeBase, profile::menu_column_scale_rva);
}

int mainMenuColumn(WrsrGuiMenuColumn* out)
{
    if (!drawingCanvas || !out) return 0;
    const float scale = menuColumnScale();
    if (!(scale > 0)) return 0;
    const auto value = [](unsigned rva) { return field<float>(host->exeBase, rva); };
    const float factor = value(profile::menu_column_size_factor_rva);
    const float width = scale * value(profile::menu_column_width_rva) * factor;
    const float height = scale * value(profile::menu_column_height_rva) * factor;
    const float screenWidth = static_cast<float>(field<int>(host->exeBase, profile::menu_width_rva));
    const float centerX = screenWidth * value(profile::menu_column_viewport_factor_rva) -
                          scale * value(profile::menu_column_left_offset_rva);
    const float top = scale * value(profile::menu_column_center_y_rva) - height / 2;
    *out = {centerX + width * (kColumnLeft - 0.5f),
            top,
            width * (kColumnRight - kColumnLeft), height,
            scale * value(profile::menu_column_title_y_rva),
            top + kPaperHeader * scale * factor};
    return 1;
}

int drawStock(WrsrGuiMenuStock kind, float x, float y, float width, float height, unsigned tint)
{
    constexpr const char* paths[]{
        "menu/strip_wide.png",
        "menu/strip.png",
        "editor/previous_page.png",
        "editor/next_page.png",
        "editor/button_minus.png",
        "editor/button_plus.png",
    };
    constexpr auto count = sizeof(paths) / sizeof(*paths);
    static Object textures[count];
    const auto index = static_cast<unsigned>(kind);
    if (!drawingCanvas || index >= count || width <= 0 || height <= 0) return 0;
    auto& texture = textures[index];
    if (!texture) texture = loadIcon(paths[index]);
    if (!texture) return 0;

    bindCanvas(texture);
    const float paperScale = menuColumnScale() * field<float>(host->exeBase, profile::menu_column_size_factor_rva);
    if (kind == WRSR_GUI_MENU_COLUMN) {
        drawPanel(x, y, width, height, tint, kColumnLeft, 0, kColumnRight, 1);
    } else if (kind == WRSR_GUI_MENU_PAPER && width > 64 * paperScale && height > 90 * paperScale) {
        const float columns[]{x, x + 32 * paperScale, x + width - 31 * paperScale, x + width};
        const float rows[]{y, y + kPaperHeader * paperScale, y + height - 26 * paperScale, y + height};
        // Crop the transparent margins around the stock 1200 by 700 menu strip.
        constexpr float u[]{14.f / 1200, 46.f / 1200, 1145.f / 1200, 1176.f / 1200};
        constexpr float v[]{0, kPaperHeader / 700, 674.f / 700, 1};
        for (unsigned row = 0; row < 3; ++row) {
            for (unsigned col = 0; col < 3; ++col) {
                drawPanel(columns[col], rows[row], columns[col + 1] - columns[col],
                          rows[row + 1] - rows[row], tint, u[col], v[row], u[col + 1], v[row + 1]);
            }
        }
    } else {
        drawPanel(x, y, width, height, tint, 0, 0, 1, 1);
    }
    bindCanvas(whiteTexture);
    return 1;
}

void flushCanvas()
{
    imported<c3d::FontFlush>(profile::print_all_text_rva)(addr(profile::menu_font_manager_rva),
        reinterpret_cast<const char*>(addr(profile::menu_font_shader_rva)));
}

int stockHeading(float centerX, float y, const wchar_t* text)
{
    if (!drawingCanvas || !text) return 0;
    const auto font = field<void*>(host->exeBase, profile::menu_heading_font_rva);
    if (!font) return 0;
    // Use the bitmap font's own glyph bounds and join the normal canvas text batch.
    const auto measure = reinterpret_cast<c3d::FontMeasureLeft>(
        static_cast<Object>(host->engineModule) + profile::engine_measure_label_rva);
    c3d::Rect bounds{};
    measure(font, &bounds, 0, 0, text);
    imported<c3d::FontPrintLeft>(profile::print_plain_text_rva)(addr(profile::menu_font_manager_rva),
        font, centerX - (bounds.left + bounds.right) / 2.f, y, 0xffffffff, text);
    return 1;
}

const WrsrGuiMenuStyleApi styleApi{sizeof(WrsrGuiMenuStyleApi), drawStock, stockHeading, mainMenuColumn};

bool sameRectangle(const WrsrGuiRect& a, const WrsrGuiRect& b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

void inspectDraw(void* panel, unsigned site)
{
    if (!site || !panel) return;
    WrsrGuiRect rect{};
    getRectangle(panel, &rect);
    recentDraws[drawSequence++ % kRecentDrawCount] = {panel, site, rect};
    if (hovered.panel == panel && sameRectangle(rect, hovered.rectangle)) hovered.drawSite = site;
}

void inspectHit(void* panel, unsigned site)
{
    if (!site || !panel) return;
    WrsrGuiRect rect{};
    getRectangle(panel, &rect);
    const float area = rect.width * rect.height;
    if (!(area >= 4) || (hovered.panel && area > hovered.area)) return;
    hovered = {panel, site, 0, nullptr, nullptr, rect, area};
    for (unsigned i = 1; i <= drawSequence && i <= kRecentDrawCount; ++i) {
        const auto& painted = recentDraws[(drawSequence - i) % kRecentDrawCount];
        if (painted.panel != panel || !sameRectangle(painted.rectangle, rect)) continue;
        hovered.drawSite = painted.site;
        break;
    }
    if (site == profile::toolbar_collision_resume_rva) {
        hovered.action = guiCurrentId ? guiCurrentId
            : reinterpret_cast<const char*>(addr(profile::stock_action_id_rva));
        hovered.label = guiCurrentTooltip;
    }
}

void inspectLabel(unsigned site, const wchar_t* text)
{
    if (hovered.hitSite == profile::toolbar_collision_resume_rva && !hovered.label &&
        site == profile::tooltip_resume_rva) {
        hovered.label = text;
    }
}

int observeDraw(void*, unsigned, WrsrGuiQuad*) { return 1; }
int observeHit(void*, unsigned, WrsrGuiHitTest*) { return 1; }
const wchar_t* observeLabel(void*, unsigned, int, const wchar_t*) { return nullptr; }

bool keyDown(int key)
{
    return imported<c3d::InputKeyState>(profile::key_down_rva)(addr(profile::engine_input_rva), key);
}

struct WinMessage {
    void* window;
    unsigned message;
    size_t wParam;
    long long lParam;
};
using DispatchMessage = long long(*)(const WinMessage*);
DispatchMessage originalMessage;
bool worldKeyboardCaptured, previousKeyboardState;
bool windowKeys[256], windowPresses[256];
wchar_t windowText[256];
unsigned textRead, textWrite;

template<class Fn> Fn engineCallback(unsigned rva)
{
    return reinterpret_cast<Fn>(static_cast<Object>(host->engineModule) + rva);
}

void captureWorldKeyboard(bool capture)
{
    if (worldKeyboardCaptured == capture) return;
    const auto enabled = engineCallback<c3d::InputState>(profile::engine_keyboard_enabled_rva);
    const auto enable = engineCallback<c3d::InputSetKeyboardEnabled>(profile::engine_enable_keyboard_rva);
    auto* input = addr(profile::engine_input_rva);
    if (capture) {
        previousKeyboardState = enabled(input);
        enable(input, false);
    } else {
        enable(input, previousKeyboardState);
        textRead = textWrite = 0;
    }
    worldKeyboardCaptured = capture;
}

long long worldInputMessage(const WinMessage* event)
{
    constexpr unsigned keyDownMessage = 0x100, keyUpMessage = 0x101, charMessage = 0x102;
    constexpr unsigned killFocus = 0x8, destroy = 0x82;
    const unsigned message = event->message;
    if (message == keyDownMessage || message == keyUpMessage) {
        const unsigned scan = static_cast<unsigned>((event->lParam >> 16) & 0x7f) |
                              static_cast<unsigned>((event->lParam >> 17) & 0x80);
        const bool down = message == keyDownMessage;
        if (down && !windowKeys[scan]) windowPresses[scan] = true;
        windowKeys[scan] = down;
        if (worldKeyboardCaptured) return 0;
    } else if (message == charMessage && worldKeyboardCaptured) {
        const unsigned next = (textWrite + 1) % 256;
        if (event->wParam && event->wParam <= 0xffff && next != textRead) {
            windowText[textWrite] = static_cast<wchar_t>(event->wParam);
            textWrite = next;
        }
        return 0;
    } else if (message == killFocus || message == destroy) {
        for (unsigned i = 0; i < 256; ++i) windowKeys[i] = windowPresses[i] = false;
        textRead = textWrite = 0;
        if (message == destroy) captureWorldKeyboard(false);
    }
    return originalMessage(event);
}

int worldKeyDown(int key)
{
    if (key < 0 || key >= 256) return 0;
    return worldKeyboardCaptured ? windowKeys[key] : keyDown(key);
}

int worldKeyPressed(int key)
{
    if (key < 0 || key >= 256) return 0;
    if (worldKeyboardCaptured) return windowPresses[key];
    return imported<c3d::InputKeyState>(profile::key_press_rva)(addr(profile::engine_input_rva), key);
}

wchar_t worldReadCharacter()
{
    if (worldKeyboardCaptured) {
        if (textRead == textWrite) return 0;
        const auto value = windowText[textRead];
        textRead = (textRead + 1) % 256;
        return value;
    }
    const auto active = engineCallback<c3d::InputState>(profile::engine_char_active_rva);
    const auto read = engineCallback<c3d::InputReadCharacter>(profile::engine_read_char_rva);
    auto* input = addr(profile::engine_input_rva);
    return active(input) ? read(input) : 0;
}

struct WorldOverlay {
    void* user;
    unsigned (*update)(void*, void*, const WrsrGuiWorldFrame*);
    void (*draw)(void*, void*, const WrsrGuiWorldFrame*);
};

WorldOverlay overlays[16];
unsigned overlayCount;
void (*originalWorld)(void*);

void renderWorld(void* game)
{
    auto* input = addr(profile::engine_input_rva);
    c3d::Vector3 mouse{};
    imported<c3d::InputMousePosition>(profile::mouse_position_rva)(input, &mouse);
    WrsrGuiWorldFrame frame{
        {static_cast<float>(field<int>(host->exeBase, profile::menu_width_rva)),
         static_cast<float>(field<int>(host->exeBase, profile::menu_height_rva)),
         mouse.x, mouse.y, imported<c3d::InputState>(profile::read_left_press_rva)(input),
         worldKeyPressed(1), fill, printText},
        worldKeyDown, worldKeyPressed, worldReadCharacter,
    };
    const unsigned count = overlayCount;
    unsigned visible = 0;
    bool consumeKeys = false;
    for (unsigned i = 0; i < count; ++i) {
        const auto& overlay = overlays[i];
        const unsigned flags = overlay.update(overlay.user, game, &frame);
        if (flags & WRSR_GUI_WORLD_DRAW) visible |= 1u << i;
        if (flags & WRSR_GUI_WORLD_CONSUME_KEYS) consumeKeys = true;
        if ((flags & WRSR_GUI_WORLD_CONSUME_CLICK) && frame.canvas.clicked) {
            imported<c3d::InputConsumeLeftPress>(profile::left_press_rva)(input);
            frame.canvas.clicked = 0;
        }
    }
    if (consumeKeys) {
        const auto clear = engineCallback<c3d::InputConsumeKeyPress>(profile::engine_consume_key_rva);
        for (int key = 1; key < 256; ++key) clear(input, key);
    }
    captureWorldKeyboard(visible && consumeKeys && originalMessage);
    for (unsigned i = 0; i < 256; ++i) windowPresses[i] = false;
    originalWorld(game);
    if (!visible) return;
    if (!whiteTexture) whiteTexture = loadIcon("editor/white.png");
    if (!whiteTexture) return;

    void* panel = addr(profile::menu_panel_rva);
    WrsrGuiRect previous{};
    getRectangle(panel, &previous);
    imported<c3d::PanelBeginDraw>(profile::begin_panel_rva)(panel, nullptr, false);
    bindCanvas(whiteTexture);
    drawingCanvas = true;
    for (unsigned i = 0; i < count; ++i) {
        const auto& overlay = overlays[i];
        if (visible & (1u << i)) overlay.draw(overlay.user, game, &frame);
    }
    drawingCanvas = false;
    imported<c3d::PanelEndDraw>(profile::end_panel_rva)(panel);
    setRectangle(panel, &previous);
    flushCanvas();
}

extern "C" __declspec(dllimport) int __stdcall VirtualProtect(void*, size_t, unsigned long, unsigned long*);
extern "C" __declspec(dllimport) int __stdcall FlushInstructionCache(void*, const void*, size_t);

int addWorldOverlay(void* user, unsigned (*update)(void*, void*, const WrsrGuiWorldFrame*),
                    void (*draw)(void*, void*, const WrsrGuiWorldFrame*))
{
    if (!update || !draw || overlayCount == sizeof(overlays) / sizeof(*overlays)) return 0;
    if (!originalWorld) {
        void* original = nullptr;
        auto* target = addr(profile::world_gui_rva);
        if (host->installInlineHook(target, reinterpret_cast<void*>(&renderWorld),
            &original, profile::world_gui_bytes, sizeof(profile::world_gui_bytes), "Panel Foundry world canvas")) {
            originalWorld = reinterpret_cast<void(*)(void*)>(original);
        } else {
            // Chain cleanly if another plugin (e.g. Republic UI) already installed a 14-byte ff 25 jump.
            static constexpr Byte jmp[6]{0xff, 0x25, 0x00, 0x00, 0x00, 0x00};
            bool chained = true;
            for (unsigned i = 0; i < 6; ++i) if (target[i] != jmp[i]) { chained = false; break; }
            if (!chained) return 0;
            auto* slot = reinterpret_cast<void**>(target + 6);
            void* prior = *slot;
            if (!prior) return 0;
            originalWorld = reinterpret_cast<void(*)(void*)>(prior);
            unsigned long oldProtect = 0;
            if (!VirtualProtect(slot, sizeof(void*), 0x40u, &oldProtect)) {
                originalWorld = nullptr;
                return 0;
            }
            *slot = reinterpret_cast<void*>(&renderWorld);
            VirtualProtect(slot, sizeof(void*), oldProtect, &oldProtect);
            FlushInstructionCache(reinterpret_cast<void*>(-1), slot, sizeof(void*));
        }
        void* dispatch = nullptr;
        if (host->patchIat(host->exeModule, "USER32.dll", "DispatchMessageW",
                           reinterpret_cast<void*>(&worldInputMessage), &dispatch, "Panel Foundry world text input")) {
            originalMessage = reinterpret_cast<DispatchMessage>(dispatch);
        }
    }
    overlays[overlayCount++] = {user, update, draw};
    return 1;
}

const WrsrGuiWorldCanvasApi worldCanvasApi{sizeof(WrsrGuiWorldCanvasApi), addWorldOverlay};

void drawInspector()
{
    if (!whiteTexture) whiteTexture = loadIcon("editor/white.png");
    if (!whiteTexture || !field<void*>(host->exeBase, profile::menu_font_rva)) return;
    const float width = static_cast<float>(field<int>(host->exeBase, profile::menu_width_rva));
    const float height = static_cast<float>(field<int>(host->exeBase, profile::menu_height_rva));
    const float x = width > 700 ? 18.f : 6.f;
    const float y = height - 166;
    void* panel = addr(profile::menu_panel_rva);
    WrsrGuiRect previous{};
    getRectangle(panel, &previous);
    imported<c3d::PanelBeginDraw>(profile::begin_panel_rva)(panel, nullptr, false);
    bindCanvas(whiteTexture);
    fill(x, y, 408, 96, 0xff242b2b);
    fill(x, y, 408, 2, 0xffc79564);
    if (hovered.panel) {
        const auto& r = hovered.rectangle;
        const float left = r.x - r.width / 2;
        const float top = r.y - r.height / 2;
        if (left >= 0 && top >= 0 && left + r.width <= width && top + r.height <= height) {
            fill(left, top, r.width, 2, 0xffc79564);
            fill(left, top + r.height - 2, r.width, 2, 0xffc79564);
            fill(left, top, 2, r.height, 0xffc79564);
            fill(left + r.width - 2, top, 2, r.height, 0xffc79564);
        }
    }
    imported<c3d::PanelEndDraw>(profile::end_panel_rva)(panel);
    setRectangle(panel, &previous);
    printText(x + 12, y + 10, 0xffc79564, L"Panel Foundry Inspector   /   Ctrl+Shift+I");
    if (hovered.panel) {
        wchar_t line[192];
        using Format = int(*)(wchar_t*, size_t, const wchar_t*, ...);
        const auto format = reinterpret_cast<Format>(addr(profile::format_unicode_rva));
        if (hovered.drawSite) {
            format(line, 192, L"Hit CALL 0x%X   /   Draw CALL 0x%X", hovered.hitSite - 6, hovered.drawSite - 6);
        } else {
            format(line, 192, L"Hit CALL 0x%X", hovered.hitSite - 6);
        }
        printText(x + 12, y + 30, 0xfff6ede0, line);
        if (hovered.action) {
            unsigned i = 0;
            while (i < 56 && hovered.action[i]) {
                line[i] = static_cast<unsigned char>(hovered.action[i]);
                ++i;
            }
            line[i] = 0;
            printText(x + 12, y + 50, 0xfff6ede0, line);
        }
        if (hovered.label) printText(x + 12, y + 70, 0xfff6ede0, hovered.label);
    } else {
        printText(x + 12, y + 30, 0xfff6ede0, L"Hover a control with a native panel hit test.");
    }
    flushCanvas();
}

int inspectWorld(void*, unsigned, WrsrGuiCall* call)
{
    void* const game = reinterpret_cast<void*>(call->integer[0]);
    static bool wasDown;
    const bool ctrl = keyDown(0x1d) || keyDown(0x9d);
    const bool shift = keyDown(0x2a) || keyDown(0x36);
    const bool down = ctrl && shift && keyDown(0x17);
    if (down && !wasDown) {
        inspectorEnabled = !inspectorEnabled;
        host->log("wrsr.gui  inspector %s", inspectorEnabled ? "enabled" : "disabled");
    }
    wasDown = down;
    if (!inspectorEnabled) return 1;

    hovered = {};
    drawSequence = 0;
    inspectThisFrame = true;
    reinterpret_cast<void(*)(void*)>(call->target)(game);
    inspectThisFrame = false;
    drawInspector();
    return 0;
}

struct Site {
    unsigned rva;
    void (*enter)();
    const Byte* bytes;
    size_t size;
    const char* name;
};

template<size_t Size>
constexpr Site adapter(unsigned rva, void (*entry)(), const Byte (&bytes)[Size], const char* name)
{
    return {rva, entry, bytes, Size, name};
}

const Site toolbarSites[]{
    adapter(profile::toolbar_insert_rva, guiAtRelocation, profile::toolbar_insert_bytes, "GUI toolbar insert"),
    adapter(profile::toolbar_texture_rva, guiAtTexture, profile::toolbar_texture_bytes, "GUI toolbar texture"),
    adapter(profile::toolbar_action_id_rva, guiAtActionId, profile::toolbar_action_id_bytes, "GUI toolbar action id"),
    adapter(profile::toolbar_tooltip_rva, guiAtTooltip, profile::toolbar_tooltip_bytes, "GUI toolbar tooltip"),
    adapter(profile::toolbar_activate_rva, guiAtClick, profile::toolbar_activate_bytes, "GUI toolbar activate"),
    adapter(profile::toolbar_guidance_rva, guiAtTutorial, profile::toolbar_guidance_bytes, "GUI toolbar guidance"),
    adapter(profile::toolbar_advance_rva, guiAtSlotEnd, profile::toolbar_advance_bytes, "GUI toolbar advance"),
    adapter(profile::toolbar_append_rva, guiAtToolbarEnd, profile::toolbar_append_bytes, "GUI toolbar append"),
};

constexpr auto menuEntriesSite = adapter(profile::main_menu_end_rva, guiAtMainMenuEnd,
    profile::main_menu_end_bytes, "GUI main menu entries");
constexpr auto menuPagesSite = adapter(profile::main_menu_entry_rva, guiAtMainMenuEntry,
    profile::main_menu_entry_bytes, "GUI main menu pages");
constexpr auto workshopSite = adapter(profile::main_menu_after_workshop_rva, guiAtMainMenuWorkshop,
    profile::main_menu_after_workshop_bytes, "GUI after Workshop");
constexpr auto canvasSite = adapter(profile::menu_canvas_rva, guiAtMenuCanvas,
    profile::menu_canvas_bytes, "GUI menu canvas");
constexpr auto popupSite = adapter(profile::popup_body_rva, guiAtPopupBody,
    profile::popup_body_bytes, "GUI popup bodies");

void setContinuations()
{
    guiSlotLayout = addr(profile::slot_layout_rva);
    guiRelocationResume = addr(profile::relocation_resume_rva);
    guiTextureManager = addr(profile::texture_manager_rva);
    guiBindTexture = addr(profile::bind_texture_rva);
    guiStockActionId = addr(profile::stock_action_id_rva);
    guiActionIdResume = addr(profile::action_id_resume_rva);
    guiLanguage = addr(profile::language_rva);
    guiTooltipResume = addr(profile::tooltip_resume_rva);
    guiStockToolName = addr(profile::stock_tool_name_rva);
    guiFindTool = addr(profile::find_tool_rva);
    guiClickResume = addr(profile::click_resume_rva);
    guiDrawSlot = addr(profile::draw_slot_rva);
    guiTutorialFlag = addr(profile::tutorial_flag_rva);
    guiTutorialTool = addr(profile::tutorial_tool_rva);
    guiTutorialResume = addr(profile::tutorial_resume_rva);
    guiAdvanceSlot = addr(profile::advance_slot_rva);
    guiEducatedSlot = addr(profile::educated_slot_rva);
    guiAfterEducatedSlot = addr(profile::after_educated_slot_rva);
    guiOverflowButton = addr(profile::overflow_button_rva);
    guiToolbarEnd = addr(profile::toolbar_end_rva);
    guiMainMenuWorkshopResume = addr(profile::main_menu_after_workshop_resume_rva);
    guiMenuCanvasResume = addr(profile::menu_canvas_resume_rva);
    guiMainMenuResume = addr(profile::main_menu_resume_rva);
    guiMainMenuStockTitleResume = addr(profile::main_menu_stock_title_resume_rva);
    guiPopupBodyResume = addr(profile::popup_body_resume_rva);
}

bool matches(unsigned rva, const Byte* expected, size_t count)
{
    if (rva + count > host->exeSize) return false;
    for (size_t i = 0; i < count; ++i) {
        if (addr(rva)[i] != expected[i]) return false;
    }
    return true;
}

bool checkAdapter(const Site& site)
{
    reserveNativeCallSpan(site.rva, site.size);
    return matches(site.rva, site.bytes, site.size);
}

bool installAdapter(const Site& site)
{
    // Assembly replays the replaced instructions and jumps back to the game.
    void* unused = nullptr;
    return host->installInlineHook(addr(site.rva), reinterpret_cast<void*>(site.enter),
                                  &unused, site.bytes, site.size, site.name);
}

bool supportedToolbar()
{
    for (const Site& site : toolbarSites) {
        if (!matches(site.rva, site.bytes, site.size)) {
            host->log("wrsr.gui  %s differs from the supported build", site.name);
            return false;
        }
    }
    return matches(kLoadGuiTextures, profile::load_gui_textures_bytes, sizeof(profile::load_gui_textures_bytes));
}

bool installToolbar()
{
    for (const Site& site : toolbarSites) {
        if (!installAdapter(site)) return false;
    }
    void* loader = nullptr;
    if (!host->installInlineHook(addr(kLoadGuiTextures), reinterpret_cast<void*>(&loadTextures),
                                 &loader, profile::load_gui_textures_bytes, sizeof(profile::load_gui_textures_bytes), "GUI managed icons")) return false;
    originalLoad = reinterpret_cast<LoadFn>(loader);
    return true;
}

const WrsrGuiApi api{
    sizeof(WrsrGuiApi), addButton, hookDraw, hookHit, hookLabel, nativeDraw, nativeHit, getRectangle, setRectangle, hookNativeCall, addMainMenuEntry,
    addMainMenuPage, openMainMenuPage, closeMainMenuPage, hookPopupBody,
};
const WrsrGuiMenuApi menuApi{sizeof(WrsrGuiMenuApi), addAfterWorkshop, addCanvas};
const WrsrGuiToolbarIconApi toolbarIconApi{sizeof(WrsrGuiToolbarIconApi), setToolbarIcon};
constexpr WrsrModSetting guiSettings[]{
    {L"Native toolbar", [](void*) -> const wchar_t* { return toolbarReady ? (isRussian() ? L"Доступна" : L"Available") : (isRussian() ? L"Недоступна" : L"Unavailable"); }, nullptr},
    {L"Native menu pages", [](void*) -> const wchar_t* { return menuPageReady ? (isRussian() ? L"Доступны" : L"Available") : (isRussian() ? L"Недоступны" : L"Unavailable"); }, nullptr},
};
constexpr WrsrModMetadata guiMetadata{
    "wrsr_gui", L"Shared native GUI hooks and composition for TesmioLoader plugins.",
    nullptr, guiSettings, sizeof(guiSettings) / sizeof(guiSettings[0]),
};
constexpr WrsrModRussianText guiRussianText[]{
    {guiMetadata.pluginId, guiMetadata.description, L"Общая библиотека для работы плагинов с интерфейсом игры."},
    {guiMetadata.pluginId, guiSettings[0].name, L"Панель действий здания"},
    {guiMetadata.pluginId, guiSettings[1].name, L"Страницы меню"},
};
} // namespace

extern "C" void guiAdvanceToolbar()
{
    currentButton = nullptr;
    guiCurrentTexture = nullptr;
    guiCurrentId = nullptr;
    guiCurrentTooltip = nullptr;
    while (nextButton < buttonCount) {
        Button& entry = buttons[nextButton++];
        if (entry.anchor != guiAnchor || !entry.texture) continue;
        const auto state = entry.api.state ? entry.api.state(entry.api.user, &window) : WRSR_GUI_ENABLED;
        if (state == WRSR_GUI_HIDDEN) continue;
        currentButton = &entry;
        guiCurrentTexture = entry.texture;
        guiCurrentId = entry.api.id;
        const wchar_t* content = entry.api.tooltip(entry.api.user, &window);
        guiCurrentTooltip = content ? content : L"";
        guiCurrentEnabled = state == WRSR_GUI_ENABLED;
        return;
    }
}

extern "C" void guiBeginToolbar(int anchor, void* game, void* panel, void* building, int residents)
{
    if (!toolbarReady || !buttonCount || !building) return;
    guiAnchor = anchor;
    guiStockCount = residents;
    window = {game, panel, building};
    nextButton = 0;
    guiAdvanceToolbar();
}

void composeEntries(void* game, bool afterWorkshop)
{
    auto& index = field<unsigned>(game, kMenuIndex);
    const bool pressed = field<int>(game, profile::menu_pressed_offset) == 1;
    const unsigned selected = field<unsigned>(game, profile::menu_selected_offset);
    for (unsigned i = 0; i < menuEntryCount && index < kMaxNativeIndex; ++i) {
        if (menuEntries[i].afterWorkshop != afterWorkshop) continue;
        const auto& entry = menuEntries[i].api;
        const wchar_t* source = entry.label(entry.user, game);
        if (!source || !*source) continue;
        copyMenuText(game, kMenuItems + ++index * kItemStride, source);
        if (pressed && index == selected) entry.activate(entry.user, game);
    }
}

extern "C" void guiComposeMainMenu(void* game)
{
    if (menuReady) composeEntries(game, false);
}

extern "C" void guiComposeWorkshopEntries(void* game)
{
    if (workshopSupported) composeEntries(game, true);
}

extern "C" void guiDrawMenuCanvas()
{
    void* panel = addr(profile::menu_panel_rva);
    const auto begin = imported<c3d::PanelBeginDraw>(profile::begin_panel_rva);
    if (currentCanvas) {
        if (!whiteTexture) whiteTexture = loadIcon("editor/white.png");
        const void* input = addr(profile::engine_input_rva);
        c3d::Vector3 mouse{};
        imported<c3d::InputMousePosition>(profile::mouse_position_rva)(input, &mouse);
        const bool clicked = imported<c3d::InputState>(profile::read_left_press_rva)(input);
        const bool escapeDown = keyDown(1);
        const bool escape = escapeDown && !canvasEscapeDown;
        canvasEscapeDown = escapeDown;
        WrsrGuiMenuFrame frame{
            static_cast<float>(field<int>(host->exeBase, profile::menu_width_rva)),
            static_cast<float>(field<int>(host->exeBase, profile::menu_height_rva)),
            mouse.x, mouse.y, canvasInputReady && clicked, canvasInputReady && escape, fill, printText,
        };
        canvasInputReady = true;
        if (whiteTexture) {
            begin(panel, nullptr, false);
            bindCanvas(whiteTexture);
            drawingCanvas = true;
            currentCanvas->draw(currentCanvas->user, &frame);
            drawingCanvas = false;
            imported<c3d::PanelEndDraw>(profile::end_panel_rva)(panel);
            flushCanvas();
        }
    }
    begin(panel, nullptr, false);
}

extern "C" int guiComposeMainMenuPage(void* game)
{
    if (currentCanvas) {
        copyMenuText(game, kMenuTitle, L"");
        field<unsigned>(game, kMenuIndex) = 0;
        return 1;
    }
    const auto* page = currentPage;
    if (!page) return 0;
    copyMenuText(game, kMenuTitle, page->title(page->user, game));
    const bool pressed = field<int>(game, profile::menu_pressed_offset) == 1;
    const unsigned selected = field<unsigned>(game, profile::menu_selected_offset);
    const unsigned rows = page->itemCount(page->user, game);
    unsigned visible = 0;
    for (unsigned i = 0; i < rows && i < kMaxVisibleRows; ++i) {
        const wchar_t* source = page->itemLabel(page->user, game, i);
        if (!source || !*source) continue;
        copyMenuText(game, kMenuItems + visible * kItemStride, source);
        if (pressed && visible == selected) page->activate(page->user, game, i);
        ++visible;
    }
    copyMenuText(game, kMenuItems + visible * kItemStride, labelAt(guiLanguage, 614, 0));
    if (pressed && visible == selected) closeMainMenuPage();
    field<unsigned>(game, kMenuIndex) = visible + 1;
    return 1;
}

extern "C" const wchar_t* guiStockRelocationTooltip()
{
    return labelAt(guiLanguage, 0x918, profile::tooltip_resume_rva);
}

extern "C" const wchar_t* guiStockMainMenuTitle()
{
    return labelAt(guiLanguage, 0x257, profile::main_menu_stock_title_resume_rva);
}

extern "C" void guiComposePopupBody(void* popup)
{
    using Body = void(*)(void*);
    auto stock = field<Body>(popup, profile::popup_body_offset);
    if (!stock) stock = reinterpret_cast<Body>(addr(profile::popup_default_body_rva));

    const WrsrGuiPopupBody context{popup, stock, callerRva(reinterpret_cast<void*>(stock))};
    for (unsigned i = 0; i < popupCount; ++i) {
        const auto& hook = popupHooks[i];
        if ((!hook.returnRva || hook.returnRva == context.bodyRva) &&
            !hook.callback(hook.user, &context)) return;
    }
    stock(popup);
}

extern "C" void guiActivate()
{
    const auto& entry = currentButton->api;
    entry.activate(entry.user, &window);
}

extern "C" __declspec(dllexport) const char TsmPluginTargetVersion[] = "0.4.6";
extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "Panel Foundry";
    info->version = "0.4.4";
    if (!wrsr::detail::profileMatches(loader) ||
        !wrsr::detail::guardsMatch(loader, loader->exeBase, profile::image_size, profile::code_guards) ||
        !wrsr::detail::guardsMatch(loader, loader->engineModule, profile::engine_image_size, profile::engine_guards)) {
        host->log("wrsr.gui  executable profile differs. Regenerate it and rebuild.");
        return 1;
    }
    setNativeCallHost(loader);
    toolbarSupported = supportedToolbar();
    for (const Site& site : toolbarSites) reserveNativeCallSpan(site.rva, site.size);
    reserveNativeCallSpan(kLoadGuiTextures, sizeof(profile::load_gui_textures_bytes));
    menuSupported = checkAdapter(menuEntriesSite);
    menuPageSupported = checkAdapter(menuPagesSite);
    workshopSupported = checkAdapter(workshopSite);
    canvasSupported = checkAdapter(canvasSite);
    popupSupported = checkAdapter(popupSite);
    return host->provide(WRSR_GUI_SERVICE, WRSR_GUI_VERSION, &api) &&
        host->provide(WRSR_GUI_MENU_SERVICE, WRSR_GUI_MENU_VERSION, &menuApi) &&
        host->provide(WRSR_GUI_MENU_STYLE_SERVICE, WRSR_GUI_MENU_STYLE_VERSION, &styleApi) &&
        host->provide(WRSR_GUI_TOOLBAR_ICON_SERVICE, WRSR_GUI_TOOLBAR_ICON_VERSION, &toolbarIconApi) &&
        host->provide(WRSR_GUI_WORLD_CANVAS_SERVICE, WRSR_GUI_WORLD_CANVAS_VERSION, &worldCanvasApi) &&
        host->provide(WRSR_GUI_LOCALE_SERVICE, WRSR_GUI_LOCALE_VERSION, &localeApi) && provideConstruction(host) ? 0 : 1;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    setContinuations();
    toolbarReady = toolbarSupported && installToolbar();
    menuReady = menuSupported && installAdapter(menuEntriesSite);
    menuPageReady = menuPageSupported && installAdapter(menuPagesSite);
    popupSupported = popupSupported && installAdapter(popupSite);
    workshopSupported = workshopSupported && installAdapter(workshopSite);
    canvasSupported = canvasSupported && installAdapter(canvasSite);
    if (hookNativeCall(profile::world_gui_call_rva, profile::world_gui_call_bytes,
                       sizeof(profile::world_gui_call_bytes), inspectWorld, nullptr)) {
        hookDraw(0, observeDraw, nullptr);
        hookHit(0, observeHit, nullptr);
        hookLabel(0, observeLabel, nullptr);
    } else {
        host->log("wrsr.gui  inspector unavailable: could not attach to the world GUI frame");
    }
    const auto* metadata = static_cast<const WrsrModMetadataApi*>(
        host->consume(WRSR_MOD_METADATA_SERVICE, WRSR_MOD_METADATA_VERSION));
    if (metadata && metadata->size >= offsetof(WrsrModMetadataApi, addInteger)) metadata->describe(&guiMetadata);
    if (metadata && metadata->size >= sizeof(WrsrModMetadataApi))
        for (const auto& text : guiRussianText) metadata->addRussianText(&text);
    return 0;
}
