#include "speed.hpp"

#include <algorithm>
#include <cstdio>

namespace speed {
namespace {

using namespace game;

// ---- Tuning.

constexpr float kFactor = VSPEED_FACTOR;
static_assert(kFactor >= 1.0f && kFactor <= 1000.0f);

constexpr float kMaxSpeedGround = 10'000.0f;  // physics limits in m/s; the stock limit is 150
constexpr float kMaxSpeedWater = 4'000.0f;
constexpr float kMaxSpeedAir = 20'000.0f;
constexpr float kGroundStep = 100.0f;         // metres per frame, so cars stay on loaded map
constexpr float kStreamStep = 300.0f;         // the game pauses map streaming above this
constexpr float kLiftSpeed = 80.0f;           // plane lift stops growing above this (m/s)
constexpr float kThrustSpeed = 40.0f;         // plane thrust stops falling off above this (m/s)

// ---- Vehicle classes (F-053).

enum class Class { Ignored, Ground, Plane, Rotor, Water };

Class classify(std::int8_t type)
{
    switch (type) {
    case 0: case 2: case 7: case 8: return Class::Ground;  // car, quad bike, bike, bicycle
    case 1: return Class::Plane;
    case 5: case 6: return Class::Rotor;                   // helicopter, blimp
    case 9: case 10: case 11: return Class::Water;         // boat, canoe, unnamed water type
    default: return Class::Ignored;
    }
}

const char* name(Class c)
{
    switch (c) {
    case Class::Ground: return "ground";
    case Class::Plane: return "plane";
    case Class::Rotor: return "helicopter (speed caps only)";
    case Class::Water: return "boat";
    default: return "ignored";
    }
}

float maxSpeed(Class c)
{
    return c == Class::Ground ? kMaxSpeedGround : c == Class::Water ? kMaxSpeedWater : kMaxSpeedAir;
}

// ---- State. Written by tick() on the main thread; planeFlight() reads it from a
// worker, but only while the main thread is waiting for that worker's task graph.

struct Edit {
    float* field = nullptr;
    float original = 0.0f;
    void begin(Byte* base, std::ptrdiff_t offset)
    {
        field = &game::field<float>(base, offset);
        original = *field;
    }
    void end()
    {
        if (field) *field = original;
        field = nullptr;
    }
};

struct Current {
    Handle handle = 0;
    Byte* vehicle = nullptr;
    Class cls = Class::Ignored;
    Byte* archetype = nullptr;
    float originalMaxSpeed = 0.0f;
    Edit speedPercent;                      // cars
    Edit lift, sideSlip, maxAirspeed;       // planes
    FreshScaler dragLinear, dragSquared;
};

// Boat handling is shared by every boat using it, so it outlives the vehicle. If the
// boat despawns first the edit stays, and this stops it being applied twice.
struct SharedBoat {
    struct Values {
        float topSpeed, propSlip, engineLoad;
        bool operator==(const Values&) const = default;
    };
    Byte* handling = nullptr;
    Values original{}, applied{};

    static Values read(Byte* h)
    {
        return {field<float>(h, boat::kTopSpeed), field<float>(h, boat::kPropSlip), field<float>(h, boat::kEngineLoad)};
    }
    static void write(Byte* h, const Values& v)
    {
        field<float>(h, boat::kTopSpeed) = v.topSpeed;
        field<float>(h, boat::kPropSlip) = v.propSlip;
        field<float>(h, boat::kEngineLoad) = v.engineLoad;
    }
    void apply(Byte* h)
    {
        const Values now = read(h);
        if (h == handling && now == applied) return;
        handling = h;
        original = now;
        write(h, {now.topSpeed * kFactor, now.propSlip * kFactor, now.engineLoad / (kFactor * kFactor * kFactor)});
        applied = read(h);
    }
    void restore(Byte* h)
    {
        if (!h || h != handling || read(h) != applied) return;
        write(h, original);
        handling = nullptr;
    }
};

Current g_now;
SharedBoat g_boat;
FlightFn g_originalFlight;
LogFn g_log;

// ---- Entering and leaving vehicles.

// The physics archetype can be replaced while driving, for example on breakage.
void updateSpeedCap()
{
    auto* arch = archetypeOf(g_now.vehicle);
    if (arch == g_now.archetype) return;
    g_now.archetype = arch;
    if (!arch) return;
    auto& cap = field<float>(arch, archetype::kMaxSpeed);
    g_now.originalMaxSpeed = cap;
    cap = std::max(cap, maxSpeed(g_now.cls));
}

void leave()
{
    streamJump.set(false);
    forceClamp.set(false);
    boat500.set(false);
    // Once the vehicle is gone its memory may be reused, so it must not be touched.
    if (g_now.cls != Class::Ignored && isAlive(g_now.handle)) {
        if (g_now.archetype && archetypeOf(g_now.vehicle) == g_now.archetype)
            field<float>(g_now.archetype, archetype::kMaxSpeed) = g_now.originalMaxSpeed;
        for (auto* edit : {&g_now.speedPercent, &g_now.lift, &g_now.sideSlip, &g_now.maxAirspeed}) edit->end();
        if (g_now.cls == Class::Water) g_boat.restore(findHandling(g_now.handle, boat::kTypeHash));
    }
    g_now = {};
}

void enter(Byte* vehicle, Handle handle)
{
    g_now.vehicle = vehicle;
    g_now.handle = handle;
    g_now.cls = classify(static_cast<std::int8_t>(vehicle[entity::kVehicleType]));

    switch (g_now.cls) {
    case Class::Ground:
        if (auto* phys = component(Addr::GetVehPhys, handle))
            g_now.speedPercent.begin(phys, vehphys::kTopSpeedPercent);
        break;
    case Class::Plane:
        if (auto* fm = component(Addr::GetFlightModel, handle)) {
            g_now.lift.begin(fm, flight::kLift);
            g_now.sideSlip.begin(fm, flight::kSideSlip);
            g_now.maxAirspeed.begin(fm, flight::kMaxAirspeed);
        }
        break;
    case Class::Rotor:
        forceClamp.set(true);
        break;
    case Class::Water:
        if (auto* handling = findHandling(handle, boat::kTypeHash)) g_boat.apply(handling);
        boat500.set(true);
        break;
    case Class::Ignored:
        break;
    }

    if (g_log) {
        char line[96];
        std::snprintf(line, sizeof line, "vehicle %08x, type %d: %s", static_cast<unsigned>(handle),
                      static_cast<std::int8_t>(vehicle[entity::kVehicleType]), name(g_now.cls));
        g_log(line);
    }
}

}  // namespace

void setLog(LogFn log) { g_log = log; }
void setOriginalFlight(FlightFn original) { g_originalFlight = original; }

void FreshScaler::apply(float* values, float k)
{
    for (std::size_t i = 0; i < written_.size(); ++i)
        if (values[i] != written_[i]) written_[i] = values[i] *= k;
}

void tick()
{
    if (!inGameplay()) return;

    auto* vehicle = playerVehicle();
    const Handle handle = vehicle ? field<Handle>(vehicle, entity::kHandle) : 0;
    if (handle != g_now.handle) {
        leave();
        if (vehicle) enter(vehicle, handle);
    }
    if (g_now.cls == Class::Ignored) return;

    updateSpeedCap();
    // The game turns this into taller gearing, less drag and more torque (B-016).
    if (g_now.speedPercent.field) *g_now.speedPercent.field = (kFactor - 1.0f) * 100.0f;

    auto* col = colliderOf(vehicle);
    if (!col) return;
    const float v = speedOf(col);
    float step = v * at<float>(Addr::GameDt);

    if (g_now.cls == Class::Ground && step > kGroundStep) {
        scaleVelocity(col, kGroundStep / step);
        step = kGroundStep;
    }
    if (g_now.lift.field) {
        const float k = v > kLiftSpeed ? (kLiftSpeed / v) * (kLiftSpeed / v) : 1.0f;
        *g_now.lift.field = g_now.lift.original * k;
        *g_now.sideSlip.field = g_now.sideSlip.original * k;
        const float stock = g_now.maxAirspeed.original;
        *g_now.maxAirspeed.field = v > kThrustSpeed ? std::min(stock, kThrustSpeed) : stock;
    }
    streamJump.set(step > kStreamStep);
}

void planeFlight(Byte* vehicle, float dt)
{
    g_originalFlight(vehicle, dt);
    if (g_now.cls != Class::Plane || field<Handle>(vehicle, entity::kHandle) != g_now.handle) return;

    // The game has just set this plane's drag for the frame (B-113).
    auto* holder = component(Addr::GetPhysHolder, g_now.handle);
    auto* inst = holder ? field<Byte*>(holder, 0x18) : nullptr;
    auto* arch = inst ? field<Byte*>(inst, physinst::kArchetype) : nullptr;
    if (!arch) return;
    g_now.dragLinear.apply(&field<float>(arch, archetype::kDragLinear), 1.0f / kFactor);
    g_now.dragSquared.apply(&field<float>(arch, archetype::kDragSquared), 1.0f / (kFactor * kFactor));
}

}  // namespace speed
