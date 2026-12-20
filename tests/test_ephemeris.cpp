#include "astro/ephemeris.hpp"
#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>

using namespace astro;

namespace {
// Reference vectors from JPL Horizons (VECTORS, ecliptic J2000, km).
struct Ref { const char* body; const char* center; double jd; glm::dvec3 pos; double tolDeg; };

const Ref kRefs[] = {
    {"Mars", "Sun", 2451545.0, {2.080481406418420E+08, -2.007052628025221E+06, -5.156288959268022E+06}, 0.1},
    {"Mars", "Sun", 2460676.5, {-7.804309481287776E+07, 2.281718450076631E+08, 6.695342168331429E+06}, 0.1},
    {"Jupiter", "Sun", 2451545.0, {5.985676246570644E+08, 4.396046799481729E+08, -1.522686167298746E+07}, 0.1},
    {"Jupiter", "Sun", 2460676.5, {1.579803698060460E+08, 7.437186577256843E+08, -6.623904060887098E+06}, 0.1},
    {"Earth", "Sun", 2451545.0, {-2.649903367743050E+07, 1.446972967925493E+08, -6.111494259536266E+02}, 0.05},
    {"Earth", "Sun", 2460676.5, {-2.673066229892559E+07, 1.446585671920011E+08, -7.643589382000268E+03}, 0.05},
    {"Pluto", "Sun", 2451545.0, {-1.477330922306794E+09, -4.182574867536495E+09, 8.752154807950007E+08}, 0.1},
    {"Pluto", "Sun", 2460676.5, {2.726992107850441E+09, -4.489134839615366E+09, -3.081440555942690E+08}, 0.1},
    {"Moon", "Earth", 2451545.0, {-2.916083841877129E+05, -2.749797416731504E+05, 3.627119662699287E+04}, 0.5},
    {"Moon", "Earth", 2460676.5, {1.520523605713538E+05, -3.488036665045074E+05, -3.066409317095052E+04}, 0.5},
    {"Io", "Jupiter", 2451545.0, {3.997142363295730E+05, 1.292666509466162E+05, 1.066325607327993E+04}, 0.5},
    {"Io", "Jupiter", 2460676.5, {-3.317672233633774E+05, -2.597271443741540E+05, -1.391580032062497E+04}, 0.5},
    {"Titan", "Saturn", 2451545.0, {-9.468029384488795E+05, 7.668680317005697E+05, -3.029599876766361E+05}, 0.5},
    {"Titan", "Saturn", 2460676.5, {1.102993626211741E+06, 3.485460476205249E+05, -2.895934691702564E+05}, 0.5},
};

double angleDeg(glm::dvec3 a, glm::dvec3 b) {
    double c = glm::dot(glm::normalize(a), glm::normalize(b));
    return std::acos(std::clamp(c, -1.0, 1.0)) / kDeg;
}
} // namespace

TEST_CASE("Positions match JPL Horizons") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    for (const Ref& r : kRefs) {
        int b = cat.find(r.body), c = cat.find(r.center);
        REQUIRE(b >= 0);
        REQUIRE(c >= 0);
        glm::dvec3 p = eph.heliocentric(b, r.jd) - eph.heliocentric(c, r.jd);
        double ang = angleDeg(p, r.pos);
        double distErr = std::abs(glm::length(p) / glm::length(r.pos) - 1.0);
        INFO(r.body, " wrt ", r.center, " at JD ", r.jd, ": angle err ", ang, " deg, dist err ", distErr);
        CHECK(ang < r.tolDeg);
        CHECK(distErr < 0.01);
    }
}

TEST_CASE("Earth-Moon barycenter offset") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    int earth = cat.find("Earth"), moon = cat.find("Moon");
    double jd = 2460000.5;
    glm::dvec3 emb = eph.relative(earth, jd);
    double f = cat[moon].baryFraction;
    glm::dvec3 bary = eph.heliocentric(earth, jd) * (1 - f) + eph.heliocentric(moon, jd) * f;
    CHECK(glm::length(bary - emb) < 1.0);
    CHECK(glm::length(eph.heliocentric(moon, jd) - eph.heliocentric(earth, jd)) ==
          doctest::Approx(glm::length(eph.relative(moon, jd))));
}

TEST_CASE("Orientation matrices are orthonormal") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    std::vector<glm::dvec3> helio;
    eph.computeAll(2460000.5, helio);
    for (int i = 0; i < cat.size(); ++i) {
        glm::dmat3 m = eph.orientation(i, 2460000.5, helio);
        glm::dmat3 id = glm::transpose(m) * m;
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b) CHECK(id[a][b] == doctest::Approx(a == b ? 1.0 : 0.0).epsilon(1e-9));
    }
}

TEST_CASE("Moon obeys Cassini's laws") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    int moon = cat.find("Moon");
    std::vector<glm::dvec3> helio;
    for (double jd : {2451545.0, 2455000.0, 2460000.0}) {
        eph.computeAll(jd, helio);
        glm::dvec3 spin = eph.orientation(moon, jd, helio)[2];
        glm::dvec3 r = eph.relative(moon, jd), v = eph.relative(moon, jd + 0.01) - eph.relative(moon, jd - 0.01);
        glm::dvec3 n = glm::normalize(glm::cross(r, v));
        CHECK(std::acos(spin.z) / kDeg == doctest::Approx(1.543).epsilon(0.01));
        // Obliquity to the instantaneous orbit: 6.68 deg on average (orbit wobbles +-0.15 deg).
        CHECK(std::acos(glm::dot(spin, n)) / kDeg == doctest::Approx(6.68).epsilon(0.04));
    }
}

TEST_CASE("spin direction: right-hand-rule pole vs IAU north") {
    const auto& cat = astro::Catalog::solarSystem();
    astro::Ephemeris eph(cat);
    std::vector<glm::dvec3> helio;
    const double jd = 2451545.0;
    eph.computeAll(jd, helio);
    auto spin = [&](const char* n) { return eph.spinSign(cat.find(n), jd, helio); };
    CHECK(spin("Earth") == 1.0);
    CHECK(spin("Mars") == 1.0);
    CHECK(spin("Jupiter") == 1.0);
    CHECK(spin("Venus") == -1.0);
    CHECK(spin("Uranus") == -1.0);
    CHECK(spin("Moon") == 1.0);
    CHECK(spin("Io") == 1.0);
    // Right-hand-rule spin poles: Earth's within 23.4 deg of ecliptic north, Venus' near ecliptic south.
    auto spinPole = [&](const char* n) {
        int i = cat.find(n);
        return eph.orientation(i, jd, helio)[2] * eph.spinSign(i, jd, helio);
    };
    CHECK(std::acos(spinPole("Earth").z) * 180 / 3.14159265358979 == doctest::Approx(23.44).epsilon(0.01));
    CHECK(std::acos(spinPole("Venus").z) * 180 / 3.14159265358979 > 170.0);
    CHECK(std::acos(spinPole("Uranus").z) * 180 / 3.14159265358979 == doctest::Approx(97.8).epsilon(0.01));
    // Synchronous moons spin the way they orbit: Titania with Uranus, Triton (retrograde) against Neptune.
    CHECK(glm::dot(spinPole("Titania"), spinPole("Uranus")) > 0.99);
    CHECK(glm::dot(spinPole("Triton"), spinPole("Neptune")) < -0.85);
}
