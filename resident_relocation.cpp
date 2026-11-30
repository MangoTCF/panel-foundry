#include "vendor/tesmio_api.h"
#include "gui/wrsr_gui.h"
#include "gui/profile_check.h"
#include "mods/mod_browser/mod_metadata.h"

extern "C" {
__declspec(dllimport) void* GetProcessHeap();
__declspec(dllimport) void* HeapAlloc(void*, unsigned long, size_t);
__declspec(dllimport) int HeapFree(void*, unsigned long, void*);
__declspec(dllimport) int GetModuleHandleExA(unsigned long, const char*, void**);
__declspec(dllimport) unsigned long GetModuleFileNameA(void*, char*, unsigned long);
__declspec(dllimport) unsigned long GetFileAttributesA(const char*);
__declspec(dllimport) unsigned GetPrivateProfileIntA(const char*, const char*, int, const char*);
__declspec(dllimport) unsigned long long GetTickCount64();
__declspec(dllimport) unsigned GetPrivateProfileStringA(const char*, const char*, const char*, char*, unsigned, const char*);
__declspec(dllimport) int WritePrivateProfileStringA(const char*, const char*, const char*, const char*);
int _fltused = 0;
}

namespace {
namespace profile = wrsr_profile;
using Byte = unsigned char;
using Object = Byte*;
using UInt = unsigned int;

constexpr UInt kRelocationClick = profile::relocation_click_rva;
constexpr UInt kTransferResident = profile::transfer_resident_rva;
constexpr UInt kWorldBuildings = 0x11bb8;
constexpr UInt kOpenPanels = 0xcb60;
constexpr UInt kMode = 0xd4c8;
constexpr UInt kModeBuilding = 0xd338;
constexpr UInt kModePanel = 0xd340;
constexpr UInt kPanelBuilding = 0x240;
constexpr UInt kTooltipText = 0xd640;
constexpr UInt kTooltipDuration = 0xf640;
constexpr unsigned kPreviewDelayMs = 1100;
constexpr UInt kBuildingType = 0x318;
constexpr UInt kResidenceType = 2;
constexpr UInt kResidents = 0xbc0;
constexpr UInt kParent = 0xc8;
constexpr UInt kChildren = 0xb0;
constexpr size_t kChildSlots = 3;
constexpr UInt kHome = 0x20;
constexpr UInt kEducation = 0xa8;
constexpr UInt kActiveEmergency = 0x660;
constexpr UInt kResidenceSubtype = 0x36c;
constexpr UInt kStudentResidence = 1;
constexpr int kDefaultBatchLimit = 10;
constexpr int kMinBatchLimit = 1;
constexpr int kMaxBatchLimit = 100;
constexpr char kConfig[] = "plugins\\resident_relocation.ini";
constexpr char kPersonalConfig[] = "user_config\\resident_relocation.ini";
constexpr char kSection[] = "relocation";
constexpr char kBatchKey[] = "batch_limit";
int batchLimit = kDefaultBatchLimit;

constexpr UInt kEngineInput = profile::engine_input_rva;
constexpr UInt kGuiScale = profile::gui_scale_rva;

struct Vec3 { float x, y, z; };

struct ObjectRange {
    Object* begin;
    Object* end;

    size_t size() const { return begin == end ? 0 : static_cast<size_t>(end - begin); }
};

template<class T>
T& field(Object object, size_t offset)
{
    return *reinterpret_cast<T*>(object + offset);
}

const TsmHost* host = nullptr;

Object addr(UInt rva)
{
    return host->exeBase + rva;
}

template<class Fn>
Fn native(UInt rva)
{
    return reinterpret_cast<Fn>(addr(rva));
}

template<class Fn>
Fn imported(UInt iatRva)
{
    return field<Fn>(host->exeBase, iatRva);
}

bool canUseResidence(Object building)
{
    return building && field<Object>(building, kBuildingType) &&
        field<UInt>(field<Object>(building, kBuildingType), 0x368) == kResidenceType &&
        field<float>(building, 0x604) >= 1.0f &&
        !field<Object>(building, 0x5d0) && !field<Byte>(building, 0xea8);
}

int freeFlats(Object building)
{
    Object stats = field<Object>(building, 0x970);
    if (!stats) return 0;
    const float capacity = field<float>(stats, 0x8c);
    if (!(capacity >= 1.0f && capacity <= 1000000.0f)) return 0;

    int free = static_cast<int>(capacity);
    const auto residents = field<ObjectRange>(building, kResidents);
    for (Object* slot = residents.begin; slot != residents.end && free > 0; ++slot) {
        if (!field<Object>(*slot, kParent)) --free;
    }
    return free;
}

bool canReceive(Object building)
{
    return canUseResidence(building) && freeFlats(building) > 0;
}

bool canSupply(Object source, Object destination)
{
    return source != destination && canUseResidence(source) &&
        field<ObjectRange>(source, kResidents).size() != 0;
}

UInt randomBelow(UInt limit)
{
    const auto rand = imported<int(*)()>(profile::random_rva);
    const auto value = (static_cast<UInt>(rand()) << 15) | static_cast<UInt>(rand());
    return value % limit;
}

bool isStudentResidence(Object building)
{
    return field<UInt>(field<Object>(building, kBuildingType), kResidenceSubtype) == kStudentResidence;
}

int householdSize(Object person, Object source)
{
    if (field<Object>(person, kHome) != source || field<Object>(person, kParent) ||
        field<Object>(person, kActiveEmergency)) return 0;

    int size = 1;
    for (size_t index = 0; index < kChildSlots; ++index) {
        const Object child = field<Object>(person, kChildren + index * sizeof(Object));
        if (!child) continue;
        if (field<Object>(child, kHome) != source || field<Object>(child, kActiveEmergency)) return 0;
        ++size;
    }
    return size;
}

int fittingHouseholdSize(Object person, Object source, int peopleLeft, bool toStudentHousing)
{
    const int size = householdSize(person, source);
    if (!size || size > peopleLeft) return 0;
    if (!toStudentHousing) return size;

    const float education = field<float>(person, kEducation);
    return size == 1 && education >= 1.0f && education < 2.0f ? size : 0;
}

struct SourcePlan {
    Object households[kMaxBatchLimit];
    int count = 0;
    int people = 0;
};

void planSource(Object source, Object destination, SourcePlan& plan)
{
    const int flats = freeFlats(destination);
    const bool studentDestination = isStudentResidence(destination);
    const bool graduatesFirst = isStudentResidence(source) && !studentDestination;
    const auto residents = field<ObjectRange>(source, kResidents);
    const int passes = graduatesFirst ? 2 : 1;
    for (int pass = 0; pass < passes && plan.count < flats && plan.people < batchLimit; ++pass) {
        for (auto slot = residents.begin; slot != residents.end && plan.count < flats && plan.people < batchLimit; ++slot) {
            const Object person = *slot;
            if (graduatesFirst && (field<float>(person, kEducation) >= 2.0f) != (pass == 0)) continue;
            const int size = fittingHouseholdSize(person, source, batchLimit - plan.people, studentDestination);
            if (!size) continue;
            plan.households[plan.count++] = person;
            plan.people += size;
        }
    }
}

using TransferHousehold = void(*)(Object, Object, Object);

void transferHousehold(Object game, Object head, Object destination)
{
    // The stock function moves the head and their linked children together.
    native<TransferHousehold>(kTransferResident)(game, head, destination);
}

int moveFittingHousehold(Object game, Object source, Object destination, int peopleLeft)
{
    const auto residents = field<ObjectRange>(source, kResidents);
    const auto count = static_cast<UInt>(residents.size());
    if (!count) return 0;

    const bool toStudentHousing = isStudentResidence(destination);
    const bool preferGraduates = isStudentResidence(source) && !toStudentHousing;
    Object chosen = nullptr;
    int chosenSize = 0;
    UInt index = randomBelow(count);

    for (UInt checked = 0; checked < count; ++checked) {
        const Object person = residents.begin[index];
        if (++index == count) index = 0;
        const int size = fittingHouseholdSize(person, source, peopleLeft, toStudentHousing);
        if (!size) continue;

        const float education = field<float>(person, kEducation);
        if (!chosen || education >= 2.0f) {
            chosen = person;
            chosenSize = size;
        }
        if (!preferGraduates || education >= 2.0f) break;
    }

    if (!chosen) return 0;
    transferHousehold(game, chosen, destination);
    return chosenSize;
}

struct RelocationBatch {
    Object game;
    Object destination;
    int flatsLeft;
    int peopleMoved = 0;

    bool canMoveMore() const { return flatsLeft > 0 && peopleMoved < batchLimit; }

    bool moveFrom(Object source)
    {
        const int moved = moveFittingHousehold(game, source, destination, batchLimit - peopleMoved);
        if (!moved) return false;
        peopleMoved += moved;
        --flatsLeft;
        return true;
    }
};

int moveRandom(Object game, Object destination)
{
    RelocationBatch batch{game, destination, freeFlats(destination)};
    if (!batch.canMoveMore()) return 0;

    const auto buildings = field<ObjectRange>(game, kWorldBuildings);
    if (!buildings.size() || buildings.size() >= (1u << 30)) return 0;
    void* heap = GetProcessHeap();
    auto* sources = static_cast<Object*>(HeapAlloc(heap, 0, buildings.size() * sizeof(Object)));
    if (!sources) return 0;

    // Try each residence once per pass. Keep sources that can supply another household.
    UInt count = 0;
    for (Object* slot = buildings.begin; slot != buildings.end; ++slot) {
        if (canSupply(*slot, destination)) sources[count++] = *slot;
    }

    while (count && batch.canMoveMore()) {
        UInt remaining = count;
        while (remaining && batch.canMoveMore()) {
            const UInt index = randomBelow(remaining);
            const Object source = sources[index];
            sources[index] = sources[--remaining];
            if (batch.moveFrom(source)) {
                sources[remaining] = source;
            } else {
                sources[remaining] = sources[--count];
            }
        }
    }
    HeapFree(heap, 0, sources);
    return batch.peopleMoved;
}

Object buildingAtCursor(Object game)
{
    const Object engine = field<Object>(host->exeBase, profile::world_engine_rva);
    if (!engine) return nullptr;
    const Object geometry = field<Object>(engine, 0x1098);
    if (!geometry) return nullptr;
    const Vec3 start = field<Vec3>(game, 0xf90);
    const Vec3 end = field<Vec3>(game, 0xf9c);
    const Vec3 direction = field<Vec3>(host->exeBase, profile::world_ray_direction_rva);
    int typeId = -1;
    int buildingId = -1;
    Vec3 hit{};
    using RayFn = bool(*)(Object, Vec3, Vec3, int*, int*, Vec3*, Vec3*,
                          bool, bool, bool, bool, bool, bool);
    using BoundsFn = bool(*)(Object, Vec3, int*, int*, int, int, bool, float);
    if (!imported<RayFn>(profile::collision_ray_rva)(geometry, direction, start, &typeId, &buildingId,
                                  &hit, nullptr, false, true, false, false, true, false)) {
        imported<BoundsFn>(profile::collision_bounds_rva)(geometry, end, &typeId, &buildingId, -1, -1, true, 0.0f);
    }
    if (buildingId < 0) {
        using FindFn = Object(*)(Object, const Vec3*);
        return native<FindFn>(profile::building_at_world_point_rva)(game, &end);
    }
    const auto buildings = field<ObjectRange>(game, kWorldBuildings);
    for (auto slot = buildings.end; slot != buildings.begin;) {
        const Object building = *--slot;
        const Object type = field<Object>(building, kBuildingType);
        if (type && field<int>(building, 0x5f4) == buildingId &&
            field<int>(type, 0x418) == typeId && !field<Object>(building, 0x5d0)) {
            return building;
        }
    }
    return nullptr;
}

struct Selection {
    Object game = nullptr;
    Object panel = nullptr;
    Object destination = nullptr;
};
Selection selection;
unsigned long long previewAfter;

// The game reads the tool name and cursor from this record. It compares
// pointers to tell the stock move-out tool from our move-in tool.
alignas(16) Byte inboundMode[profile::tool_record_stride];

bool sameSelection(Object game)
{
    return selection.game == game && field<Object>(game, kMode) == inboundMode &&
        field<Object>(game, kModeBuilding) == selection.destination &&
        field<Object>(game, kModePanel) == selection.panel;
}

void stopSelection(Object game)
{
    if (sameSelection(game)) field<Object>(game, kMode) = nullptr;
    selection = {};
}

bool startSelection(Object game, Object panel, Object destination)
{
    using FindToolFn = Object(*)(Object, const char*);
    const Object stockMode = native<FindToolFn>(profile::find_tool_rva)(game, "worker_relocate");
    if (!stockMode) return false;
    for (size_t index = 0; index < sizeof(inboundMode); ++index) {
        inboundMode[index] = stockMode[index];
    }

    field<Object>(game, kMode) = inboundMode;
    field<Object>(game, kModeBuilding) = destination;
    field<Object>(game, kModePanel) = panel;
    selection = {game, panel, destination};
    previewAfter = 0;
    return true;
}

void setTooltip(Object game, const wchar_t* message)
{
    auto* text = reinterpret_cast<wchar_t*>(game + kTooltipText);
    do { *text++ = *message; } while (*message++);
}

void showMessage(Object game, const wchar_t* message)
{
    setTooltip(game, message);
    field<float>(game, kTooltipDuration) = 3.0f * field<float>(host->exeBase, kGuiScale);
}

void showRelocated(Object game, int moved)
{
    wchar_t message[48];
    using FormatFn = int(*)(wchar_t*, size_t, const wchar_t*, ...);
    native<FormatFn>(profile::format_unicode_rva)(message, sizeof(message) / sizeof(message[0]),
                            moved == 1 ? L"Relocated %d person" : L"Relocated %d people", moved);
    showMessage(game, message);
}

using ClickFn = void(*)(Object);
ClickFn originalClick = nullptr;

void relocateClick(Object game)
{
    if (!sameSelection(game)) {
        selection = {};
        originalClick(game);
        return;
    }

    const auto panels = field<ObjectRange>(game, kOpenPanels);
    if (!panels.size() || *panels.begin != selection.panel ||
        field<Object>(selection.panel, kPanelBuilding) != selection.destination ||
        !canReceive(selection.destination)) {
        stopSelection(game);
        return;
    }
    if (field<Byte>(game, 0xfec) || field<Byte>(game, 0xfee) ||
        field<Byte>(game, 0xff3)) return;

    const Object source = buildingAtCursor(game);
    const bool occupied = canSupply(source, selection.destination);
    SourcePlan plan;
    if (occupied) planSource(source, selection.destination, plan);
    const bool residence = source != selection.destination && canUseResidence(source);
    if (residence) {
        using HighlightFn = void(*)(Object, Object, int, int, bool);
        native<HighlightFn>(profile::relocation_highlight_rva)(game, source, 0, plan.count ? 0 : 1, true);
    }
    const wchar_t* unavailable = occupied ? L"No household fits the destination and batch limit"
        : residence ? L"This residence is empty" : L"Choose an occupied residence or press Esc";

    // Leave the click available to the stock toolbar when the player switches tools.
    if (!imported<bool(*)(Object)>(profile::read_left_press_rva)(addr(kEngineInput))) {
        if (!residence || GetTickCount64() < previewAfter) return;
        if (!plan.count) {
            setTooltip(game, unavailable);
            return;
        }
        wchar_t preview[96];
        using FormatFn = int(*)(wchar_t*, size_t, const wchar_t*, ...);
        native<FormatFn>(profile::format_unicode_rva)(preview, sizeof(preview) / sizeof(preview[0]),
            L"Move %d citizens from %d %ls (%d %ls)", plan.people, plan.count,
            plan.count == 1 ? L"household" : L"households", plan.count, plan.count == 1 ? L"flat" : L"flats");
        setTooltip(game, preview);
        return;
    }
    previewAfter = GetTickCount64() + kPreviewDelayMs;
    if (!plan.count) {
        showMessage(game, unavailable);
        return;
    }

    for (int i = 0; i < plan.count; ++i)
        transferHousehold(game, plan.households[i], selection.destination);
    host->log("relocation  specific: moved %d people in %d households", plan.people, plan.count);
    if (!canReceive(selection.destination)) stopSelection(game);
    showRelocated(game, plan.people);
}

WrsrGuiVisibility buttonState(void*, const WrsrGuiBuildingWindow* window)
{
    const auto building = static_cast<Object>(window->building);
    if (!canUseResidence(building)) return WRSR_GUI_HIDDEN;
    return freeFlats(building) > 0 ? WRSR_GUI_ENABLED : WRSR_GUI_DISABLED;
}

const wchar_t* specificTooltip(void*, const WrsrGuiBuildingWindow* window)
{
    return sameSelection(static_cast<Object>(window->game)) && selection.panel == window->window
        ? L"Cancel source selection" : L"Relocate from specific houses";
}

const wchar_t* randomTooltip(void*, const WrsrGuiBuildingWindow*)
{
    return L"Relocate from random residences";
}

void selectSources(void*, const WrsrGuiBuildingWindow* window)
{
    const auto game = static_cast<Object>(window->game);
    const auto panel = static_cast<Object>(window->window);
    if (sameSelection(game) && selection.panel == panel) {
        stopSelection(game);
    } else if (startSelection(game, panel, static_cast<Object>(window->building))) {
        showMessage(game, L"Click a source residence or press Esc");
    }
}

void selectRandom(void*, const WrsrGuiBuildingWindow* window)
{
    const auto game = static_cast<Object>(window->game);
    if (sameSelection(game)) stopSelection(game);
    const int moved = moveRandom(game, static_cast<Object>(window->building));
    host->log("relocation  random: moved %d people", moved);
    if (moved) {
        showRelocated(game, moved);
    } else {
        showMessage(game, L"No eligible residents found");
    }
}

constexpr char kSpecificIcon[] = "editor/relocation_in_specific.png";
constexpr char kRandomIcon[] = "editor/relocation_in_random.png";
char sourceIcon[1024], randomIcon[1024];

const char* iconPath(const char* relative, char (&full)[1024])
{
    // Native assets bundled next to a Workshop DLL take precedence over a
    // loose install's game media folder.
    void* module = nullptr;
    if (!GetModuleHandleExA(6, reinterpret_cast<const char*>(&iconPath), &module)) return relative;
    unsigned count = GetModuleFileNameA(module, full, sizeof(full));
    if (!count || count >= sizeof(full)) return relative;
    while (count && full[count - 1] != '\\') --count;
    for (unsigned i = 0; ; ++i) {
        if (count + i >= sizeof(full)) return relative;
        const char ch = relative[i];
        full[count + i] = ch == '/' ? '\\' : ch;
        if (!ch) break;
    }
    return GetFileAttributesA(full) == 0xffffffffu ? relative : full;
}

WrsrGuiButton specificButton{
    "resident_relocation.specific", kSpecificIcon, 0,
    nullptr, buttonState, specificTooltip, selectSources,
};
WrsrGuiButton randomButton{
    "resident_relocation.random", kRandomIcon, 1,
    nullptr, buttonState, randomTooltip, selectRandom,
};

bool configPath(char (&file)[1024], const char* relative)
{
    unsigned length = 0;
    while (host->baseDir[length] && length + 1 < sizeof(file)) {
        file[length] = host->baseDir[length];
        ++length;
    }
    if (host->baseDir[length] || length + 1 >= sizeof(file)) return false;
    file[length++] = '\\';
    for (unsigned i = 0; length + i < sizeof(file); ++i) {
        file[length + i] = relative[i];
        if (!relative[i]) return true;
    }
    return false;
}

int loadBatchLimit()
{
    char file[1024];
    int limit = kDefaultBatchLimit;
    if (configPath(file, kConfig))
        limit = static_cast<int>(GetPrivateProfileIntA(kSection, kBatchKey, limit, file));
    if (configPath(file, kPersonalConfig))
        limit = static_cast<int>(GetPrivateProfileIntA(kSection, kBatchKey, limit, file));
    return limit >= kMinBatchLimit && limit <= kMaxBatchLimit ? limit : kDefaultBatchLimit;
}

int setBatchLimit(void*, int value)
{
    if (value < kMinBatchLimit || value > kMaxBatchLimit) return 0;
    char file[1024], personalValue[16];
    if (!configPath(file, kPersonalConfig)) return 0;
    if (!GetPrivateProfileStringA(kSection, kBatchKey, "", personalValue, sizeof(personalValue), file) &&
        !configPath(file, kConfig)) return 0;

    char digits[4];
    unsigned i = sizeof(digits) - 1;
    digits[i] = '\0';
    for (int number = value; number; number /= 10) digits[--i] = static_cast<char>('0' + number % 10);
    if (!WritePrivateProfileStringA(kSection, kBatchKey, digits + i, file)) return 0;
    batchLimit = value;
    return 1;
}

constexpr WrsrModIntegerSetting batchSetting{
    "resident_relocation", "batch_limit", L"Citizens per relocation",
    L"Maximum citizens per action. Households move together.",
    kMinBatchLimit, kMaxBatchLimit, 1, kDefaultBatchLimit, 0,
    [](void*) { return batchLimit; }, setBatchLimit, nullptr,
};
constexpr WrsrModSetting relocationSettings[]{
    {L"Keep households together", [](void*) -> const wchar_t* { return L"Yes"; }, nullptr},
};
constexpr WrsrModMetadata relocationMetadata{
    "resident_relocation", L"Moves citizens into a selected residence from chosen or random homes.",
    nullptr, relocationSettings, sizeof(relocationSettings) / sizeof(relocationSettings[0]),
};

template<size_t Size>
bool matches(UInt rva, const Byte (&expected)[Size])
{
    if (rva + Size > host->exeSize) return false;
    for (size_t index = 0; index < Size; ++index) {
        if (addr(rva)[index] != expected[index]) return false;
    }
    return true;
}

bool supportedBuild()
{
    return wrsr::detail::profileMatches(host) &&
        matches(kRelocationClick, profile::relocation_click_bytes) && matches(kTransferResident, profile::transfer_resident_bytes);
}
} // namespace

extern "C" __declspec(dllexport) const char TsmPluginTargetVersion[] = "0.4.6";

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion()
{
    return TSM_API_VERSION;
}

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* services, TsmPluginInfo* info)
{
    host = services;
    info->name = "Housing Exchange";
    info->version = "0.5.1";
    batchLimit = loadBatchLimit();
    if (!supportedBuild()) {
        host->log("relocation  unsupported game build. Regenerate the executable profile and rebuild.");
        return 1;
    }
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const auto* gui = static_cast<const WrsrGuiApi*>(host->consume(WRSR_GUI_SERVICE, WRSR_GUI_VERSION));
    if (!gui || gui->size < sizeof(WrsrGuiApi)) {
        host->log("relocation  requires Panel Foundry");
        return 0;
    }

    void* click = nullptr;
    if (!host->installInlineHook(addr(kRelocationClick), reinterpret_cast<void*>(&relocateClick), &click,
                                 profile::relocation_click_bytes, sizeof(profile::relocation_click_bytes), "relocation map input")) return 1;
    originalClick = reinterpret_cast<ClickFn>(click);

    specificButton.iconPath = iconPath(kSpecificIcon, sourceIcon);
    randomButton.iconPath = iconPath(kRandomIcon, randomIcon);
    if (!gui->addButton(WRSR_GUI_BEFORE_RESIDENCE_RELOCATE, &specificButton) ||
        !gui->addButton(WRSR_GUI_BEFORE_RESIDENCE_RELOCATE, &randomButton)) {
        host->log("relocation  could not register both incoming toolbar buttons");
        return 0;
    }
    const auto* metadata = static_cast<const WrsrModMetadataApi*>(
        host->consume(WRSR_MOD_METADATA_SERVICE, WRSR_MOD_METADATA_VERSION));
    if (metadata && metadata->size >= offsetof(WrsrModMetadataApi, addInteger)) metadata->describe(&relocationMetadata);
    if (metadata && metadata->size >= sizeof(WrsrModMetadataApi)) metadata->addInteger(&batchSetting);
    host->log("relocation  registered move-in buttons with Panel Foundry");
    return 0;
}
