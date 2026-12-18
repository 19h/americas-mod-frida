#include "game.hpp"

#include <windows.h>

#include <cmath>
#include <cstring>

namespace game {
namespace {

std::uintptr_t g_base;

struct Unprotect {
    void* at;
    SIZE_T size;
    DWORD old = 0;
    bool ok;
    Unprotect(void* p, SIZE_T n, DWORD mode) : at(p), size(n), ok(VirtualProtect(p, n, mode, &old)) {}
    ~Unprotect()
    {
        DWORD ignored;
        if (ok) VirtualProtect(at, size, old, &ignored);
    }
};

}  // namespace

constinit Patch streamJump{Addr::StreamJump, {0x76, 0x05}, {0xEB, 0x05}};
constinit Patch forceClamp{Addr::ForceClamp, {0x73, 0x3E}, {0x90, 0x90}};
constinit Patch boat500{Addr::Boat500, {0x74, 0x05}, {0xEB, 0x05}};

void bind(void* imageBase) { g_base = reinterpret_cast<std::uintptr_t>(imageBase); }

std::uintptr_t va(Addr a) { return g_base + (static_cast<std::uint64_t>(a) - kIdbBase); }

std::expected<void, const char*> checkImage()
{
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) return std::unexpected("not a PE image");
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return std::unexpected("not a PE image");
    // B-208. Checked first: the addresses below are only mapped in the right build.
    if (nt->FileHeader.TimeDateStamp != 0x6AF783D4 || nt->OptionalHeader.SizeOfImage != 0x0B06D000 ||
        nt->OptionalHeader.CheckSum != 0x072AA97F || nt->OptionalHeader.AddressOfEntryPoint != 0x056A1EC8)
        return std::unexpected("different build of the game");
    if (!streamJump.isOriginal() || !forceClamp.isOriginal() || !boat500.isOriginal())
        return std::unexpected("code at a patch site is not what was expected");
    if (at<std::uintptr_t>(Addr::PlaneFlightSlot) != va(Addr::PlaneFlight))
        return std::unexpected("plane vtable is not what was expected");
    return {};
}

bool Patch::isOriginal() const
{
    return std::memcmp(reinterpret_cast<const void*>(va(where_)), original_.data(), original_.size()) == 0;
}

void Patch::set(bool on)
{
    if (on == active_) return;
    auto* code = reinterpret_cast<void*>(va(where_));
    Unprotect page(code, original_.size(), PAGE_EXECUTE_READWRITE);
    if (!page.ok) return;
    std::memcpy(code, (on ? replacement_ : original_).data(), original_.size());
    FlushInstructionCache(GetCurrentProcess(), code, original_.size());
    active_ = on;
}

void* swapPointer(Addr where, void* value)
{
    auto* slot = reinterpret_cast<void* volatile*>(va(where));
    Unprotect page(const_cast<void**>(slot), sizeof(void*), PAGE_READWRITE);
    return page.ok ? InterlockedExchangePointer(slot, value) : nullptr;
}

bool inGameplay()
{
    constexpr std::int16_t kRunGame = 3;
    auto* app = reinterpret_cast<Byte*>(va(Addr::App));
    return field<std::int16_t>(app, 16) == kRunGame && field<std::int16_t>(app, 18) == kRunGame;
}

Byte* component(Addr getter, Handle h) { return reinterpret_cast<Byte* (*)(Handle)>(va(getter))(h); }

Byte* playerVehicle()
{
    auto* ped = at<Byte*>(Addr::PlayerPed);
    if (!ped) return nullptr;
    auto* user = component(Addr::GetTransportUser, field<Handle>(ped, entity::kHandle));
    constexpr std::uint32_t kInVehicle = 0x20;
    if (!user || !(field<std::uint32_t>(user, 0x10) & kInVehicle)) return nullptr;
    auto* vehicle = field<Byte*>(user, 0x898);
    return vehicle && vehicle[entity::kType] == entity::kTypeVehicle ? vehicle : nullptr;
}

// Handle = index:17 | type:5 | generation:10. A live slot has its low 17 bits all set.
bool isAlive(Handle h)
{
    auto* pool = at<Byte*>(Addr::VehiclePool);
    const std::uint32_t index = h & 0x1FFFF;
    if (!pool || index >= field<std::uint32_t>(pool, 0x0C)) return false;
    const std::uint32_t slot = field<std::uint32_t*>(pool, 0x28)[index];
    return (field<std::uint32_t>(pool, 0x30) & ~slot) == 0 && ((slot >> 17) & 0x3FF) == h >> 22;
}

Byte* findHandling(Handle vehicle, std::uint32_t typeHash)
{
    struct Entry { std::uint32_t hash, index; };
    struct Group { std::int8_t control[16]; Entry entries[16]; };
    static_assert(sizeof(Group) == 144);

    auto* handling = component(Addr::GetHandling, vehicle);
    if (!handling) return nullptr;
    auto** objects = field<Byte**>(handling, 0x28);
    const auto count = field<std::uint32_t>(handling, 0x30);
    const auto* groups = field<const Group*>(handling, 0x38);
    for (std::uint32_t g = 0; g < count; ++g)
        for (int i = 0; i < 16; ++i)
            if (groups[g].control[i] >= 0 && groups[g].entries[i].hash == typeHash)
                return objects[groups[g].entries[i].index];
    return nullptr;
}

Byte* archetypeOf(Byte* vehicle)
{
    auto* inst = field<Byte*>(vehicle, entity::kPhysInst);
    return inst ? field<Byte*>(inst, physinst::kArchetype) : nullptr;
}

Byte* colliderOf(Byte* vehicle)
{
    auto* inst = field<Byte*>(vehicle, entity::kPhysInst);
    if (!inst || field<void*>(inst, physinst::kKinematic)) return nullptr;
    return field<Byte*>(inst, physinst::kCollider);
}

float speedOf(Byte* col)
{
    const auto* v = &field<float>(col, collider::kVelocity);
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

void scaleVelocity(Byte* col, float k)
{
    using SetVelocity = void (*)(Byte*, const float*);
    const auto* v = &field<float>(col, collider::kVelocity);
    alignas(16) const float scaled[4] = {v[0] * k, v[1] * k, v[2] * k, 0.0f};
    field<SetVelocity>(field<Byte*>(col, 0), collider::kVtSetVelocity)(col, scaled);
}

}  // namespace game
