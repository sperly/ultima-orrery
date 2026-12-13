#include "sim/trails.hpp"
#include <cmath>
#include <doctest/doctest.h>

using namespace astro;

// Mimics a user dragging sliders while time plays: scale and trail settings change every
// frame while the window slides, trims and extends trails, and frames switch mid-way.
TEST_CASE("Trails survive slider changes while playing") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    sim::TrailSystem trails(eph);
    sim::TrailSettings ts;
    ts.windowYears = 0.5;
    ts.maxSamples = 2000;
    sim::ScaleParams sp;
    double jd = 2461000.5;
    int centers[] = {0, cat.find("Earth"), cat.find("Moon"), cat.find("Io")};
    for (int frame = 0; frame < 400; ++frame) {
        jd += (frame % 50 < 40 ? 3.0 : -5.0);      // forwards, then backwards
        sp.distPow = 0.3 + 0.002 * frame;         // scale slider drag
        sp.sizeBase = 0.05 + 0.001 * frame;
        if (frame % 37 == 0) ts.windowYears = 0.2 + (frame % 3) * 0.3;
        if (frame % 61 == 0) ts.samplesPerOrbit = 16 + frame % 64;
        if (frame % 90 == 0) ts.mode = ts.mode == sim::TrailSettings::Mode::Instant
                                           ? sim::TrailSettings::Mode::DrawIn : sim::TrailSettings::Mode::Instant;
        int c = centers[(frame / 70) % 4];
        int from = (frame % 70) < 20 ? centers[((frame / 70) + 3) % 4] : -1;
        if (from == c) from = -1;
        sim::ScaleMapper m(cat, sp);
        trails.update(jd, {c, from, 0.5}, m, ts);
        for (const auto& t : trails.trails())
            for (const auto& s : t.samples) REQUIRE(std::isfinite(s.to.x));
    }
    CHECK(trails.sampleCount() > 0);
}
