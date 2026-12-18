// Maps the real game executable as data (relocated, imports unresolved, nothing executed)
// and checks every address the DLL depends on against it.
#include "game.hpp"
#include "speed.hpp"

#include <windows.h>

#include <cstdio>

namespace {

int g_failures;

void check(bool ok, const char* what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

void checkPatch(game::Patch& p, const char* what)
{
    p.set(true);
    const bool applied = p.active() && !p.isOriginal();
    p.set(false);
    check(applied && !p.active() && p.isOriginal(), what);
}

}  // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2) return 2;

    game::bind(GetModuleHandleW(nullptr));
    check(!game::checkImage().has_value(), "a different executable is rejected");

    HMODULE image = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!image) {
        std::printf("FAIL  cannot map the game executable (error %lu)\n", GetLastError());
        return 1;
    }
    std::printf("      mapped at %p\n", static_cast<void*>(image));
    game::bind(image);
    const auto result = game::checkImage();
    check(result.has_value(), result ? "the game executable is accepted" : result.error());
    if (!result) return 1;

    checkPatch(game::streamJump, "streaming patch applies and reverts");
    checkPatch(game::forceClamp, "force patch applies and reverts");
    checkPatch(game::boat500, "boat patch applies and reverts");

    int dummy;
    void* old = game::swapPointer(game::Addr::PlaneFlightSlot, &dummy);
    check(old == reinterpret_cast<void*>(game::va(game::Addr::PlaneFlight)), "plane hook replaces the right function");
    check(!game::checkImage().has_value(), "an already hooked image is rejected");
    game::swapPointer(game::Addr::PlaneFlightSlot, old);

    float v[3] = {8.0f, 4.0f, 0.0f};
    speed::FreshScaler scaler;
    scaler.apply(v, 0.5f);
    check(v[0] == 4.0f && v[1] == 2.0f && v[2] == 0.0f, "drag is scaled");
    scaler.apply(v, 0.5f);
    check(v[0] == 4.0f && v[1] == 2.0f, "drag the game did not rewrite is not scaled twice");
    v[0] = 8.0f;
    scaler.apply(v, 0.5f);
    check(v[0] == 4.0f && v[1] == 2.0f, "drag the game rewrote is scaled again");

    return g_failures != 0;
}
