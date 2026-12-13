#pragma once

namespace sim {

struct Clock {
    double jd = 2451545.0;
    double rate = 5.0;          // simulated days per real second (sign = direction)
    bool paused = false;
    bool fixedStep = false;     // recording: advance by rate / fixedFps per frame
    double fixedFps = 30.0;

    // Advance and return the simulated days elapsed.
    double advance(double realDt);
};

} // namespace sim
