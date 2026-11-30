#include "../wrsr_gui.hpp"

namespace {
const TsmHost* host = nullptr;
const wchar_t* label(void*, void*) { return L"C++ binding test"; }
void activate(void*, void*) { host->log("gui C++ example  native menu entry activated"); }
} // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "WRSR GUI C++ example";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const WrsrGuiMenuEntry entry{"example.cpp.menu", 101, nullptr, label, activate};
    return wrsr::Gui::connect(host).add(entry) ? 0 : 1;
}
