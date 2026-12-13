#pragma once
#include "astro/catalog.hpp"
#include <glm/glm.hpp>
#include <vector>

namespace sim {

// Maps true positions (km) to display units, exaggerating sizes and compressing distances.
struct ScaleParams {
    enum class Mode { Power, Log };
    Mode mode = Mode::Power;
    double distScale = 10.0;  // display units for 1 AU (Power) or log multiplier
    double distPow = 0.5;     // exponent for Power mode (1 = true proportions)
    double logR0 = 0.1;       // AU, knee of the log curve
    double sizeBase = 0.15;   // display radius of an Earth-sized body
    double sizePow = 0.5;     // radius exponent (1 = true proportions between bodies)
    double sunMax = 1.2;      // cap on the Sun's display radius
    double satSpread = 1.0;   // moon distance multiplier (in parent display radii)
    double satPow = 0.5;      // moon distance exponent on (r / parent radius)

    bool operator==(const ScaleParams&) const = default;
};

class ScaleMapper {
public:
    ScaleMapper(const astro::Catalog& cat, ScaleParams p) : cat_(cat), p_(p) {}

    double displayRadius(int body) const;
    // Global distance compression of a vector between system roots.
    glm::dvec3 compress(const glm::dvec3& r) const;
    // Satellite offset compression around parent `parent` for moon `moon`.
    glm::dvec3 compressSatellite(const glm::dvec3& r, int parent, int moon) const;

    // The few true-space vectors a display position depends on (see mapRel).
    //   u: center - anchor (anchor = center's system root)
    //   v: moon ? parent - anchor : body - anchor
    //   w: moon ? body - parent : unused
    struct Rel { glm::dvec3 u{0.0}, v{0.0}, w{0.0}; };

    // `helio(i)` must return the heliocentric position (km) of body i at the instant considered.
    template <class HelioFn>
    Rel relInputs(int body, int center, HelioFn&& helio) const {
        Rel r;
        int anchor = cat_.systemRoot(center);
        glm::dvec3 a = helio(anchor);
        if (anchor != center) r.u = helio(center) - a;
        if (body == center) return r;
        const astro::Body& b = cat_[body];
        if (b.kind == astro::BodyKind::Moon) {
            glm::dvec3 p = helio(b.parent);
            r.v = p - a;
            r.w = helio(body) - p;
        } else {
            r.v = helio(body) - a;
        }
        return r;
    }

    // Display position of `body` in the frame centered on `center`, from relInputs().
    glm::dvec3 mapRel(int body, int center, const Rel& r) const {
        if (body == center) return glm::dvec3(0.0);
        int anchor = cat_.systemRoot(center);
        glm::dvec3 dAnchor(0.0);
        if (anchor != center) dAnchor = -compressSatellite(r.u, anchor, center);
        const astro::Body& b = cat_[body];
        if (b.kind == astro::BodyKind::Moon) {
            glm::dvec3 dParent = b.parent == anchor ? dAnchor : dAnchor + compress(r.v);
            return dParent + compressSatellite(r.w, b.parent, body);
        }
        return dAnchor + compress(r.v);
    }

    template <class HelioFn>
    glm::dvec3 map(int body, int center, HelioFn&& helio) const {
        return mapRel(body, center, relInputs(body, center, helio));
    }

    // Convenience: map all bodies given precomputed heliocentric positions.
    void mapAll(int center, const std::vector<glm::dvec3>& helio, std::vector<glm::dvec3>& out) const;

    const ScaleParams& params() const { return p_; }

private:
    const astro::Catalog& cat_;
    ScaleParams p_;
};

} // namespace sim
