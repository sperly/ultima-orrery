#include "astro/kepler.hpp"
#include "astro/time.hpp"
#include <cmath>
#include <doctest/doctest.h>

using namespace astro;

TEST_CASE("Kepler equation round-trips") {
    for (double e : {0.0, 0.0167, 0.2056, 0.6, 0.95}) {
        for (double M = -3.0; M <= 3.0; M += 0.25) {
            double E = solveKepler(M, e);
            CHECK(E - e * std::sin(E) == doctest::Approx(M).epsilon(1e-12));
        }
    }
}

TEST_CASE("Julian date conversions") {
    CHECK(julianDate({2000, 1, 1, 12, 0, 0}) == doctest::Approx(2451545.0));
    CHECK(julianDate({2025, 1, 1, 0, 0, 0}) == doctest::Approx(2460676.5));
    CHECK(julianDate({1957, 10, 4, 19, 26, 24}) == doctest::Approx(2436116.31));
    CalendarDate c = calendarDate(2460676.5);
    CHECK(c.year == 2025);
    CHECK(c.month == 1);
    CHECK(c.day == 1);
    CHECK(c.hour == 0);
}

TEST_CASE("Circular orbit has constant radius and correct period") {
    OrbitElements el;
    el.a = 1000;
    el.L = 0;
    el.LRate = 360.0 * 36525.0 / 10.0; // 10-day period
    CHECK(el.periodDays() == doctest::Approx(10.0));
    for (double d = 0; d < 10; d += 0.7)
        CHECK(glm::length(orbitPosition(el, kJ2000 + d)) == doctest::Approx(1000.0));
    glm::dvec3 p0 = orbitPosition(el, kJ2000), p1 = orbitPosition(el, kJ2000 + 10.0);
    CHECK(glm::length(p0 - p1) == doctest::Approx(0.0).epsilon(1e-6));
}
