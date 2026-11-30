#include "../../gui/menu.h"
#include "../../vendor/tesmio_api.h"
#include "catalog.h"
#include "mod_metadata.h"

extern "C" {
__declspec(dllimport) void* GetModuleHandleW(const wchar_t*);
__declspec(dllimport) unsigned GetModuleFileNameW(void*, wchar_t*, unsigned);
__declspec(dllimport) int MultiByteToWideChar(unsigned, unsigned, const char*, int, wchar_t*, int);
__declspec(dllimport) void* CreateFileW(const wchar_t*, unsigned, unsigned, void*, unsigned, unsigned, void*);
__declspec(dllimport) int GetFileSizeEx(void*, long long*);
__declspec(dllimport) int ReadFile(void*, void*, unsigned, unsigned*, void*);
__declspec(dllimport) int CloseHandle(void*);
__declspec(dllimport) void* GetProcessHeap();
__declspec(dllimport) void* HeapAlloc(void*, unsigned, size_t);
__declspec(dllimport) int HeapFree(void*, unsigned, void*);
}

namespace mod_browser {
namespace {

constexpr unsigned kMaxPath = 520;
constexpr unsigned kMaxSettings = 512;

const TsmHost* host;
const WrsrGuiApi* gui;
const WrsrGuiMenuApi* menu;
wchar_t loaderDirectory[kMaxPath];
WrsrModMetadata metadata[kMaxPlugins];
size_t metadataCount;

extern "C" { int _fltused = 0; }

constexpr char kPageId[] = "wrsr.mod_browser";

struct File {
    char* bytes;
    unsigned size;
    bool truncated;
    ~File() { if (bytes) HeapFree(GetProcessHeap(), 0, bytes); }
};

struct WideFile {
    wchar_t* text;
    size_t size;
    bool truncated;
    ~WideFile() { if (text) HeapFree(GetProcessHeap(), 0, text); }
};

template<size_t Size>
void copy(wchar_t (&out)[Size], Wide input)
{
    size_t length = 0;
    while (length + 1 < Size && length < input.size) {
        const wchar_t ch = input.data[length];
        out[length++] = ch < ' ' ? L' ' : ch;
    }
    if (length < input.size && length && out[length - 1] >= 0xd800 && out[length - 1] <= 0xdbff) --length;
    out[length] = L'\0';
}

template<size_t Size>
bool append(wchar_t (&out)[Size], Wide input)
{
    const auto size = view(out).size;
    if (size + input.size >= Size) return false;
    for (size_t index = 0; index < input.size; ++index) out[size + index] = input.data[index];
    out[size + input.size] = L'\0';
    return true;
}

template<size_t Size>
bool path(wchar_t (&out)[Size], Wide base, const wchar_t* suffix)
{
    if (!base || base.size >= Size) return false;
    copy(out, base);
    return append(out, view(suffix));
}

template<size_t Size>
void decode(wchar_t (&out)[Size], Narrow text)
{
    out[0] = L'\0';
    if (!text) return;
    int converted = MultiByteToWideChar(65001, 8, text.data, static_cast<int>(text.size), out, Size - 1);
    if (!converted) converted = MultiByteToWideChar(0, 0, text.data, static_cast<int>(text.size), out, Size - 1);
    out[converted] = L'\0';
}

bool readFile(const wchar_t* name, unsigned limit, File& output)
{
    constexpr unsigned kGenericRead = 0x80000000;
    constexpr unsigned kShareAll = 7;
    constexpr unsigned kOpenExisting = 3;
    constexpr unsigned kAttributesNormal = 0x80;
    void* const file = CreateFileW(name, kGenericRead, kShareAll, nullptr, kOpenExisting, kAttributesNormal, nullptr);
    if (!file || file == reinterpret_cast<void*>(-1)) return false;
    long long length = 0;
    if (!GetFileSizeEx(file, &length) || length <= 0) {
        CloseHandle(file);
        return false;
    }
    const unsigned bytes = length < limit ? static_cast<unsigned>(length) : limit;
    auto* contents = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, bytes));
    unsigned count = 0;
    const bool read = contents && ReadFile(file, contents, bytes, &count, nullptr) && count;
    CloseHandle(file);
    if (!read) {
        if (contents) HeapFree(GetProcessHeap(), 0, contents);
        return false;
    }
    output.bytes = contents;
    output.size = count;
    output.truncated = length > count;
    return true;
}

bool readWideFile(const wchar_t* path, WideFile& output)
{
    constexpr unsigned kMaxConfigBytes = 512 * 1024;
    File raw{};
    if (!readFile(path, kMaxConfigBytes, raw)) return false;
    output.truncated = raw.truncated;
    const auto* bytes = reinterpret_cast<const unsigned char*>(raw.bytes);
    const bool utf16le = raw.size >= 2 && bytes[0] == 0xff && bytes[1] == 0xfe;
    const bool utf16be = raw.size >= 2 && bytes[0] == 0xfe && bytes[1] == 0xff;
    if (utf16le || utf16be) {
        const size_t size = (raw.size - 2) / 2;
        auto* text = static_cast<wchar_t*>(HeapAlloc(GetProcessHeap(), 0, (size + 1) * sizeof(wchar_t)));
        if (!text) return false;
        for (size_t index = 0; index < size; ++index) {
            const auto* pair = bytes + 2 + index * 2;
            text[index] = static_cast<wchar_t>(utf16le ? (pair[1] << 8) | pair[0] : (pair[0] << 8) | pair[1]);
        }
        text[size] = L'\0';
        output.text = text;
        output.size = size;
        return true;
    }
    const bool utf8bom = raw.size >= 3 && bytes[0] == 0xef && bytes[1] == 0xbb && bytes[2] == 0xbf;
    const char* first = raw.bytes + (utf8bom ? 3 : 0);
    const int byteCount = static_cast<int>(raw.size - (first - raw.bytes));
    if (!byteCount) return false;
    unsigned encoding = 65001;
    unsigned flags = 8;
    int size = MultiByteToWideChar(encoding, flags, first, byteCount, nullptr, 0);
    if (!size) {
        encoding = 0;
        flags = 0;
        size = MultiByteToWideChar(encoding, flags, first, byteCount, nullptr, 0);
    }
    if (size <= 0) return false;
    auto* text = static_cast<wchar_t*>(HeapAlloc(GetProcessHeap(), 0, (size + 1) * sizeof(wchar_t)));
    if (!text) return false;
    size = MultiByteToWideChar(encoding, flags, first, byteCount, text, size);
    if (!size) {
        HeapFree(GetProcessHeap(), 0, text);
        return false;
    }
    text[size] = L'\0';
    output.text = text;
    output.size = static_cast<size_t>(size);
    return true;
}

Wide parentOf(Wide file)
{
    size_t end = file.size;
    while (end && file.data[end - 1] != L'\\' && file.data[end - 1] != L'/') --end;
    return end > 1 ? prefix(file, end - 1) : Wide{};
}

Wide basename(Wide file)
{
    size_t end = file.size;
    while (end && file.data[end - 1] != L'\\' && file.data[end - 1] != L'/') --end;
    return suffix(file, end);
}

bool setLoaderDirectory()
{
    void* const loader = GetModuleHandleW(L"tesmioloader.dll");
    if (!loader) return false;
    const unsigned count = GetModuleFileNameW(loader, loaderDirectory, kMaxPath);
    if (!count || count >= kMaxPath) return false;
    const auto dir = parentOf({loaderDirectory, count});
    loaderDirectory[dir.size] = L'\0';
    return static_cast<bool>(dir);
}

struct ActiveMod {
    wchar_t name[192];
    wchar_t version[64];
    wchar_t file[kMaxPath];
    wchar_t id[256];
};

ActiveMod active[kMaxPlugins];
unsigned activeCount;
unsigned uncertainCount;
bool catalogComplete;
StartupCatalog catalog{};

void loadCatalog()
{
    activeCount = 0;
    uncertainCount = 0;
    catalogComplete = false;
    wchar_t logPath[kMaxPath];
    if (!path(logPath, view(loaderDirectory), L"\\tesmioloader.log")) return;
    File log{};
    if (!readFile(logPath, 4 * 1024 * 1024, log)) return;
    readStartupCatalog({log.bytes, log.size}, catalog);
    catalogComplete = catalog.complete;
    if (catalogComplete) {
        for (size_t index = 0; index < catalog.count; ++index) {
            const auto& record = catalog.records[index];
            if (record.activation == Activation::Inactive) continue;
            if (record.activation == Activation::Uncertain) {
                ++uncertainCount;
                continue;
            }
            ActiveMod& mod = active[activeCount];
            decode(mod.file, record.path);
            void* const module = GetModuleHandleW(mod.file);
            if (!mod.file[0] || !module) {
                ++uncertainCount;
                continue;
            }
            const auto leaf = basename(view(mod.file));
            copy(mod.id, prefix(leaf, leaf.size - 4));
            decode(mod.name, record.name);
            if (!mod.name[0]) copy(mod.name, view(mod.id));
            decode(mod.version, record.version);
            ++activeCount;
        }
    }
    host->log("mod browser  active %u, uncertain %u, startup catalog %s",
              activeCount, uncertainCount, catalogComplete ? "complete" : "unavailable");
}

bool validId(const char* id)
{
    const Narrow name = view(id);
    if (!name || name.size >= 256) return false;
    for (const char ch : name) {
        if (ch == '/' || ch == '\\' || ch == ':' || ch < ' ') return false;
    }
    return true;
}

int describe(const WrsrModMetadata* mod)
{
    if (!mod || !validId(mod->pluginId) || (!mod->settings && mod->settingCount) ||
        mod->settingCount > kMaxSettings || metadataCount == kMaxPlugins) return 0;
    const auto id = view(mod->pluginId);
    for (size_t index = 0; index < metadataCount; ++index) {
        if (equalsFolded(id, view(metadata[index].pluginId))) return 0;
    }
    metadata[metadataCount++] = *mod;
    return 1;
}

bool matchesPlugin(const ActiveMod& mod, const char* pluginId)
{
    wchar_t id[256];
    decode(id, view(pluginId));
    return equalsFolded(view(id), view(mod.id));
}

const WrsrModMetadata* details(const ActiveMod& mod)
{
    for (size_t i = 0; i < metadataCount; ++i) {
        if (matchesPlugin(mod, metadata[i].pluginId)) return &metadata[i];
    }
    return nullptr;
}

struct Package {
    wchar_t root[kMaxPath];
    wchar_t id[160];
    wchar_t author[160];
    wchar_t description[320];
    wchar_t pluginId[256];
    wchar_t dll[kMaxPath];
    wchar_t target[256];
    wchar_t defaults[kMaxPath];
};

void manifestField(void* state, Wide section, Wide key, Wide value)
{
    auto& package = *static_cast<Package*>(state);
    if (equalsFolded(section, view(L"mod"))) {
        if (equalsFolded(key, view(L"id"))) copy(package.id, value);
        if (equalsFolded(key, view(L"author"))) copy(package.author, value);
        if (equalsFolded(key, view(L"description"))) copy(package.description, value);
        if (equalsFolded(key, view(L"plugin"))) copy(package.pluginId, value);
    } else if (equalsFolded(section, view(L"hooks")) && equalsFolded(key, view(L"dll"))) {
        copy(package.dll, value);
    } else if (equalsFolded(section, view(L"autoload")) && equalsFolded(key, view(L"target"))) {
        copy(package.target, value);
    } else if (equalsFolded(section, view(L"configuration")) && equalsFolded(key, view(L"defaults"))) {
        copy(package.defaults, value);
    }
}

Package selectedPackage;

void readManifest(const ActiveMod& mod)
{
    selectedPackage.root[0] = L'\0';
    const auto id = view(mod.id);
    const auto leaf = basename(view(mod.file));
    Wide folder = parentOf(view(mod.file));
    for (unsigned depth = 0; depth < 4 && folder; ++depth, folder = parentOf(folder)) {
        if (equalsFolded(folder, view(loaderDirectory))) break;
        const wchar_t* files[] = {L"\\rmm.mod.ini", L"\\soviet.mod.ini"};
        for (const wchar_t* name : files) {
            wchar_t manifest[kMaxPath];
            if (!path(manifest, folder, name)) continue;
            WideFile contents{};
            if (!readWideFile(manifest, contents)) continue;
            Package& p = selectedPackage;
            p.id[0] = p.author[0] = p.description[0] = p.pluginId[0] = L'\0';
            p.dll[0] = p.target[0] = p.defaults[0] = L'\0';
            visitIni({contents.text, contents.size}, manifestField, &p);
            if (equalsFolded(view(p.pluginId), id) || equalsFolded(view(p.target), id) ||
                equalsFolded(basename(view(p.dll)), leaf)) {
                copy(p.root, folder);
                return;
            }
        }
    }
}

bool validRelativePath(Wide relative)
{
    if (!relative || *relative.data == L'\\' || *relative.data == L'/') return false;
    for (size_t index = 0; index < relative.size;) {
        size_t end = index;
        while (end < relative.size && relative.data[end] != L'/' && relative.data[end] != L'\\') {
            if (relative.data[end] == L':' || relative.data[end] < ' ') return false;
            ++end;
        }
        const Wide part{relative.data + index, end - index};
        if (!part || equalsFolded(part, view(L"..")) || relative.data[end - 1] == L'.' ||
            relative.data[end - 1] == L' ') return false;
        index = end + 1;
    }
    return true;
}

enum class SettingSource { Reported, PackagedIni, LoaderIni, LocalIni, UserIni };

struct Setting {
    wchar_t section[96];
    wchar_t key[128];
    wchar_t value[512];
    SettingSource source;
    bool truncated;
};

Setting settings[kMaxSettings];
unsigned settingCount;
bool settingsTruncated;

const wchar_t* sourceLabel(SettingSource source)
{
    switch (source) {
        case SettingSource::Reported: return L"Live setting";
        case SettingSource::PackagedIni: return L"Packaged INI";
        case SettingSource::LoaderIni: return L"Loader directory INI";
        case SettingSource::LocalIni: return L"Loader plugins override INI";
        case SettingSource::UserIni: return L"User override INI";
    }
    return L"INI";
}

bool isCredential(Wide key)
{
    const wchar_t* exact[] = {L"password", L"passwd", L"login_password", L"api_key", L"secret", L"api_secret",
                            L"client_secret", L"access_token", L"refresh_token", L"auth_token", L"private_key"};
    for (const wchar_t* candidate : exact) {
        if (equalsFolded(key, view(candidate))) return true;
    }
    return false;
}

void addSetting(void* context, Wide section, Wide key, Wide value)
{
    if (settingCount == kMaxSettings) {
        settingsTruncated = true;
        return;
    }
    Setting& setting = settings[settingCount++];
    copy(setting.section, section);
    copy(setting.key, key);
    const Wide displayed = isCredential(key) ? view(L"(hidden)") : value;
    copy(setting.value, displayed);
    setting.source = *static_cast<const SettingSource*>(context);
    setting.truncated = displayed.size > view(setting.value).size;
}

bool readIni(const wchar_t* file, SettingSource source)
{
    WideFile text{};
    if (!readWideFile(file, text)) return false;
    Wide content{text.text, text.size};
    if (text.truncated) {
        while (content && content.data[content.size - 1] != L'\n') --content.size;
        settingsTruncated = true;
    }
    visitIni(content, addSetting, &source);
    return true;
}

void collectSettings(const ActiveMod& mod)
{
    settingCount = 0;
    settingsTruncated = false;
    if (const auto* info = details(mod)) {
        SettingSource source = SettingSource::Reported;
        for (size_t index = 0; index < info->settingCount; ++index) {
            const auto& setting = info->settings[index];
            if (setting.name && *setting.name && setting.value) {
                addSetting(&source, {}, view(setting.name), view(setting.value(setting.user)));
            }
        }
    }

    wchar_t iniName[260];
    copy(iniName, view(mod.id));
    if (!append(iniName, view(L".ini"))) return;
    wchar_t packaged[kMaxPath];
    bool havePackaged = false;
    const Wide manifestConfig = view(selectedPackage.defaults);
    if (selectedPackage.root[0] && validRelativePath(manifestConfig) &&
        path(packaged, view(selectedPackage.root), L"\\") && append(packaged, manifestConfig)) {
        havePackaged = readIni(packaged, SettingSource::PackagedIni);
    }
    if (!havePackaged && path(packaged, parentOf(view(mod.file)), L"\\") && append(packaged, view(iniName))) {
        havePackaged = readIni(packaged, SettingSource::PackagedIni);
    }

    wchar_t overrides[kMaxPath];
    if (path(overrides, view(loaderDirectory), L"\\") && append(overrides, view(iniName))) {
        readIni(overrides, SettingSource::LoaderIni);
    }
    if (path(overrides, view(loaderDirectory), L"\\plugins\\") && append(overrides, view(iniName)) &&
        (!havePackaged || !equalsFolded(view(overrides), view(packaged)))) {
        readIni(overrides, SettingSource::LocalIni);
    }
    if (path(overrides, view(loaderDirectory), L"\\user_config\\") && append(overrides, view(iniName))) {
        readIni(overrides, SettingSource::UserIni);
    }
}

constexpr unsigned kBackground = 0xff242b2b;
constexpr unsigned kSidebar = 0xff303737;
constexpr unsigned kCard = 0xff34403f;
constexpr unsigned kHover = 0xff526260;
constexpr unsigned kControl = 0xff414f4e;
constexpr unsigned kBorder = 0xff59635d;
constexpr unsigned kAccent = 0xffc79564;
constexpr unsigned kInk = 0xfff6ede0;
constexpr unsigned kMuted = 0xffcac5b8;

constexpr unsigned kMaxIntegerSettings = 256;
WrsrModIntegerSetting integers[kMaxIntegerSettings];
unsigned integerCount;
unsigned editable[kMaxIntegerSettings];
unsigned editableCount;

int addInteger(const WrsrModIntegerSetting* setting)
{
    if (!setting || !validId(setting->pluginId) || !validId(setting->id) || !setting->name || !*setting->name ||
        !setting->get || !setting->set || setting->minimum > setting->defaultValue ||
        setting->defaultValue > setting->maximum || setting->step <= 0 || integerCount == kMaxIntegerSettings) return 0;
    for (unsigned index = 0; index < integerCount; ++index) {
        const auto& old = integers[index];
        if (equalsFolded(view(setting->id), view(old.id)) &&
            equalsFolded(view(setting->pluginId), view(old.pluginId))) return 0;
    }
    integers[integerCount++] = *setting;
    return 1;
}

enum class Tab { Details, Settings, Files };
Tab tab;
unsigned selectedMod, modPage, settingPage;
bool settingFailed;

struct Box {
    float x, y, w, h;
};

void paint(const WrsrGuiMenuFrame& frame, Box box, unsigned color)
{
    frame.fill(box.x, box.y, box.w, box.h, color);
}

bool over(const WrsrGuiMenuFrame& frame, Box box)
{
    return frame.pointerX >= box.x && frame.pointerX < box.x + box.w &&
           frame.pointerY >= box.y && frame.pointerY < box.y + box.h;
}

void textLine(const WrsrGuiMenuFrame& frame, float x, float y, float width, Wide text, unsigned color = kInk)
{
    wchar_t line[256];
    const unsigned budget = width > 0 ? static_cast<unsigned>(width / 8) : 0;
    if (!budget || !text) return;
    if (text.size > budget && budget > 1) {
        copy(line, prefix(text, budget - 1));
        append(line, view(L"…"));
    } else {
        copy(line, text);
    }
    frame.text(x, y, color, line);
}

void paragraph(const WrsrGuiMenuFrame& frame, Box box, Wide text, unsigned color = kInk)
{
    const unsigned limit = box.w > 8 ? static_cast<unsigned>(box.w / 8) : 1;
    for (float y = box.y; text && y + 18 <= box.y + box.h; y += 22) {
        unsigned length = text.size < limit ? static_cast<unsigned>(text.size) : limit;
        if (length < text.size && !space(text.data[length])) {
            unsigned boundary = length;
            while (boundary && !space(text.data[boundary])) --boundary;
            if (boundary > length / 2) length = boundary;
        }
        textLine(frame, box.x, y, box.w, y + 40 > box.y + box.h ? text : prefix(text, length), color);
        if (text.data[length - 1] >= 0xd800 && text.data[length - 1] <= 0xdbff) --length;
        text = trim(suffix(text, length ? length : 1));
    }
}

bool button(const WrsrGuiMenuFrame& frame, Box box, const wchar_t* label, bool selected = false, bool enabled = true, unsigned background = kCard)
{
    const bool hover = enabled && over(frame, box);
    paint(frame, box, hover ? kHover : background);
    if (selected) paint(frame, {box.x, box.y, 3, box.h}, kAccent);
    textLine(frame, box.x + 10, box.y + (box.h - 16) / 2, box.w - 18, view(label),
             enabled ? kInk : kMuted);
    return hover && frame.clicked;
}

void chooseMod(unsigned index)
{
    selectedMod = index;
    const auto& mod = active[index];
    readManifest(mod);
    collectSettings(mod);
    editableCount = 0;
    for (unsigned i = 0; i < integerCount; ++i) {
        if (matchesPlugin(mod, integers[i].pluginId)) editable[editableCount++] = i;
    }
    settingPage = 0;
    settingFailed = false;
}

void number(wchar_t (&out)[16], int value)
{
    wchar_t reverse[12];
    unsigned magnitude = value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);
    unsigned count = 0;
    do {
        reverse[count++] = static_cast<wchar_t>(L'0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);
    unsigned offset = 0;
    if (value < 0) out[offset++] = L'-';
    while (count) out[offset++] = reverse[--count];
    out[offset] = L'\0';
}

void facts(const WrsrGuiMenuFrame& frame, Box box, const wchar_t* heading, Wide first, Wide second = {})
{
    paint(frame, box, kCard);
    textLine(frame, box.x + 14, box.y + 10, box.w - 28, view(heading), kAccent);
    paragraph(frame, {box.x + 14, box.y + 33, box.w - 28, box.h - (second ? 58 : 38)}, first);
    if (second) textLine(frame, box.x + 14, box.y + box.h - 25, box.w - 28, second, kMuted);
}

void drawDetails(const WrsrGuiMenuFrame& frame, Box box)
{
    const auto& mod = active[selectedMod];
    const auto* info = details(mod);
    const auto* desc = info && info->description ? info->description : selectedPackage.root[0] ? selectedPackage.description : L"";
    const auto* author = info && info->author ? info->author : selectedPackage.root[0] ? selectedPackage.author : L"";
    const float half = (box.w - 10) / 2;
    facts(frame, {box.x, box.y, half, 66}, L"Version", view(mod.version[0] ? mod.version : L"Unavailable"));
    facts(frame, {box.x + half + 10, box.y, half, 66}, L"Author", view(*author ? author : L"Unspecified"));
    facts(frame, {box.x, box.y + 78, box.w, box.h > 242 ? 164 : box.h - 78}, L"About", view(*desc ? desc : L"No description provided."));
}

void drawFiles(const WrsrGuiMenuFrame& frame, Box box)
{
    const auto& mod = active[selectedMod];
    facts(frame, {box.x, box.y, box.w, 64}, L"Plugin ID", view(mod.id));
    facts(frame, {box.x, box.y + 76, box.w, box.h - 76}, L"Loaded DLL", view(mod.file),
          selectedPackage.root[0] ? view(selectedPackage.id) : Wide{});
}

void drawInteger(const WrsrGuiMenuFrame& frame, Box box, const WrsrModIntegerSetting& setting)
{
    paint(frame, box, kCard);
    textLine(frame, box.x + 12, box.y + 9, box.w - 24, view(setting.name), kAccent);
    const int value = setting.get(setting.user);
    wchar_t digits[16];
    number(digits, value);
    const float y = box.y + 29;
    textLine(frame, box.x + 48, y + 6, 55, view(digits));
    long long next = value;
    bool write = false;
    if (button(frame, {box.x + 10, y, 28, 28}, L"-", false, value > setting.minimum, kControl)) {
        next -= setting.step;
        write = true;
    }
    if (button(frame, {box.x + 108, y, 28, 28}, L"+", false, value < setting.maximum, kControl)) {
        next += setting.step;
        write = true;
    }
    if (button(frame, {box.x + 146, y, 82, 28}, L"Reset", false, value != setting.defaultValue, kControl)) {
        next = setting.defaultValue;
        write = true;
    }
    if (write) {
        if (next < setting.minimum) next = setting.minimum;
        if (next > setting.maximum) next = setting.maximum;
        settingFailed = !setting.set(setting.user, static_cast<int>(next));
        if (!settingFailed) collectSettings(active[selectedMod]);
    }
    paragraph(frame, {box.x + 12, y + 34, box.w - 24, 46}, view(setting.description), kMuted);
    if (setting.requiresRestart) textLine(frame, box.x + 242, y + 6, box.w - 254, view(L"Requires restart"), kMuted);
}

void drawSettings(const WrsrGuiMenuFrame& frame, Box box)
{
    const unsigned total = editableCount + settingCount;
    if (!total) {
        facts(frame, box, L"Settings", view(L"This plugin has no settings to display."));
        return;
    }
    constexpr float slot = 112;
    const unsigned perPage = box.h >= slot + 36 ? static_cast<unsigned>((box.h - 36) / slot) : 1;
    const unsigned first = settingPage * perPage;
    for (unsigned i = first; i < total && i < first + perPage; ++i) {
        const Box row{box.x, box.y + slot * (i - first), box.w, slot - 8};
        if (i < editableCount) {
            drawInteger(frame, row, integers[editable[i]]);
        } else {
            const auto& setting = settings[i - editableCount];
            wchar_t heading[232];
            copy(heading, view(setting.section));
            if (heading[0]) append(heading, view(L"  /  "));
            append(heading, view(setting.key));
            facts(frame, row, heading, view(setting.value[0] ? setting.value : L"(empty)"), view(sourceLabel(setting.source)));
        }
    }
    const float y = box.y + box.h - 28;
    if (total > perPage && button(frame, {box.x, y, 90, 28}, L"Previous", false, settingPage > 0)) --settingPage;
    if (total > perPage && button(frame, {box.x + 98, y, 65, 28}, L"Next", false, first + perPage < total)) ++settingPage;
    if (settingFailed) {
        textLine(frame, box.x + 175, y + 6, box.w - 175, view(L"Could not save the setting."), kAccent);
    } else if (settingsTruncated) {
        textLine(frame, box.x + 175, y + 6, box.w - 175, view(L"Some values were shortened."), kMuted);
    }
}

void drawBrowser(void*, const WrsrGuiMenuFrame* context)
{
    const auto& frame = *context;
    const float w = frame.width < 1000 ? frame.width - 48 : 952;
    const float h = frame.height < 650 ? frame.height - 48 : 592;
    const float x = (frame.width - w) / 2;
    const float y = (frame.height - h) / 2;
    const float sidebar = w * 0.30f;
    paint(frame, {x - 1, y - 1, w + 2, h + 2}, kBorder);
    paint(frame, {x, y, w, h}, kBackground);
    paint(frame, {x, y, w, 3}, kAccent);
    paint(frame, {x, y + 56, sidebar, h - 56}, kSidebar);
    textLine(frame, x + 20, y + 20, w - 145, view(L"THE REPUBLIC LEDGER"));
    if (frame.escapePressed || button(frame, {x + w - 98, y + 14, 80, 28}, L"Back")) {
        gui->closeMainMenuPage();
        return;
    }

    wchar_t count[16], heading[72];
    number(count, static_cast<int>(activeCount));
    copy(heading, view(L"Active mods  /  "));
    append(heading, view(count));
    textLine(frame, x + 16, y + 72, sidebar - 32, view(heading), kAccent);
    if (!catalogComplete || !activeCount) {
        paragraph(frame, {x + 16, y + 106, sidebar - 32, 88},
                  view(catalogComplete ? L"No active TesmioLoader plugins found." : L"TesmioLoader startup records are unavailable."));
        return;
    }
    const unsigned perPage = h >= 220 ? static_cast<unsigned>((h - 150) / 36) : 1;
    const unsigned first = modPage * perPage;
    for (unsigned i = first; i < activeCount && i < first + perPage; ++i) {
        if (button(frame, {x + 12, y + 103 + (i - first) * 36, sidebar - 24, 32},
                   active[i].name, selectedMod == i)) chooseMod(i);
    }
    if (activeCount > perPage) {
        if (button(frame, {x + 12, y + h - 39, 83, 28}, L"Previous", false, modPage > 0)) --modPage;
        if (button(frame, {x + 102, y + h - 39, 65, 28}, L"Next", false, first + perPage < activeCount)) ++modPage;
    } else if (uncertainCount) {
        textLine(frame, x + 16, y + h - 33, sidebar - 32, view(L"Some statuses unavailable"), kMuted);
    }

    const float right = x + sidebar + 18;
    const float inner = w - sidebar - 36;
    textLine(frame, right, y + 69, inner, view(active[selectedMod].name));
    const float tabWidth = (inner - 16) / 3;
    if (button(frame, {right, y + 99, tabWidth, 32}, L"Details", tab == Tab::Details)) tab = Tab::Details;
    if (button(frame, {right + tabWidth + 8, y + 99, tabWidth, 32}, L"Settings", tab == Tab::Settings)) {
        collectSettings(active[selectedMod]);
        tab = Tab::Settings;
    }
    if (button(frame, {right + (tabWidth + 8) * 2, y + 99, tabWidth, 32}, L"Files", tab == Tab::Files)) tab = Tab::Files;
    const Box body{right, y + 145, inner, h - 161};
    switch (tab) {
        case Tab::Details: drawDetails(frame, body); break;
        case Tab::Settings: drawSettings(frame, body); break;
        case Tab::Files: drawFiles(frame, body); break;
    }
}

const wchar_t* menuLabel(void*, void*) { return L"Mods"; }

void openBrowser(void*, void*)
{
    loadCatalog();
    tab = Tab::Details;
    modPage = 0;
    if (activeCount) chooseMod(0);
    gui->openMainMenuPage(kPageId);
}

constexpr WrsrGuiMenuEntry entry{"wrsr.mod_browser.open", 10, nullptr, menuLabel, openBrowser};
const WrsrModMetadataApi metadataService{sizeof(WrsrModMetadataApi), describe, addInteger};

const WrsrModMetadata selfInfo{
    "wrsr_mod_browser",
    L"See which TesmioLoader plugins are running and edit the settings they let you change.",
    nullptr, nullptr, 0,
};

} // namespace
} // namespace mod_browser

extern "C" __declspec(dllexport) const char TsmPluginTargetVersion[] = "0.4.6";
extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    using namespace mod_browser;
    host = loader;
    info->name = "The Republic Ledger";
    info->version = "0.2.1";
    return setLoaderDirectory() &&
        host->provide(WRSR_MOD_METADATA_SERVICE, WRSR_MOD_METADATA_VERSION, &metadataService) ? 0 : 1;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    using namespace mod_browser;
    gui = static_cast<const WrsrGuiApi*>(host->consume(WRSR_GUI_SERVICE, WRSR_GUI_VERSION));
    constexpr size_t requiredGuiSize = offsetof(WrsrGuiApi, closeMainMenuPage) + sizeof(WrsrGuiApi::closeMainMenuPage);
    menu = static_cast<const WrsrGuiMenuApi*>(host->consume(WRSR_GUI_MENU_SERVICE, WRSR_GUI_MENU_VERSION));
    if (!gui || gui->size < requiredGuiSize || !menu || menu->size < sizeof(WrsrGuiMenuApi)) {
        host->log("mod browser  Panel Foundry menu service unavailable");
        return 1;
    }
    describe(&selfInfo);
    if (!menu->addCanvas(kPageId, drawBrowser, nullptr) || !menu->addAfterWorkshop(&entry)) {
        host->log("mod browser  could not register the native Mods menu");
        return 1;
    }
    return 0;
}
