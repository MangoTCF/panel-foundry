#include "native_calls.h"

extern "C" {
__declspec(dllimport) void* GetCurrentProcess();
__declspec(dllimport) int FlushInstructionCache(void*, const void*, size_t);
__declspec(dllimport) int VirtualProtect(void*, size_t, unsigned long, unsigned long*);
void guiCallBridge();
}

namespace {
using Byte = unsigned char;
static_assert(offsetof(WrsrGuiCall, stackArguments) == 0x60);
static_assert(offsetof(WrsrGuiCall, result) == 0x68);
static_assert(offsetof(WrsrGuiCall, vectorResult) == 0x70);
static_assert(offsetof(WrsrGuiCall, target) == 0x80);
static_assert(sizeof(WrsrGuiCall) == 0x88);

constexpr size_t kMaxSites = 128;
constexpr unsigned long kReadWriteExecute = 0x40;
constexpr unsigned long kReadExecute = 0x20;
const TsmHost* host = nullptr;
unsigned firstCode = 0;
unsigned lastCode = 0;

struct NativeCall {
    unsigned rva;
    bool indirect;
    Byte* target;
    WrsrGuiCallHook callback;
    void* user;
};

NativeCall sites[kMaxSites];
unsigned siteCount = 0;

struct ReservedSpan {
    unsigned first;
    unsigned end;
};
ReservedSpan reserved[32];
size_t reservedCount = 0;

template<class T>
T read(const Byte* bytes)
{
    T value{};
    auto* destination = reinterpret_cast<Byte*>(&value);
    for (size_t i = 0; i < sizeof(T); ++i) destination[i] = bytes[i];
    return value;
}

template<class T>
void write(Byte* bytes, const T& value)
{
    const auto* source = reinterpret_cast<const Byte*>(&value);
    for (size_t i = 0; i < sizeof(T); ++i) bytes[i] = source[i];
}
} // namespace

void setNativeCallHost(const TsmHost* loader)
{
    host = loader;
    const Byte* image = host->exeBase;
    const Byte* pe = image + read<unsigned>(image + 0x3c);
    const unsigned count = read<unsigned short>(pe + 6);
    const Byte* sections = pe + 24 + read<unsigned short>(pe + 20);
    for (unsigned i = 0; i < count; ++i) {
        const Byte* section = sections + i * 40;
        if (read<unsigned>(section) != 0x7865742e || section[4] != 't') continue;
        firstCode = read<unsigned>(section + 12);
        lastCode = firstCode + read<unsigned>(section + 8);
        break;
    }
}

void reserveNativeCallSpan(unsigned rva, size_t length)
{
    if (reservedCount < sizeof(reserved) / sizeof(reserved[0]))
        reserved[reservedCount++] = {rva, rva + static_cast<unsigned>(length)};
}

int hookNativeCall(unsigned rva, const Byte* bytes, size_t length, WrsrGuiCallHook callback, void* user)
{
    if (!host || !callback || !bytes || siteCount == kMaxSites || rva < firstCode || rva >= lastCode) return 0;
    const bool indirect = length == 6 && bytes[0] == 0xff && bytes[1] == 0x15;
    if (!indirect && !(length == 5 && bytes[0] == 0xe8)) return 0;
    if (length > lastCode - rva) return 0;
    for (size_t i = 0; i < reservedCount; ++i) {
        const auto& span = reserved[i];
        if (rva < span.end && span.first < rva + length) {
            host->log("wrsr.gui  native call at %08x overlaps a GUI adapter", rva);
            return 0;
        }
    }
    for (unsigned i = 0; i < siteCount; ++i) {
        if (sites[i].rva == rva) return 0;
    }
    Byte* const site = host->exeBase + rva;
    for (size_t i = 0; i < length; ++i) {
        if (site[i] != bytes[i]) return 0;
    }
    const auto targetRva = static_cast<long long>(rva + length) + read<int>(bytes + length - 4);
    if (targetRva < 0 || static_cast<size_t>(targetRva) > host->exeSize - sizeof(void*)) return 0;
    Byte* const target = host->exeBase + targetRva;
    if (indirect && !read<void*>(target)) return 0;

    Byte* const stub = host->allocNear(site, 20);
    if (!stub) return 0;
    const auto delta = reinterpret_cast<long long>(stub) - reinterpret_cast<long long>(site + length);
    if (delta < -0x80000000ll || delta > 0x7fffffffll) return 0;
    stub[0] = 0x41;  // mov r10d, registration index
    stub[1] = 0xba;
    write(stub + 2, siteCount);
    stub[6] = 0xff;  // jmp qword ptr [rip]
    stub[7] = 0x25;
    write(stub + 8, 0u);
    write(stub + 12, &guiCallBridge);

    unsigned long stubProtection = 0;
    if (!VirtualProtect(stub, 20, kReadExecute, &stubProtection)) return 0;
    FlushInstructionCache(GetCurrentProcess(), stub, 20);

    unsigned long oldProtection = 0;
    if (!VirtualProtect(site, length, kReadWriteExecute, &oldProtection)) return 0;
    sites[siteCount++] = {rva, indirect, target, callback, user};
    // Keep the original return address, including for six-byte import calls.
    if (indirect) site[0] = 0x90;
    Byte* const call = site + (indirect ? 1 : 0);
    call[0] = 0xe8;
    write(call + 1, static_cast<int>(delta));
    unsigned long scratch = 0;
    VirtualProtect(site, length, oldProtection, &scratch);
    FlushInstructionCache(GetCurrentProcess(), site, length);
    host->log("wrsr.gui  native call at %08x", rva);
    return 1;
}

extern "C" void* guiDispatchCall(unsigned index, WrsrGuiCall* call)
{
    const auto& site = sites[index];
    call->target = site.indirect ? read<void*>(site.target) : site.target;
    if (!site.callback(site.user, site.rva, call)) return nullptr;
    return call->target;
}
