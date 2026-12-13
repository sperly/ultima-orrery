#include "astro/ephemeris.hpp"
#include "sim/scale.hpp"
#include <doctest/doctest.h>

using namespace astro;

TEST_CASE("Moons stay outside their exaggerated parents") {
    const Catalog& cat = Catalog::solarSystem();
    Ephemeris eph(cat);
    std::vector<glm::dvec3> helio, disp;
    for (double sizePow : {0.2, 0.5, 1.0}) {
        for (double sizeBase : {0.05, 0.15, 0.6}) {
            for (double spread : {0.1, 1.0, 3.0}) {
                sim::ScaleParams p;
                p.sizePow = sizePow;
                p.sizeBase = sizeBase;
                p.satSpread = spread;
                sim::ScaleMapper m(cat, p);
                eph.computeAll(2460000.5, helio);
                for (int center : {0, cat.find("Earth"), cat.find("Moon"), cat.find("Io")}) {
                    m.mapAll(center, helio, disp);
                    CHECK(glm::length(disp[size_t(center)]) == doctest::Approx(0.0));
                    for (int i = 0; i < cat.size(); ++i) {
                        if (cat[i].kind != BodyKind::Moon) continue;
                        int par = cat[i].parent;
                        double gap = glm::length(disp[size_t(i)] - disp[size_t(par)]);
                        CHECK(gap > m.displayRadius(par) + m.displayRadius(i));
                    }
                }
            }
        }
    }
}

TEST_CASE("Power mode with exponent 1 preserves ratios") {
    const Catalog& cat = Catalog::solarSystem();
    sim::ScaleParams p;
    p.distPow = 1.0;
    sim::ScaleMapper m(cat, p);
    glm::dvec3 a = m.compress({kAU, 0, 0}), b = m.compress({0, 5 * kAU, 0});
    CHECK(glm::length(b) / glm::length(a) == doctest::Approx(5.0));
}
