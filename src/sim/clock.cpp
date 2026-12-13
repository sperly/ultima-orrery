#include "sim/clock.hpp"

namespace sim {

double Clock::advance(double realDt) {
    if (paused) return 0.0;
    double dt = fixedStep ? 1.0 / fixedFps : realDt;
    if (dt > 0.25) dt = 0.25;   // don't jump after a stall
    double d = rate * dt;
    jd += d;
    return d;
}

} // namespace sim
