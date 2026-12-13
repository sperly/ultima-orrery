#pragma once
#include "astro/ephemeris.hpp"
#include "sim/scale.hpp"
#include <deque>
#include <glm/glm.hpp>
#include <vector>

namespace sim {

struct TrailSettings {
    enum class Mode { Instant, DrawIn };
    Mode mode = Mode::Instant;
    bool show = true;
    double windowYears = 2.0;     // how far back trails reach
    int samplesPerOrbit = 48;     // per fastest relevant period
    int maxSamples = 12000;       // per body
    double moonOrbits = 3.0;      // trail length for moons seen from outside their system
    float width = 2.0f;
    float intensity = 1.0f;

    // Settings that change which samples exist (width/intensity/show don't).
    bool sameSampling(const TrailSettings& o) const {
        return mode == o.mode && windowYears == o.windowYears && samplesPerOrbit == o.samplesPerOrbit &&
               maxSamples == o.maxSamples && moonOrbits == o.moonOrbits;
    }
};

// Compact float copy of ScaleMapper::Rel.
struct RelF {
    glm::vec3 u, v, w;
    RelF() = default;
    explicit RelF(const ScaleMapper::Rel& r) : u(r.u), v(r.v), w(r.w) {}
    ScaleMapper::Rel toRel() const { return {glm::dvec3(u), glm::dvec3(v), glm::dvec3(w)}; }
};

// One trail point. Raw vectors are kept so scale changes only re-map, never re-solve orbits.
// The `from` fields are used only while a frame transition is in progress.
struct TrailSample {
    double t;
    RelF rawTo, rawFrom;
    glm::vec3 to, from;
};

// Frame state used to map a sample: center now, and (during a transition) the previous center.
struct FrameSpec {
    int center = 0;
    int fromCenter = -1;    // >= 0 while transitioning
    double blend = 1.0;     // 0 = fromCenter frame, 1 = center frame
    bool transitioning() const { return fromCenter >= 0; }
};

class TrailSystem {
public:
    explicit TrailSystem(const astro::Ephemeris& eph) : eph_(eph) {}

    // Bring all trails up to date for time jd.
    void update(double jd, const FrameSpec& frame, const ScaleMapper& mapper, const TrailSettings& s);
    // Forget everything (next update resamples; DrawIn restarts from now).
    void reset() { valid_ = false; }

    struct Trail {
        double dt = 1.0;            // sampling step (days)
        double duration = 1.0;      // trail length (days)
        double startLimit = -1e300; // DrawIn: no samples before this time
        std::deque<TrailSample> samples;
    };
    const std::vector<Trail>& trails() const { return trails_; }
    size_t sampleCount() const;
    // True if the sample data changed since the last call (for GPU upload).
    bool consumeDirty() { bool d = dirty_; dirty_ = false; return d; }

private:
    std::vector<Trail> configure(double jd, const FrameSpec& frame, const TrailSettings& s) const;
    void fill(TrailSample& s, int body, const FrameSpec& frame, const ScaleMapper& mapper) const;
    void remap(TrailSample& s, int body, const FrameSpec& frame, const ScaleMapper& mapper) const;
    double minPeriod(int body, int center) const;

    const astro::Ephemeris& eph_;
    std::vector<Trail> trails_;
    bool valid_ = false;
    bool dirty_ = true;
    int keyCenter_ = -1, keyFrom_ = -1;
    ScaleParams keyScale_;
    TrailSettings keySettings_;
};


} // namespace sim
