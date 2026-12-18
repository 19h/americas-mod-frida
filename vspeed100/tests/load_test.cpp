// load_test <dll> [export...]
// Loads the DLL into a process that is not the game: it must load, stay loaded, do
// nothing, and forward each named export to a different DLL.
#include <windows.h>

#include <cstdio>

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2) return 2;
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) {
        std::printf("FAIL  LoadLibrary error %lu\n", GetLastError());
        return 1;
    }

    int failures = 0;
    for (int i = 2; i < argc; ++i) {
        char name[64];
        WideCharToMultiByte(CP_ACP, 0, argv[i], -1, name, sizeof name, nullptr, nullptr);
        const auto address = reinterpret_cast<const wchar_t*>(GetProcAddress(dll, name));
        HMODULE owner = nullptr;
        if (address)
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               address, &owner);
        const bool forwarded = owner && owner != dll;
        std::printf("%s  %s\n", forwarded ? "ok  " : "FAIL", name);
        if (!forwarded) ++failures;
    }

    Sleep(500);
    FreeLibrary(dll);
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(dll, path, MAX_PATH)) {
        std::printf("FAIL  the DLL was unloaded\n");
        return 1;
    }
    std::printf("ok    loaded, pinned and inert\n");
    return failures != 0;
}
