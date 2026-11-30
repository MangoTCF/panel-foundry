#pragma once

#include <stddef.h>

namespace mod_browser {

template<class Char>
struct Text {
    const Char* data = nullptr;
    size_t size = 0;

    const Char* begin() const { return data; }
    const Char* end() const { return size ? data + size : data; }
    explicit operator bool() const { return size != 0; }
};

using Narrow = Text<char>;
using Wide = Text<wchar_t>;

template<class Char>
Text<Char> view(const Char* text)
{
    if (!text) return {};
    size_t length = 0;
    while (text[length]) ++length;
    return {text, length};
}

template<class Char>
bool space(Char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r';
}

template<class Char>
Text<Char> trim(Text<Char> text)
{
    while (text.size && space(*text.data)) {
        ++text.data;
        --text.size;
    }
    while (text.size && space(text.data[text.size - 1])) --text.size;
    return text;
}

template<class Char>
Text<Char> takeLine(Text<Char>& content)
{
    size_t length = 0;
    while (length < content.size && content.data[length] != '\n') ++length;
    const Text<Char> line{content.data, length};
    const size_t skip = length + (length < content.size);
    content.data += skip;
    content.size -= skip;
    return trim(line);
}

template<class Char>
Char fold(Char ch)
{
    return ch >= 'A' && ch <= 'Z' ? static_cast<Char>(ch + ('a' - 'A')) : ch;
}

template<class Char>
bool equalsFolded(Text<Char> a, Text<Char> b)
{
    if (a.size != b.size) return false;
    for (size_t index = 0; index < a.size; ++index) {
        if (fold(a.data[index]) != fold(b.data[index])) return false;
    }
    return true;
}

template<class Char>
size_t find(Text<Char> text, Char ch, size_t start = 0)
{
    for (size_t index = start; index < text.size; ++index) {
        if (text.data[index] == ch) return index;
    }
    return text.size;
}

template<class Char>
Text<Char> prefix(Text<Char> text, size_t length)
{
    return {text.data, length < text.size ? length : text.size};
}

template<class Char>
Text<Char> suffix(Text<Char> text, size_t offset)
{
    if (offset >= text.size) return {};
    return {text.data + offset, text.size - offset};
}

enum class Activation { Active, Inactive, Uncertain };

struct PluginRecord {
    Narrow name;
    Narrow version;
    Narrow path;
    Activation activation;
};

constexpr size_t kMaxPlugins = 128;

struct StartupCatalog {
    PluginRecord records[kMaxPlugins];
    size_t count;
    size_t expectedCount;
    bool complete;
};

void readStartupCatalog(Narrow log, StartupCatalog& catalog);

using KeyVisitor = void(*)(void*, Wide section, Wide key, Wide value);
void visitIni(Wide content, KeyVisitor visitor, void* user);

} // namespace mod_browser
