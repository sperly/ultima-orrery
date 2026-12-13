#include "sim/trails.hpp"
#include <algorithm>
#include <cmath>
#include <thread>

namespace sim {

using astro::BodyKind;

template <class Fn> void parallelFor(size_t n, Fn&& fn) {
    unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    size_t threads = std::min<size_t>(hw, (n + 255) / 256);
    if (threads <= 1) {
        for (size_t i = 0; i < n; ++i) fn(i);
        return;
    }
    std::vector<std::thread> pool;
    size_t chunk = (n + threads - 1) / threads;
    for (size_t t = 0; t < threads; ++t) {
        size_t lo = t * chunk, hi = std::min(n, lo + chunk);
        if (lo >= hi) break;
        pool.emplace_back([lo, hi, &fn] { for (size_t i = lo; i < hi; ++i) fn(i); });
    }
    for (auto& th : pool) th.join();
}

namespace {
// Bodies on the path from `b` up to the root (b first).
std::vector<int> chain(const astro::Catalog& cat, int b) {
    std::vector<int> c;
    for (int i = b; i >= 0; i = cat[i].parent) c.push_back(i);
    return c;
}
} // namespace

double TrailSystem::minPeriod(int body, int center) const {
    const astro::Catalog& cat = eph_.catalog();
    std::vector<int> a = chain(cat, body), b = chain(cat, center);
    double p = 1e9;
    auto consider = [&](const std::vector<int>& c, const std::vector<int>& other) {
        for (int i : c) {
            if (std::find(other.begin(), other.end(), i) != other.end()) break;  // common ancestor
            if (cat[i].parent >= 0) p = std::min(p, cat[i].orbit.periodDays());
        }
    };
    consider(a, b);
    consider(b, a);
    return p;
}

void TrailSystem::fill(TrailSample& s, int body, const FrameSpec& f, const ScaleMapper& m) const {
    // Each body's heliocentric position is needed at most once per sample.
    glm::dvec3 cache[64];
    unsigned long long have = 0;
    double t = s.t;
    auto helio = [&](int i) -> glm::dvec3 {
        if (!(have >> i & 1ull)) { cache[i] = eph_.heliocentric(i, t); have |= 1ull << i; }
        return cache[i];
    };
    s.rawTo = RelF(m.relInputs(body, f.center, helio));
    if (f.transitioning()) s.rawFrom = RelF(m.relInputs(body, f.fromCenter, helio));
    remap(s, body, f, m);
}

void TrailSystem::remap(TrailSample& s, int body, const FrameSpec& f, const ScaleMapper& m) const {
    s.to = glm::vec3(m.mapRel(body, f.center, s.rawTo.toRel()));
    s.from = f.transitioning() ? glm::vec3(m.mapRel(body, f.fromCenter, s.rawFrom.toRel())) : s.to;
}

std::vector<TrailSystem::Trail> TrailSystem::configure(double jd, const FrameSpec& f, const TrailSettings& s) const {
    const astro::Catalog& cat = eph_.catalog();
    std::vector<Trail> out(size_t(cat.size()));
    double window = s.windowYears * 365.25;
    for (int b = 0; b < cat.size(); ++b) {
        Trail& tr = out[size_t(b)];
        double p = minPeriod(b, f.center);
        if (f.transitioning()) p = std::min(p, minPeriod(b, f.fromCenter));
        if (p >= 1e9) p = 365.25;
        double dur = window;
        // A moon seen from outside its own system only needs a few of its loops.
        if (cat[b].kind == BodyKind::Moon) {
            int sys = cat[b].parent;
            bool inside = cat.systemRoot(f.center) == sys ||
                          (f.transitioning() && cat.systemRoot(f.fromCenter) == sys);
            if (!inside) dur = std::min(dur, s.moonOrbits * cat[b].orbit.periodDays());
        }
        // A plain two-body orbit (body around the center, or the parent seen from its moon)
        // retraces the same ellipse: a few laps are enough.
        auto pairPeriod = [&](int c) -> double {
            if (cat[b].parent == c) return cat[b].orbit.periodDays();
            if (cat[c].parent == b) return cat[c].orbit.periodDays();
            return 0.0;
        };
        double pp = pairPeriod(f.center);
        if (f.transitioning()) {
            // Samples must serve both frames: cap only if both frames are two-body views.
            double q = pairPeriod(f.fromCenter);
            pp = (pp > 0 && q > 0) ? std::max(pp, q) : 0.0;
        }
        if (pp > 0 && pp < 182.0) dur = std::min(dur, s.moonOrbits * pp);
        double dt = p / std::max(4, s.samplesPerOrbit);
        if (dur / dt > s.maxSamples) dur = dt * s.maxSamples;
        tr.dt = dt;
        tr.duration = dur;
        if (s.mode == TrailSettings::Mode::DrawIn) tr.startLimit = jd;
    }
    return out;
}

void TrailSystem::update(double jd, const FrameSpec& f, const ScaleMapper& m, const TrailSettings& s) {
    const astro::Catalog& cat = eph_.catalog();
    const bool frameChanged = !valid_ || f.center != keyCenter_ || f.fromCenter != keyFrom_ ||
                              !s.sameSampling(keySettings_);
    const bool scaleChanged = !(m.params() == keyScale_);

    // Work list for the parallel pass: (body, sample) pairs that need filling or remapping.
    std::vector<std::pair<int, TrailSample*>> toFill, toRemap;

    if (frameChanged) {
        std::vector<Trail> next = configure(jd, f, s);
        const bool sameMode = valid_ && keySettings_.mode == s.mode;
        const bool drawIn = s.mode == TrailSettings::Mode::DrawIn;
        // A transition finishing (from -> none) or starting keeps the same final center.
        const bool sameTarget = valid_ && f.center == keyCenter_ && s.sameSampling(keySettings_);
        for (size_t i = 0; i < next.size(); ++i) {
            if (sameMode && drawIn && sameTarget) next[i].startLimit = trails_[i].startLimit;
            // Transition finished: keep samples whose spacing didn't change; just drop the `from` data.
            if (sameTarget && !f.transitioning() && trails_[i].dt == next[i].dt) {
                next[i].samples = std::move(trails_[i].samples);
                for (auto& smp : next[i].samples) smp.from = smp.to;
            }
        }
        trails_ = std::move(next);
        keyCenter_ = f.center;
        keyFrom_ = f.fromCenter;
        keySettings_ = s;
        valid_ = true;
        dirty_ = true;
    }
    keyScale_ = m.params();
    keySettings_.width = s.width;
    keySettings_.intensity = s.intensity;
    keySettings_.show = s.show;

    // Collected only after all trimming/extension below: popping deque elements frees them,
    // so pointers gathered earlier would dangle.
    auto remapAll = [&] {
        if (!scaleChanged || frameChanged) return;
        for (int b = 0; b < cat.size(); ++b)
            for (auto& smp : trails_[size_t(b)].samples) toRemap.push_back({b, &smp});
        parallelFor(toRemap.size(), [&](size_t k) { remap(*toRemap[k].second, toRemap[k].first, f, m); });
        dirty_ = true;
    };

    if (!s.show) {
        remapAll();
        return;
    }

    for (int b = 0; b < cat.size(); ++b) {
        Trail& tr = trails_[size_t(b)];
        auto& q = tr.samples;
        if (b == f.center && !f.transitioning()) {
            if (!q.empty()) { q.clear(); dirty_ = true; }
            continue;
        }
        double lo = std::max(jd - tr.duration, tr.startLimit);
        // Grid-aligned sample times so incremental updates reuse the same points.
        double kLo = std::ceil(lo / tr.dt), kHi = std::floor(jd / tr.dt);
        while (!q.empty() && q.back().t > jd) { q.pop_back(); dirty_ = true; }
        while (!q.empty() && q.front().t < kLo * tr.dt - 1e-9) { q.pop_front(); dirty_ = true; }
        if (kHi < kLo) continue;
        auto blank = [](double t) { TrailSample s{}; s.t = t; return s; };
        if (q.empty()) {
            for (double k = kLo; k <= kHi; k += 1) q.push_back(blank(k * tr.dt));
            for (auto& smp : q) toFill.push_back({b, &smp});
            continue;
        }
        double kBack = std::round(q.back().t / tr.dt), kFront = std::round(q.front().t / tr.dt);
        size_t before = q.size();
        size_t addedFront = 0;
        for (double k = kBack + 1; k <= kHi; k += 1) q.push_back(blank(k * tr.dt));
        for (double k = kFront - 1; k >= kLo; k -= 1) { q.push_front(blank(k * tr.dt)); ++addedFront; }
        size_t addedBack = q.size() - before - addedFront;
        for (size_t k = 0; k < addedFront; ++k) toFill.push_back({b, &q[k]});
        for (size_t k = q.size() - addedBack; k < q.size(); ++k) toFill.push_back({b, &q[k]});
    }
    // Deque push/pop never moves surviving elements, and nothing is erased after this point.
    if (!toFill.empty()) {
        parallelFor(toFill.size(), [&](size_t k) { fill(*toFill[k].second, toFill[k].first, f, m); });
        dirty_ = true;
    }
    // Samples just filled are already mapped with the new scale; remapping them again is harmless.
    remapAll();
}

size_t TrailSystem::sampleCount() const {
    size_t n = 0;
    for (auto& t : trails_) n += t.samples.size();
    return n;
}

} // namespace sim
