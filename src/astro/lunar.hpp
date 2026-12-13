#pragma once
#include <glm/glm.hpp>

namespace astro {

// Geocentric Moon position (km, J2000 ecliptic) from the largest terms of
// Meeus, "Astronomical Algorithms" ch. 47. Accurate to roughly 0.1-0.3 deg.
glm::dvec3 lunarPosition(double jd);

} // namespace astro
