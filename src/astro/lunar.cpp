#include "astro/lunar.hpp"
#include "astro/kepler.hpp"
#include <cmath>

namespace astro {

namespace {
struct LrTerm { signed char D, M, Mp, F; double l; double r; };  // l: 1e-6 deg, r: 1e-3 km
struct BTerm { signed char D, M, Mp, F; double b; };              // b: 1e-6 deg

constexpr LrTerm kLr[] = {
    {0, 0, 1, 0, 6288774, -20905355}, {2, 0, -1, 0, 1274027, -3699111}, {2, 0, 0, 0, 658314, -2955968},
    {0, 0, 2, 0, 213618, -569925},    {0, 1, 0, 0, -185116, 48888},     {0, 0, 0, 2, -114332, -3149},
    {2, 0, -2, 0, 58793, 246158},     {2, -1, -1, 0, 57066, -152138},   {2, 0, 1, 0, 53322, -170733},
    {2, -1, 0, 0, 45758, -204586},    {0, 1, -1, 0, -40923, -129620},   {1, 0, 0, 0, -34720, 108743},
    {0, 1, 1, 0, -30383, 104755},     {2, 0, 0, -2, 15327, 10321},      {0, 0, 1, 2, -12528, 0},
    {0, 0, 1, -2, 10980, 79661},      {4, 0, -1, 0, 10675, -34782},     {0, 0, 3, 0, 10034, -23210},
    {4, 0, -2, 0, 8548, -21636},      {2, 1, -1, 0, -7888, 24208},      {2, 1, 0, 0, -6766, 30824},
    {1, 0, -1, 0, -5163, -8379},      {1, 1, 0, 0, 4987, -16675},       {2, -1, 1, 0, 4036, -12831},
};
constexpr BTerm kB[] = {
    {0, 0, 0, 1, 5128122}, {0, 0, 1, 1, 280602}, {0, 0, 1, -1, 277693}, {2, 0, 0, -1, 173237},
    {2, 0, -1, 1, 55413},  {2, 0, -1, -1, 46271}, {2, 0, 0, 1, 32573},  {0, 0, 2, 1, 17198},
    {2, 0, 1, -1, 9266},   {0, 0, 2, -1, 8822},   {2, -1, 0, -1, 8216}, {2, 0, -2, -1, 4324},
};
} // namespace

glm::dvec3 lunarPosition(double jd) {
    double T = (jd - 2451545.0) / 36525.0;
    double Lp = 218.3164477 + 481267.88123421 * T;
    double D = (297.8501921 + 445267.1114034 * T) * kDeg;
    double M = (357.5291092 + 35999.0502909 * T) * kDeg;
    double Mp = (134.9633964 + 477198.8675055 * T) * kDeg;
    double F = (93.2720950 + 483202.0175233 * T) * kDeg;
    double E = 1.0 - 0.002516 * T;

    double sl = 0, sr = 0, sb = 0;
    for (const LrTerm& t : kLr) {
        double arg = t.D * D + t.M * M + t.Mp * Mp + t.F * F;
        double f = t.M == 0 ? 1.0 : (std::abs(t.M) == 1 ? E : E * E);
        sl += f * t.l * std::sin(arg);
        sr += f * t.r * std::cos(arg);
    }
    for (const BTerm& t : kB) {
        double arg = t.D * D + t.M * M + t.Mp * Mp + t.F * F;
        double f = t.M == 0 ? 1.0 : E;
        sb += f * t.b * std::sin(arg);
    }
    // Longitude is referred to the mean equinox of date; remove general precession to get J2000.
    double lon = (Lp + sl * 1e-6 - 1.3969713 * T) * kDeg;
    double lat = sb * 1e-6 * kDeg;
    double dist = 385000.56 + sr * 1e-3;
    return {dist * std::cos(lat) * std::cos(lon), dist * std::cos(lat) * std::sin(lon), dist * std::sin(lat)};
}

} // namespace astro
