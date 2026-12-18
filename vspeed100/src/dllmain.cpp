#include "game.hpp"
#include "speed.hpp"

#include <windows.h>

#include <cstdio>
#include <cwchar>

namespace {

using AppFrameFn = bool (*)();
AppFrameFn g_originalFrame;
wchar_t g_logPath[MAX_PATH];

// Writes to the debugger and to vspeed100.log next to this DLL.
void log(const char* message)
{
    char line[256];
    const int n = std::snprintf(line, sizeof line, "vspeed100: %s\r\n", message);
    if (n <= 0) return;
    OutputDebugStringA(line);
    HANDLE file = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, line, static_cast<DWORD>(n < static_cast<int>(sizeof line) ? n : sizeof line - 1), &written, nullptr);
    CloseHandle(file);
}

bool isGameProcess()
{
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n == MAX_PATH) return false;
    const wchar_t* slash = std::wcsrchr(path, L'\\');
    return lstrcmpiW(slash ? slash + 1 : path, L"game_scarlett_master.exe") == 0;
}

bool hookedFrame()
{
    const bool keepRunning = g_originalFrame();
    speed::tick();
    return keepRunning;
}

void install()
{
    using game::Addr;
    if (!isGameProcess()) return log("not game_scarlett_master.exe, doing nothing");
    game::bind(GetModuleHandleW(nullptr));
    if (const auto ok = game::checkImage(); !ok) return log(ok.error());

    // The game fills this pointer in during start-up, which may not have happened yet.
    auto* frame = reinterpret_cast<void* volatile*>(game::va(Addr::AppFrameFn));
    auto* expected = reinterpret_cast<void*>(game::va(Addr::AppFrameTarget));
    for (int i = 0; i < 1200 && *frame != expected; ++i) Sleep(100);
    if (*frame != expected) return log("the game never set up its frame function, doing nothing");

    speed::setLog(log);
    speed::setOriginalFlight(reinterpret_cast<speed::FlightFn>(game::va(Addr::PlaneFlight)));
    if (!game::swapPointer(Addr::PlaneFlightSlot, reinterpret_cast<void*>(speed::planeFlight)))
        log("could not hook planes; other vehicles still work");

    g_originalFrame = reinterpret_cast<AppFrameFn>(expected);
    if (InterlockedCompareExchangePointer(frame, reinterpret_cast<void*>(hookedFrame), expected) != expected)
        return log("something else hooked the frame function first, doing nothing");
    log("installed");
}

DWORD WINAPI worker(void*)
{
    install();
    return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, void*)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);

    GetModuleFileNameW(self, g_logPath, MAX_PATH);
    wchar_t* slash = std::wcsrchr(g_logPath, L'\\');
    lstrcpynW(slash ? slash + 1 : g_logPath, L"vspeed100.log",
              MAX_PATH - static_cast<int>(slash ? slash + 1 - g_logPath : 0));

    // The game will call into this DLL from now on, so it must never be unloaded.
    HMODULE pinned;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<const wchar_t*>(&hookedFrame), &pinned);

    // Real work has to wait until the loader lock is released.
    if (HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(thread);
    return TRUE;
}
