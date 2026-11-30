#include "../../../gui/menu.h"
#include "../../c/wrsr_gui_client.h"

extern "C" {
__declspec(dllimport) int GetModuleHandleExW(unsigned long, const wchar_t*, void**);
__declspec(dllimport) unsigned long GetModuleFileNameW(void*, wchar_t*, unsigned long);
__declspec(dllimport) void* GetModuleHandleW(const wchar_t*);
__declspec(dllimport) void* LoadLibraryExW(const wchar_t*, void*, unsigned long);
__declspec(dllimport) void* GetProcAddress(void*, const char*);
__declspec(dllimport) unsigned long GetLastError();
}

namespace {
using PyObject = void;
const TsmHost* host = nullptr;

// Build from this DLL's UTF-16 Windows path. The DLL's parent is plugins.
constexpr unsigned long kModuleFromAddress = 0x4;
constexpr unsigned long kKeepReferenceCount = 0x2;
constexpr unsigned long kSearchDllDirectory = 0x100;
constexpr unsigned long kSearchDefaultDirectories = 0x1000;
constexpr unsigned long kMaxPath = 32768;

bool pythonPath(wchar_t* path)
{
    constexpr wchar_t suffix[] = L"\\python\\python313.dll";
    void* module = nullptr;
    if (!GetModuleHandleExW(kModuleFromAddress | kKeepReferenceCount,
                            reinterpret_cast<const wchar_t*>(&pythonPath), &module)) return false;
    unsigned long length = GetModuleFileNameW(module, path, kMaxPath);
    if (!length || length >= kMaxPath) return false;
    while (length && path[length - 1] != L'\\') --length;
    if (!length) return false;
    --length;
    while (length && path[length - 1] != L'\\') --length;
    if (!length) return false;
    --length;
    if (length + sizeof(suffix) / sizeof(wchar_t) > kMaxPath) return false;
    for (unsigned i = 0; i < sizeof(suffix) / sizeof(wchar_t); ++i) path[length + i] = suffix[i];
    return true;
}

struct Python {
    void (*initialize)(int);
    int (*isInitialized)();
    void* (*saveThread)();
    PyObject* (*addModule)(const char*);
    int (*addObject)(PyObject*, const char*, PyObject*);
    PyObject* (*pointerAsLong)(void*);
    PyObject* (*importModule)(const char*);
    PyObject* (*takeException)();
    PyObject* (*toString)(PyObject*);
    const char* (*toUtf8)(PyObject*);
    void (*clearError)();
    void (*decRef)(PyObject*);
};

template<class Fn>
bool symbol(void* module, const char* name, Fn& out)
{
    out = reinterpret_cast<Fn>(GetProcAddress(module, name));
    return out != nullptr;
}

bool importFunctions(void* module, Python& python)
{
    return symbol(module, "Py_InitializeEx", python.initialize) &&
        symbol(module, "Py_IsInitialized", python.isInitialized) &&
        symbol(module, "PyEval_SaveThread", python.saveThread) &&
        symbol(module, "PyImport_AddModule", python.addModule) &&
        symbol(module, "PyModule_AddObject", python.addObject) &&
        symbol(module, "PyLong_FromVoidPtr", python.pointerAsLong) &&
        symbol(module, "PyImport_ImportModule", python.importModule) &&
        symbol(module, "PyErr_GetRaisedException", python.takeException) &&
        symbol(module, "PyObject_Str", python.toString) &&
        symbol(module, "PyUnicode_AsUTF8", python.toUtf8) &&
        symbol(module, "PyErr_Clear", python.clearError) &&
        symbol(module, "Py_DecRef", python.decRef);
}

void pythonLog(const char* message)
{
    host->log("wrsr.gui.py  %s", message);
}

bool addPointer(const Python& python, PyObject* module, const char* name, void* pointer)
{
    PyObject* number = python.pointerAsLong(pointer);
    if (!number) return false;
    if (!python.addObject(module, name, number)) return true;
    python.decRef(number);
    return false;
}

void reportError(const Python& python)
{
    bool reported = false;
    if (PyObject* error = python.takeException()) {
        if (PyObject* description = python.toString(error)) {
            if (const char* message = python.toUtf8(description)) {
                pythonLog(message);
                reported = true;
            }
            python.decRef(description);
        }
        python.decRef(error);
    }
    if (!reported) pythonLog("bootstrap import failed");
    python.clearError();
}

bool boot(const Python& python, const WrsrGuiApi* gui)
{
    PyObject* module = python.addModule("_wrsr_gui_host"); // borrowed
    const auto* menu = host->consume(WRSR_GUI_MENU_SERVICE, WRSR_GUI_MENU_VERSION);
    const auto* style = wrsr_gui_connect_menu_style(host);
    const auto* construction = wrsr_gui_connect_construction(host);
    const auto* locale = wrsr_gui_connect_locale(host);
    if (!module || !addPointer(python, module, "api_address", const_cast<WrsrGuiApi*>(gui)) ||
        (menu && !addPointer(python, module, "menu_api_address", const_cast<void*>(menu))) ||
        (style && !addPointer(python, module, "menu_style_address", const_cast<WrsrGuiMenuStyleApi*>(style))) ||
        (construction && !addPointer(python, module, "construction_api_address", const_cast<WrsrGuiConstructionApi*>(construction))) ||
        (locale && !addPointer(python, module, "locale_api_address", const_cast<WrsrGuiLocaleApi*>(locale))) ||
        !addPointer(python, module, "logger_address", reinterpret_cast<void*>(&pythonLog))) return false;

    PyObject* bootstrap = python.importModule("wrsr_gui_bootstrap"); // owned
    if (!bootstrap) return false;
    python.decRef(bootstrap);
    return true;
}
} // namespace

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* loader, TsmPluginInfo* info)
{
    host = loader;
    info->name = "WRSR GUI Python";
    info->version = "0.1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const auto* gui = wrsr_gui_connect(host);
    if (!gui || gui->size < sizeof(gui->size)) {
        pythonLog("requires the wrsr.gui v1 service");
        return 1;
    }

    // The isolated runtime owns the interpreter and keeps it alive for all
    // registered callbacks. Allow other tooling to keep its own interpreter.
    if (GetModuleHandleW(L"python313.dll")) {
        pythonLog("python313.dll is already loaded in the game");
        return 1;
    }

    static wchar_t path[kMaxPath];
    if (!pythonPath(path)) {
        pythonLog("could not locate the Python directory next to plugins");
        return 1;
    }
    void* module = LoadLibraryExW(path, nullptr, kSearchDllDirectory | kSearchDefaultDirectories);
    if (!module) {
        host->log("wrsr.gui.py  could not load python/python313.dll, Windows error %lu", GetLastError());
        return 1;
    }

    Python python{};
    if (!importFunctions(module, python)) {
        pythonLog("could not resolve the CPython 3.13 embedding API");
        return 1;
    }
    python.initialize(0);
    if (!python.isInitialized()) {
        pythonLog("interpreter failed to initialize");
        return 1;
    }
    const bool initialized = boot(python, gui);
    if (!initialized) reportError(python);

    // ctypes reacquires the GIL whenever the native UI invokes a Python
    // callback. Release the initialization thread's GIL first.
    python.saveThread();
    return initialized ? 0 : 1;
}
