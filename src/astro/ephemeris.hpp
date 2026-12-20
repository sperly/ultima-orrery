#pragma once
#include "astro/catalog.hpp"
#include <glm/glm.hpp>
#include <vector>

namespace astro {

// Analytic positions of every catalog body, heliocentric J2000 ecliptic, km.
class Ephemeris {
public:
    explicit Ephemeris(const Catalog& cat) : cat_(cat) {}

    // Position of `body` relative to its parent's tabulated point (barycenter for Earth/Pluto).
    glm::dvec3 relative(int body, double jd) const;

    // Heliocentric position of a single body.
    glm::dvec3 heliocentric(int body, double jd) const;

    // Heliocentric positions of all bodies at once.
    void computeAll(double jd, std::vector<glm::dvec3>& out) const;

    // Body-fixed -> ecliptic orientation (columns: prime meridian, 90E, north pole).
    glm::dmat3 orientation(int body, double jd, const std::vector<glm::dvec3>& helio) const;

    // +1 if the body spins counter-clockwise around its IAU north pole (orientation column 2),
    // -1 if it spins the other way (Venus, Uranus, Pluto, Triton): the right-hand-rule spin pole
    // is then the IAU south pole.
    double spinSign(int body, double jd, const std::vector<glm::dvec3>& helio) const;

    const Catalog& catalog() const { return cat_; }

private:
    const Catalog& cat_;
};

} // namespace astro
