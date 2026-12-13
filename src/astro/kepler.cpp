#include "astro/kepler.hpp"
#include <cmath>

namespace astro {

static double wrapRad(double x) {
    x = std::fmod(x, 2 * kPi);
    if (x > kPi) x -= 2 * kPi;
    if (x < -kPi) x += 2 * kPi;
    return x;
}

double OrbitElements::periodDays() const {
    return LRate != 0 ? 360.0 * 36525.0 / std::abs(LRate) : 0.0;
}

double solveKepler(double M, double e) {
    M = wrapRad(M);
    double E = e < 0.8 ? M : (M < 0 ? -kPi : kPi);
    for (int k = 0; k < 30; ++k) {
        double f = E - e * std::sin(E) - M;
        double d = f / (1 - e * std::cos(E));
        E -= d;
        if (std::abs(d) < 1e-13) break;
    }
    return E;
}

ElementsAt elementsAt(const OrbitElements& el, double jd) {
    double T = (jd - el.epochJD) / 36525.0;
    auto wrap360 = [](double d) { d = std::fmod(d, 360.0); return d < 0 ? d + 360.0 : d; };
    ElementsAt o;
    o.a = el.a + el.aRate * T;
    o.e = el.e + el.eRate * T;
    o.i = el.i + el.iRate * T;
    o.node = wrap360(el.node + el.nodeRate * T);
    o.varpi = wrap360(el.varpi + el.varpiRate * T);
    o.L = wrap360(el.L + el.LRate * T);
    o.M = wrap360(o.L - o.varpi);
    double E = solveKepler(o.M * kDeg, o.e);
    o.E = wrap360(E / kDeg);
    o.nu = wrap360(2.0 * std::atan2(std::sqrt(1 + o.e) * std::sin(E / 2), std::sqrt(1 - o.e) * std::cos(E / 2)) / kDeg);
    o.r = o.a * (1 - o.e * std::cos(E));
    return o;
}

glm::dvec3 orbitPosition(const OrbitElements& el, double jd) {
    double T = (jd - el.epochJD) / 36525.0;
    double a = el.a + el.aRate * T;
    double e = el.e + el.eRate * T;
    double i = (el.i + el.iRate * T) * kDeg;
    double L = (el.L + el.LRate * T) * kDeg;
    double varpi = (el.varpi + el.varpiRate * T) * kDeg;
    double node = (el.node + el.nodeRate * T) * kDeg;
    double w = varpi - node;
    double M = L - varpi;

    double E = solveKepler(M, e);
    double xp = a * (std::cos(E) - e);
    double yp = a * std::sqrt(1 - e * e) * std::sin(E);

    double cw = std::cos(w), sw = std::sin(w);
    double cO = std::cos(node), sO = std::sin(node);
    double ci = std::cos(i), si = std::sin(i);
    return {
        (cw * cO - sw * sO * ci) * xp + (-sw * cO - cw * sO * ci) * yp,
        (cw * sO + sw * cO * ci) * xp + (-sw * sO + cw * cO * ci) * yp,
        (sw * si) * xp + (cw * si) * yp,
    };
}

glm::dmat3 equatorialToEcliptic() {
    double c = std::cos(kObliquityJ2000 * kDeg), s = std::sin(kObliquityJ2000 * kDeg);
    // glm is column-major: columns are images of the equatorial basis vectors.
    return glm::dmat3(glm::dvec3(1, 0, 0), glm::dvec3(0, c, -s), glm::dvec3(0, s, c));
}

glm::dmat3 poleFrameToEcliptic(double poleRA, double poleDec) {
    double a = poleRA * kDeg, d = poleDec * kDeg;
    glm::dvec3 z(std::cos(d) * std::cos(a), std::cos(d) * std::sin(a), std::sin(d));
    glm::dvec3 x(-std::sin(a), std::cos(a), 0.0);
    glm::dvec3 y = glm::cross(z, x);
    return equatorialToEcliptic() * glm::dmat3(x, y, z);
}

OrbitElements satelliteElements(double a, double e, double w, double M, double i, double node,
                                double periodDays, double apsisYears, double nodeYears) {
    OrbitElements el;
    el.a = a;
    el.e = e;
    el.i = i;
    el.node = node;
    el.varpi = node + w;
    el.L = node + w + M;
    bool prograde = i < 90.0;
    // JPL periods are sidereal: they set the mean-longitude rate directly.
    // For retrograde orbits the longitude in the reference plane decreases, but
    // our rotation (i > 90) already reverses the sense, so the rate stays positive.
    el.LRate = 360.0 / periodDays * 36525.0;
    // Oblateness makes apsides advance and nodes regress for prograde orbits (reversed for retrograde).
    if (apsisYears > 0) el.varpiRate = (prograde ? 1 : -1) * 360.0 / apsisYears * 100.0;
    if (nodeYears > 0) el.nodeRate = (prograde ? -1 : 1) * 360.0 / nodeYears * 100.0;
    return el;
}

OrbitElements planetElements(double a, double aRate, double e, double eRate, double i, double iRate,
                             double L, double LRate, double varpi, double varpiRate, double node,
                             double nodeRate) {
    OrbitElements el;
    el.a = a * kAU;
    el.aRate = aRate * kAU;
    el.e = e;
    el.eRate = eRate;
    el.i = i;
    el.iRate = iRate;
    el.L = L;
    el.LRate = LRate;
    el.varpi = varpi;
    el.varpiRate = varpiRate;
    el.node = node;
    el.nodeRate = nodeRate;
    return el;
}

} // namespace astro
