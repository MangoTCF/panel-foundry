#include "../bindings/cpp/wrsr_gui.hpp"

namespace {
const TsmHost* host;
}

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "Panel Foundry construction palette example";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const auto palette = wrsr::Construction::connect(host);
    // Copy the stock dirt road into Pedestrians before the stock dirt footpath.
    return palette.add_stock("pedestrianway", "road_mud", "pedestrianway_mud") ? 0 : 1;
}
