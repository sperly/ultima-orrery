#include "astro/ephemeris.hpp"
#include "astro/lunar.hpp"
#include <cmath>

namespace astro {

glm::dvec3 Ephemeris::relative(int body, double jd) const {
    const Body& b = cat_[body];
    if (b.parent < 0) return glm::dvec3(0.0);
    if (b.lunarSeries) return lunarPosition(jd);
    return cat_.refFrame(body) * orbitPosition(b.orbit, jd);
}

glm::dvec3 Ephemeris::heliocentric(int body, double jd) const {
    const Body& b = cat_[body];
    if (b.parent < 0) return glm::dvec3(0.0);
    glm::dvec3 p;
    if (b.baryFraction > 0) {
        // Parent's tabulated point is the barycenter of parent + this body.
        int par = b.parent;
        glm::dvec3 bary = heliocentric(cat_[par].parent, jd) + relative(par, jd);
        p = bary + relative(body, jd) * (1.0 - b.baryFraction);
    } else {
        p = heliocentric(b.parent, jd) + relative(body, jd);
    }
    int child = cat_.baryChild(body);
    if (child >= 0) p -= relative(child, jd) * cat_[child].baryFraction;
    return p;
}

void Ephemeris::computeAll(double jd, std::vector<glm::dvec3>& out) const {
    out.resize(size_t(cat_.size()));
    for (int i = 0; i < cat_.size(); ++i) out[size_t(i)] = heliocentric(i, jd);
}

double Ephemeris::spinSign(int body, double jd, const std::vector<glm::dvec3>& helio) const {
    const Body& b = cat_[body];
    if (b.rotation.tidallyLocked && b.parent >= 0) {
        // Synchronous rotation turns the same way the body orbits its parent.
        glm::dvec3 r0 = relative(body, jd), r1 = relative(body, jd + 0.01);
        glm::dvec3 pole = orientation(body, jd, helio)[2];
        return glm::dot(glm::cross(r0, r1), pole) >= 0 ? 1.0 : -1.0;
    }
    return b.rotation.Wdot >= 0 ? 1.0 : -1.0;
}

glm::dmat3 Ephemeris::orientation(int body, double jd, const std::vector<glm::dvec3>& helio) const {
    const Body& b = cat_[body];
    const RotationModel& r = b.rotation;
    double T = (jd - 2451545.0) / 36525.0;
    double d = jd - 2451545.0;
    double ra = (r.poleRA + r.poleRARate * T) * kDeg;
    double dec = (r.poleDec + r.poleDecRate * T) * kDeg;
    glm::dvec3 pole = equatorialToEcliptic() *
                      glm::dvec3(std::cos(dec) * std::cos(ra), std::cos(dec) * std::sin(ra), std::sin(dec));

    if (b.lunarSeries) {
        // Cassini state: the spin axis is 1.543 deg from the ecliptic pole, on the opposite side
        // from the orbit pole, and precesses with the 18.6-year node.
        double node = (b.orbit.node + b.orbit.nodeRate * T) * kDeg;
        double I = 1.543 * kDeg;
        pole = glm::dvec3(-std::sin(I) * std::sin(node), std::sin(I) * std::cos(node), std::cos(I));
    }
    if (r.tidallyLocked && b.parent >= 0) {
        glm::dvec3 toParent = helio[size_t(b.parent)] - helio[size_t(body)];
        glm::dvec3 x = toParent - pole * glm::dot(toParent, pole);
        if (glm::length(x) < 1e-9) x = glm::dvec3(1, 0, 0);
        x = glm::normalize(x);
        return glm::dmat3(x, glm::cross(pole, x), pole);
    }

    // Prime meridian measured from the node of the body equator on the ICRF equator.
    glm::dmat3 base = poleFrameToEcliptic(r.poleRA + r.poleRARate * T, r.poleDec + r.poleDecRate * T);
    double W = (r.W0 + r.Wdot * d) * kDeg;
    double cW = std::cos(W), sW = std::sin(W);
    glm::dvec3 x = base[0] * cW + base[1] * sW;
    glm::dvec3 y = -base[0] * sW + base[1] * cW;
    return glm::dmat3(x, y, base[2]);
}

} // namespace astro
