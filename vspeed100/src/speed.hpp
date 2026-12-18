#pragma once

#include "game.hpp"

#include <array>
#include <limits>

namespace speed {

using LogFn = void (*)(const char*);
void setLog(LogFn log);

// Once per frame, on the main thread.
void tick();

// Replacement for the plane's flight update.
using FlightFn = void (*)(game::Byte* vehicle, float dt);
void setOriginalFlight(FlightFn original);
void planeFlight(game::Byte* vehicle, float dt);

// Scales three floats the game normally rewrites each frame. On a frame where it did
// not, they still hold our value and are left alone, so the scaling never compounds.
class FreshScaler {
public:
    void apply(float* values, float k);
    void reset() { *this = {}; }

private:
    static constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
    std::array<float, 3> written_{kNone, kNone, kNone};
};

}  // namespace speed
