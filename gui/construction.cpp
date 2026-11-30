#include "construction.h"
#include "gui_profile.h"
#include "native_calls.h"

namespace {
namespace profile = wrsr_profile;
const TsmHost* host;

struct Entry {
    char* descriptor;
    void** variantsBegin;
    void** variantsEnd;
    void** variantsCapacity;
    int label;
    int presentation;
    int selection;
    int padding;
};
struct Entries {
    Entry* begin;
    Entry* end;
    Entry* capacity;
};
struct Category {
    char key[0x50];
    Entries entries;
    unsigned char rest[0x48];
};
struct Categories {
    Category* begin;
    Category* end;
    Category* capacity;
};
static_assert(sizeof(Entry) == 0x30 && sizeof(Category) == 0xb0);

struct Edit {
    char category[73];
    char tool[129];
    char before[129];
    bool add;
};
Edit edits[64];
size_t editCount;

template<size_t Capacity>
bool copyKey(char (&out)[Capacity], const char* key)
{
    if (!key || !*key) return false;
    for (size_t i = 0; i < Capacity; ++i) {
        out[i] = key[i];
        if (!key[i]) return true;
    }
    return false;
}

bool keyMatches(const char* native, const char* key, size_t capacity)
{
    if (!native) return false;
    for (size_t i = 0; i < capacity; ++i) {
        if (native[i] != key[i]) return false;
        if (!key[i]) return true;
    }
    return false;
}

char* findDescriptor(const Entry& entry, const char* key)
{
    if (keyMatches(entry.descriptor, key, sizeof(Edit::tool))) return entry.descriptor;
    for (auto variant = entry.variantsBegin; variant != entry.variantsEnd; ++variant) {
        auto* descriptor = static_cast<char*>(*variant);
        if (keyMatches(descriptor, key, sizeof(Edit::tool))) return descriptor;
    }
    return nullptr;
}

Entry* findEntry(const Entries& entries, const char* key)
{
    for (Entry* entry = entries.begin; entry != entries.end; ++entry)
        if (findDescriptor(*entry, key)) return entry;
    return nullptr;
}

void place(Entry* entry, Entry* before)
{
    if (entry == before || entry + 1 == before) return;
    if (entry < before) --before;
    while (entry != before) {
        Entry* neighbor = entry < before ? entry + 1 : entry - 1;
        const Entry saved = *entry;
        *entry = *neighbor;
        *neighbor = saved;
        entry = neighbor;
    }
}

bool addTool(const Categories& categories, Entries& entries, const char* key)
{
    for (auto* category = categories.begin; category != categories.end; ++category) {
        const Entry* stock = findEntry(category->entries, key);
        if (!stock) continue;
        const auto descriptor = findDescriptor(*stock, key);
        const int label = stock->label;
        const int presentation = stock->presentation;
        using Append = void(*)(Entries*, Entry*);
        using Bind = void(*)(Entry*, char*, int, int);
        Entry empty{};
        reinterpret_cast<Append>(host->exeBase + profile::construction_append_rva)(&entries, &empty);
        reinterpret_cast<Bind>(host->exeBase + profile::construction_bind_rva)(
            entries.end - 1, descriptor, label, presentation);
        return true;
    }
    return false;
}

bool apply(const Categories& categories, const Edit& edit)
{
    for (auto* category = categories.begin; category != categories.end; ++category) {
        if (!keyMatches(category->key, edit.category, sizeof(edit.category))) continue;
        auto& entries = category->entries;
        if (edit.before[0] && !findEntry(entries, edit.before)) return false;
        auto* entry = findEntry(entries, edit.tool);
        if (!entry && edit.add && addTool(categories, entries, edit.tool)) entry = entries.end - 1;
        if (!entry) return false;
        auto* before = edit.before[0] ? findEntry(entries, edit.before) : entries.end;
        if (!before) return false;
        place(entry, before);
        return true;
    }
    return false;
}

int factory(void*, unsigned, WrsrGuiCall* call)
{
    void* const game = reinterpret_cast<void*>(call->integer[0]);
    reinterpret_cast<void(*)(void*)>(call->target)(game);
    const auto& categories = *reinterpret_cast<const Categories*>(
        static_cast<unsigned char*>(game) + profile::construction_categories_rva);
    for (size_t i = 0; i < editCount; ++i) {
        const auto& edit = edits[i];
        if (apply(categories, edit))
            host->log("wrsr.gui  placed construction tool %s in %s", edit.tool, edit.category);
        else
            host->log("wrsr.gui  could not place construction tool %s in %s", edit.tool, edit.category);
    }
    return 0;
}

int queue(const char* category, const char* tool, const char* before, bool add)
{
    if (editCount == sizeof(edits) / sizeof(*edits)) return 0;
    auto& edit = edits[editCount];
    if (!copyKey(edit.category, category) || !copyKey(edit.tool, tool)) return 0;
    edit.before[0] = '\0';
    if (before && !copyKey(edit.before, before)) return 0;
    if (!editCount && !hookNativeCall(profile::construction_factory_call_rva,
            profile::construction_factory_call_bytes, sizeof(profile::construction_factory_call_bytes),
            factory, nullptr)) return 0;
    edit.add = add;
    ++editCount;
    return 1;
}

const WrsrGuiConstructionApi api{
    sizeof(WrsrGuiConstructionApi),
    [](const char* category, const char* tool, const char* before) { return queue(category, tool, before, false); },
    [](const char* category, const char* tool, const char* before) { return queue(category, tool, before, true); }
};
}

bool provideConstruction(const TsmHost* loader)
{
    host = loader;
    return host->provide(WRSR_GUI_CONSTRUCTION_SERVICE, WRSR_GUI_CONSTRUCTION_VERSION, &api);
}
