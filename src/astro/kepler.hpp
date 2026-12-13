#pragma once
#include <glm/glm.hpp>

namespace astro {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;
constexpr double kAU = 149597870.7;            // km
constexpr double kObliquityJ2000 = 23.43928;   // deg

// Osculating-style mean elements with linear rates (per Julian century),
// in the "mean longitude" form used by JPL's approximate planet table.
struct OrbitElements {
    double a = 0, aRate = 0;          // semi-major axis, km
    double e = 0, eRate = 0;          // eccentricity
    double i = 0, iRate = 0;          // inclination, deg
    double L = 0, LRate = 0;          // mean longitude, deg
    double varpi = 0, varpiRate = 0;  // longitude of periapsis, deg
    double node = 0, nodeRate = 0;    // longitude of ascending node, deg
    double epochJD = 2451545.0;

    // Orbital period, days (from the mean-longitude rate).
    double periodDays() const;
};

// Elements evaluated at a date, plus the anomalies that follow from them.
struct ElementsAt {
    double a, e, i, node, varpi, L;   // km, -, deg, deg, deg, deg
    double M, E, nu;                  // mean, eccentric, true anomaly (deg, 0..360)
    double r;                         // orbital radius, km
};
ElementsAt elementsAt(const OrbitElements& el, double jd);

// Solve Kepler's equation M = E - e sin E for E (radians).
double solveKepler(double M, double e);

// Position (km) in the orbit's reference-plane frame at Julian date jd.
glm::dvec3 orbitPosition(const OrbitElements& el, double jd);

// Rotation taking vectors from a frame whose z axis is the pole (RA, Dec in
// ICRF equatorial, degrees) and whose x axis is the ascending node of that
// plane on the ICRF equator, into the J2000 ecliptic frame.
glm::dmat3 poleFrameToEcliptic(double poleRA, double poleDec);

// ICRF equatorial -> J2000 ecliptic.
glm::dmat3 equatorialToEcliptic();

// Elements from a JPL SSD satellite mean-element row
// (a km, e, argument of periapsis w, mean anomaly M, i, node, period days,
//  apsidal and nodal precession periods in years; 0 = none).
OrbitElements satelliteElements(double a, double e, double w, double M, double i,
                                double node, double periodDays, double apsisYears,
                                double nodeYears);

// Elements from JPL "Approximate Positions of the Planets" (a in AU, rates per century).
OrbitElements planetElements(double a, double aRate, double e, double eRate, double i, double iRate,
                             double L, double LRate, double varpi, double varpiRate,
                             double node, double nodeRate);

} // namespace astro
