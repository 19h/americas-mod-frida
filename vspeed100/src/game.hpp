// Addresses, layouts and accessors for the analysed build of game_scarlett_master.exe.
// Evidence for each value is in ../../findings.md under the tag in the comment.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>

namespace game {

using Byte = std::uint8_t;
using Handle = std::uint32_t;

// ---- Addresses, as they appear in IDA. va() converts them to the running image.

inline constexpr std::uint64_t kIdbBase = 0x140000000;

enum class Addr : std::uint64_t {
    AppFrameFn     = 0x146845E20,  // bool (*)(), called once per frame on the main thread (B-202)
    AppFrameTarget = 0x1400661E0,  // what AppFrameFn holds once the game has initialised
    App            = 0x1471273A0,  // i16 state at +16, next state at +18 (B-202)
    GameDt         = 0x14ABBEF4C,  // float seconds (L-011)
    VehiclePool    = 0x14ABBE8C8,  // Pool* (E-009)
    PlayerPed      = 0x14AB56E38,  // Byte* (D-007)

    // Component getters: Byte* (Handle)
    GetTransportUser = 0x144DD7540,  // D-010
    GetHandling      = 0x144FE37F0,  // C-003
    GetFlightModel   = 0x145057780,  // B-101
    GetVehPhys       = 0x144DB7A10,  // B-016
    GetPhysHolder    = 0x144E25990,  // B-113

    PlaneFlightSlot = 0x1465125C0,  // plane vtable entry 126 (B-111)
    PlaneFlight     = 0x1456AE7C0,  // its value: void (Byte* vehicle, float dt)

    StreamJump = 0x140CA3473,  // B-207
    ForceClamp = 0x1402C92C4,  // F-055
    Boat500    = 0x1402D023F,  // B-117
};

void bind(void* imageBase);  // must be called before anything else
[[nodiscard]] std::uintptr_t va(Addr a);

template <class T>
[[nodiscard]] T& at(Addr a) { return *reinterpret_cast<T*>(va(a)); }

template <class T>
[[nodiscard]] T& field(Byte* base, std::ptrdiff_t offset) { return *reinterpret_cast<T*>(base + offset); }

// Empty on success, otherwise why this image is not the analysed build.
[[nodiscard]] std::expected<void, const char*> checkImage();

// ---- Two-byte code patches.

class Patch {
public:
    using Code = std::array<Byte, 2>;
    constexpr Patch(Addr where, Code original, Code replacement)
        : where_(where), original_(original), replacement_(replacement) {}

    [[nodiscard]] bool isOriginal() const;
    [[nodiscard]] bool active() const { return active_; }
    void set(bool on);

private:
    Addr where_;
    Code original_, replacement_;
    bool active_ = false;
};

extern Patch streamJump;  // keep map streaming on above 300 m per frame
extern Patch forceClamp;  // lift the 150 m/s^2 limit on applied forces
extern Patch boat500;     // stop boats being zeroed at 500 m/s

// Overwrites a pointer in read-only data. Returns the old value, or null on failure.
void* swapPointer(Addr where, void* value);

// ---- Layouts.

namespace entity {
inline constexpr auto kType = 0x30, kPhysInst = 0x38, kHandle = 0x9C, kVehicleType = 0xFA;
inline constexpr Byte kTypeVehicle = 2;
}
namespace physinst { inline constexpr auto kArchetype = 0x08, kCollider = 0x20, kKinematic = 0x28; }
namespace archetype { inline constexpr auto kType = 0x10, kMaxSpeed = 0x64, kDragLinear = 0x80, kDragSquared = 0x90; }
namespace collider { inline constexpr auto kVelocity = 0xD0, kVtSetVelocity = 0x38; }
namespace vehphys { inline constexpr auto kTopSpeedPercent = 0x460; }
namespace flight { inline constexpr auto kSideSlip = 80, kLift = 112, kMaxAirspeed = 116; }
namespace boat {
inline constexpr std::uint32_t kTypeHash = 0x8E179807;
inline constexpr auto kTopSpeed = 32, kPropSlip = 52, kEngineLoad = 56;
}

// ---- Lookups. Main thread only, and only while inGameplay().

[[nodiscard]] bool inGameplay();
[[nodiscard]] Byte* component(Addr getter, Handle h);
[[nodiscard]] Byte* playerVehicle();
[[nodiscard]] bool isAlive(Handle vehicle);
[[nodiscard]] Byte* findHandling(Handle vehicle, std::uint32_t typeHash);
[[nodiscard]] Byte* archetypeOf(Byte* vehicle);
[[nodiscard]] Byte* colliderOf(Byte* vehicle);  // null if asleep or kinematic
[[nodiscard]] float speedOf(Byte* collider);
void scaleVelocity(Byte* collider, float k);

}  // namespace game
