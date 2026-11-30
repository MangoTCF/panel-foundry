#include "catalog.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace mod_browser;

void startup()
{
    constexpr char log[] =
        "[01:00:00.000] plugin   0 loaded\r\n"
        "[01:00:01.000] tesmioloader phase B\r\n"
        "[01:00:01.000] plugin   Browser          0.1.0    from Z:\\Game\\tesmioloader\\plugins\\browser.dll\r\n"
        "[01:00:01.000] plugin   Active plugin with a long name 1.12.3-beta from C:\\Package from test\\active.dll\r\n"
        "[01:00:01.000] plugin   Waiting                   from D:\\Mods\\waiting.dll\r\n"
        "[01:00:01.000] plugin   service \"wrsr.gui\" v1 from wrsr_gui.dll\r\n"
        "[01:00:01.000] plugin   off.dll off in tesmioloader.ini [plugins]\r\n"
        "[01:00:01.000] plugin   Waiting started with 1 - inactive\r\n"
        "[01:00:01.000] plugin   3 loaded\r\n"
        "[01:00:03.000] plugin   Browser started with 1 - inactive\r\n";
    StartupCatalog catalog{};
    readStartupCatalog(view(log), catalog);
    assert(catalog.complete && catalog.count == 3 && catalog.expectedCount == 3);
    assert(equalsFolded(catalog.records[0].name, view("Browser")));
    assert(equalsFolded(catalog.records[0].version, view("0.1.0")));
    assert(catalog.records[0].activation == Activation::Active);
    assert(equalsFolded(catalog.records[1].name, view("Active plugin with a long name")));
    assert(equalsFolded(catalog.records[1].version, view("1.12.3-beta")));
    assert(equalsFolded(catalog.records[1].path, view("C:\\Package from test\\active.dll")));
    assert(equalsFolded(catalog.records[2].name, view("Waiting")));
    assert(!catalog.records[2].version);
    assert(catalog.records[2].activation == Activation::Inactive);
    const char* summary = strstr(log, "3 loaded");
    assert(summary != nullptr);
    readStartupCatalog({log, static_cast<size_t>(summary - log)}, catalog);
    assert(!catalog.complete);
}

void duplicate()
{
    constexpr char log[] =
        "[01:00:01.000] tesmioloader phase B\r\n"
        "[01:00:01.000] plugin   Same name        1.2      from Z:\\Game\\t.dll\r\n"
        "[01:00:01.000] plugin   Same name        2.0      from \\\\Server\\Mods\\u.dll\r\n"
        "[01:00:01.000] plugin   Same name started with 1 - inactive\r\n"
        "[01:00:01.000] plugin   2 loaded\r\n";
    StartupCatalog catalog{};
    readStartupCatalog(view(log), catalog);
    assert(catalog.complete && catalog.count == 2);
    assert(catalog.records[0].activation == Activation::Uncertain);
    assert(catalog.records[1].activation == Activation::Uncertain);
}

struct IniFixture {
    unsigned seen;
};

void visitKey(void* state, Wide section, Wide key, Wide value)
{
    auto& fixture = *static_cast<IniFixture*>(state);
    if (fixture.seen == 0) {
        assert(!section);
        assert(equalsFolded(key, view(L"standalone")));
        assert(equalsFolded(value, view(L"yes")));
    } else {
        assert(equalsFolded(section, view(L"preferences")));
        const bool first = fixture.seen == 1;
        assert(equalsFolded(key, view(first ? L"RATE" : L"message")));
        assert(equalsFolded(value, view(first ? L"1.5" : L"some = value ; kept")));
    }
    ++fixture.seen;
}

void config()
{
    constexpr wchar_t ini[] = L"\ufeff standalone = yes\r\n; ignore\r\n[Preferences]\r\n"
                              L" rate= 1.5\n# ignore\n bad line\nMessage = some = value ; kept";
    IniFixture fixture{};
    visitIni(view(ini), visitKey, &fixture);
    assert(fixture.seen == 3);
}

int main()
{
    startup();
    duplicate();
    config();
    puts("Startup catalog and INI parser tests passed.");
}
