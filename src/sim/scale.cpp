#include "sim/scale.hpp"
#include <algorithm>
#include <cmath>

namespace sim {

double ScaleMapper::displayRadius(int body) const {
    const astro::Body& b = cat_[body];
    double r = p_.sizeBase * std::pow(b.radiusKm / 6371.0, p_.sizePow);
    if (b.kind == astro::BodyKind::Star) r = std::min(r, p_.sunMax);
    return r;
}

glm::dvec3 ScaleMapper::compress(const glm::dvec3& r) const {
    double len = glm::length(r);
    if (len <= 0) return glm::dvec3(0.0);
    double au = len / astro::kAU;
    double d = p_.mode == ScaleParams::Mode::Power ? p_.distScale * std::pow(au, p_.distPow)
                                                   : p_.distScale * std::log1p(au / p_.logR0);
    return r * (d / len);
}

glm::dvec3 ScaleMapper::compressSatellite(const glm::dvec3& r, int parent, int moon) const {
    double len = glm::length(r);
    if (len <= 0) return glm::dvec3(0.0);
    double Rp = cat_[parent].radiusKm;
    double Rd = displayRadius(parent);
    double d = Rd * p_.satSpread * std::pow(len / Rp, p_.satPow);
    // Never let a moon sink into its exaggerated parent (or its rings).
    double extent = std::max(1.0, cat_[parent].ringOuterKm / Rp);
    double minD = Rd * extent + displayRadius(moon) * 1.5 + Rd * 0.1;
    return r * (std::max(d, minD) / len);
}

void ScaleMapper::mapAll(int center, const std::vector<glm::dvec3>& helio, std::vector<glm::dvec3>& out) const {
    out.resize(helio.size());
    auto fn = [&](int i) { return helio[size_t(i)]; };
    for (int i = 0; i < int(helio.size()); ++i) out[size_t(i)] = map(i, center, fn);
}

} // namespace sim
