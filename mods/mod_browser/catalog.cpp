#include "catalog.h"

namespace mod_browser {
namespace {

bool starts(Narrow input, const char* literal)
{
    const auto head = view(literal);
    return input.size >= head.size && equalsFolded(prefix(input, head.size), head);
}

bool ends(Narrow input, const char* literal)
{
    const auto tail = view(literal);
    return input.size >= tail.size && equalsFolded(suffix(input, input.size - tail.size), tail);
}

Narrow logMessage(Narrow line)
{
    if (line.size >= 15 && line.data[0] == '[' && line.data[3] == ':' && line.data[6] == ':' &&
        line.data[9] == '.' && line.data[13] == ']' && line.data[14] == ' ') return suffix(line, 15);
    return {};
}

Narrow pluginPath(Narrow message, size_t& from)
{
    for (size_t index = 0; index < message.size; ++index) {
        if (!starts(suffix(message, index), " from ")) continue;
        const auto path = suffix(message, index + 6);
        const bool drive = path.size >= 3 && path.data[1] == ':' &&
            (path.data[2] == '\\' || path.data[2] == '/');
        const bool unc = starts(path, "\\\\");
        if ((drive || unc) && ends(path, ".dll")) {
            from = index;
            return path;
        }
    }
    return {};
}

bool readPlugin(Narrow message, PluginRecord& record)
{
    size_t from = 0;
    const Narrow path = pluginPath(message, from);
    if (!path) return false;
    const Narrow fields = prefix(message, from);
    Narrow name = trim(fields);
    Narrow version;
    // TesmioLoader uses "%-16s %-8s from %ls". A missing version leaves at least
    // eight spaces. Long names use the trailing version token as a fallback.
    if (fields.size - name.size < 8) {
        if (fields.size > 17 && fields.data[16] == ' ' && fields.data[17] != ' ') {
            name = trim(prefix(fields, 16));
            version = trim(suffix(fields, 17));
        } else {
            size_t split = name.size;
            while (split && !space(name.data[split - 1])) --split;
            if (split) {
                version = suffix(name, split);
                name = trim(prefix(name, split));
            }
        }
    }
    if (!name) return false;
    record = {name, version, path, Activation::Active};
    return true;
}

bool failureName(Narrow message, Narrow& name)
{
    if (!ends(message, " - inactive")) return false;
    for (size_t index = message.size; index > 0; --index) {
        if (starts(suffix(message, index - 1), " started with ")) {
            name = trim(prefix(message, index - 1));
            return static_cast<bool>(name);
        }
    }
    return false;
}

void markFailure(Narrow name, StartupCatalog& catalog)
{
    size_t matches = 0;
    for (size_t index = 0; index < catalog.count; ++index) {
        if (equalsFolded(catalog.records[index].name, name)) ++matches;
    }
    for (size_t index = 0; index < catalog.count; ++index) {
        PluginRecord& record = catalog.records[index];
        if (equalsFolded(record.name, name)) {
            record.activation = matches == 1 ? Activation::Inactive : Activation::Uncertain;
        }
    }
}

bool readCount(Narrow message, size_t& count)
{
    size_t length = 0;
    unsigned result = 0;
    while (length < message.size && message.data[length] >= '0' && message.data[length] <= '9') {
        if (result > 100000) return false;
        result = result * 10 + static_cast<unsigned>(message.data[length++] - '0');
    }
    if (!length || !equalsFolded(suffix(message, length), view(" loaded"))) return false;
    count = result;
    return true;
}

} // namespace

void readStartupCatalog(Narrow log, StartupCatalog& catalog)
{
    catalog.count = 0;
    catalog.expectedCount = 0;
    catalog.complete = false;
    bool inStartup = false;
    while (log) {
        const Narrow message = logMessage(takeLine(log));
        if (equalsFolded(message, view("tesmioloader phase B"))) {
            inStartup = true;
            catalog.count = 0;
        }
        if (!inStartup || !starts(message, "plugin   ")) continue;
        const Narrow body = suffix(message, 9);
        if (readCount(body, catalog.expectedCount)) {
            catalog.complete = catalog.count == catalog.expectedCount;
            return;
        }
        if (catalog.count < kMaxPlugins && readPlugin(body, catalog.records[catalog.count])) {
            ++catalog.count;
            continue;
        }
        Narrow name;
        if (failureName(body, name)) markFailure(name, catalog);
    }
}

void visitIni(Wide content, KeyVisitor visitor, void* user)
{
    Wide section;
    if (content && *content.data == 0xfeff) content = suffix(content, 1);
    while (content) {
        Wide line = takeLine(content);
        if (!line || *line.data == ';' || *line.data == '#') continue;
        if (*line.data == '[') {
            const size_t end = find(line, L']', 1);
            section = end < line.size ? trim(prefix(suffix(line, 1), end - 1)) : Wide{};
            continue;
        }
        const size_t equals = find(line, L'=');
        if (equals == line.size) continue;
        const Wide key = trim(prefix(line, equals));
        const Wide value = trim(suffix(line, equals + 1));
        if (key) visitor(user, section, key, value);
    }
}

} // namespace mod_browser
