#include "astro/catalog.hpp"
#include <stdexcept>

namespace astro {

int Catalog::find(const std::string& name) const {
    for (int i = 0; i < size(); ++i)
        if (bodies_[size_t(i)].name == name) return i;
    return -1;
}

int Catalog::systemRoot(int i) const {
    return bodies_[size_t(i)].kind == BodyKind::Moon ? bodies_[size_t(i)].parent : i;
}

void Catalog::add(Body b) {
    if (b.parent >= int(bodies_.size())) throw std::logic_error("parent must precede child: " + b.name);
    bodies_.push_back(std::move(b));
}

void Catalog::finalize() {
    refFrames_.clear();
    baryChild_.assign(bodies_.size(), -1);
    for (size_t i = 0; i < bodies_.size(); ++i) {
        const Body& b = bodies_[i];
        refFrames_.push_back(b.eclipticRef ? glm::dmat3(1.0) : poleFrameToEcliptic(b.refPoleRA, b.refPoleDec));
        if (b.baryFraction > 0 && b.parent >= 0) baryChild_[size_t(b.parent)] = int(i);
    }
}

namespace {

Body planet(const char* name, double radius, glm::vec3 color, const char* tex, OrbitElements el,
            RotationModel rot, char key) {
    Body b;
    b.name = name;
    b.kind = BodyKind::Planet;
    b.parent = 0;
    b.radiusKm = radius;
    b.color = color;
    b.texture = tex;
    b.orbit = el;
    b.rotation = rot;
    b.hotkey = key;
    return b;
}

// Mean elements fitted to JPL Horizons vectors over 2000-2030 (epoch J2000; angles in
// degrees, rates in degrees per Julian century), referred to the plane whose pole is
// (poleRA, poleDec). Poles are chosen so every moon moves prograde in its plane.
OrbitElements fitted(double a, double e, double i, double L, double LRate, double varpi,
                     double varpiRate, double node, double nodeRate) {
    OrbitElements el;
    el.a = a;
    el.e = e;
    el.i = i;
    el.L = L;
    el.LRate = LRate;
    el.varpi = varpi;
    el.varpiRate = varpiRate;
    el.node = node;
    el.nodeRate = nodeRate;
    return el;
}

Body moon(const char* name, int parent, double radius, glm::vec3 color, const char* tex,
          double poleRA, double poleDec, OrbitElements el) {
    Body b;
    b.name = name;
    b.kind = BodyKind::Moon;
    b.parent = parent;
    b.radiusKm = radius;
    b.color = color;
    b.texture = tex;
    b.orbit = el;
    b.eclipticRef = false;
    b.refPoleRA = poleRA;
    b.refPoleDec = poleDec;
    b.rotation.tidallyLocked = true;
    b.rotation.poleRA = poleRA;
    b.rotation.poleDec = poleDec;
    return b;
}

Catalog build() {
    Catalog c;

    // ---- Sun ---------------------------------------------------------------
    Body sun;
    sun.name = "Sun";
    sun.kind = BodyKind::Star;
    sun.radiusKm = 695700;
    sun.color = {1.0f, 0.85f, 0.4f};
    sun.texture = "2k_sun.jpg";
    sun.rotation = {286.13, 0, 63.87, 0, 84.176, 14.1844000, false};
    sun.hotkey = '0';
    c.add(sun);

    // ---- Planets: JPL "Approximate Positions of the Planets", Table 1 (1800-2050) ----
    // IAU WGCCRE 2015 rotation models (secular terms only).
    c.add(planet("Mercury", 2439.7, {0.6f, 0.58f, 0.55f}, "2k_mercury.jpg",
                 planetElements(0.38709927, 0.00000037, 0.20563593, 0.00001906, 7.00497902, -0.00594749,
                                252.25032350, 149472.67411175, 77.45779628, 0.16047689, 48.33076593, -0.12534081),
                 {281.0103, -0.0328, 61.4155, -0.0049, 329.5988, 6.1385108, false}, '1'));
    c.add(planet("Venus", 6051.8, {0.95f, 0.85f, 0.6f}, "2k_venus_atmosphere.jpg",
                 planetElements(0.72333566, 0.00000390, 0.00677672, -0.00004107, 3.39467605, -0.00078890,
                                181.97909950, 58517.81538729, 131.60246718, 0.00268329, 76.67984255, -0.27769418),
                 {272.76, 0, 67.16, 0, 160.20, -1.4813688, false}, '2'));
    // Tabulated orbit is the Earth-Moon barycenter; the Moon's baryFraction moves Earth off it.
    c.add(planet("Earth", 6371.0, {0.3f, 0.5f, 1.0f}, "2k_earth_daymap.jpg",
                 planetElements(1.00000261, 0.00000562, 0.01671123, -0.00004392, -0.00001531, -0.01294668,
                                100.46457166, 35999.37244981, 102.93768193, 0.32327364, 0.0, 0.0),
                 {0.00, -0.641, 90.00, -0.557, 190.147, 360.9856235, false}, '3'));
    c.add(planet("Mars", 3389.5, {0.9f, 0.45f, 0.25f}, "2k_mars.jpg",
                 planetElements(1.52371034, 0.00001847, 0.09339410, 0.00007882, 1.84969142, -0.00813131,
                                -4.55343205, 19140.30268499, -23.94362959, 0.44441088, 49.55953891, -0.29257343),
                 {317.68143, -0.1061, 52.88650, -0.0609, 176.630, 350.89198226, false}, '4'));
    c.add(planet("Jupiter", 69911, {0.85f, 0.75f, 0.6f}, "2k_jupiter.jpg",
                 planetElements(5.20288700, -0.00011607, 0.04838624, -0.00013253, 1.30439695, -0.00183714,
                                34.39644051, 3034.74612775, 14.72847983, 0.21252668, 100.47390909, 0.20469106),
                 {268.056595, -0.006499, 64.495303, 0.002413, 284.95, 870.5360000, false}, '5'));
    {
        Body s = planet("Saturn", 58232, {0.9f, 0.8f, 0.55f}, "2k_saturn.jpg",
                        planetElements(9.53667594, -0.00125060, 0.05386179, -0.00050991, 2.48599187, 0.00193609,
                                       49.95424423, 1222.49362201, 92.59887831, -0.41897216, 113.66242448, -0.28867794),
                        {40.589, -0.036, 83.537, -0.004, 38.90, 810.7939024, false}, '6');
        s.ringInnerKm = 74500;
        s.ringOuterKm = 140220;
        s.ringTexture = "2k_saturn_ring_alpha.png";
        c.add(s);
    }
    c.add(planet("Uranus", 25362, {0.6f, 0.85f, 0.9f}, "2k_uranus.jpg",
                 planetElements(19.18916464, -0.00196176, 0.04725744, -0.00004397, 0.77263783, -0.00242939,
                                313.23810451, 428.48202785, 170.95427630, 0.40805281, 74.01692503, 0.04240589),
                 {257.311, 0, -15.175, 0, 203.81, -501.1600928, false}, '7'));
    c.add(planet("Neptune", 24622, {0.35f, 0.5f, 1.0f}, "2k_neptune.jpg",
                 planetElements(30.06992276, 0.00026291, 0.00859048, 0.00005105, 1.77004347, 0.00035372,
                                -55.12002969, 218.45945325, 44.96476227, -0.32241464, 131.78422574, -0.00508664),
                 {299.36, 0, 43.46, 0, 249.978, 541.1397757, false}, '8'));
    {
        // Tabulated orbit is the Pluto-Charon barycenter.
        Body p = planet("Pluto", 1188.3, {0.85f, 0.75f, 0.65f}, "pluto.jpg",
                        planetElements(39.48211675, -0.00031596, 0.24882730, 0.00005170, 17.14001206, 0.00004818,
                                       238.92903833, 145.20780515, 224.06891629, -0.04062942, 110.30393684, -0.01183482),
                        {132.993, 0, -6.163, 0, 302.695, 56.3625225, false}, '9');
        p.kind = BodyKind::DwarfPlanet;
        c.add(p);
    }

    // ---- Moons ------------------------------------------------------------------
    const int earth = c.find("Earth"), mars = c.find("Mars"), jup = c.find("Jupiter"),
              sat = c.find("Saturn"), ura = c.find("Uranus"), nep = c.find("Neptune"), plu = c.find("Pluto");
    {
        Body m;
        m.name = "Moon";
        m.kind = BodyKind::Moon;
        m.parent = earth;
        m.radiusKm = 1737.4;
        m.color = {0.75f, 0.75f, 0.72f};
        m.texture = "2k_moon.jpg";
        // Mean elements for reference; positions come from the truncated lunar series.
        m.orbit = satelliteElements(384400, 0.0554, 318.15, 135.27, 5.16, 125.08, 27.321661, 5.997, 18.600);
        m.eclipticRef = true;
        m.lunarSeries = true;
        m.baryFraction = 1.0 / (1.0 + 81.30057);
        m.rotation = {269.9949, 0.0031, 66.5392, 0.0130, 38.3213, 13.17635815, true};
        m.hotkey = 'm';
        c.add(m);
    }
    const glm::vec3 rock{0.6f, 0.55f, 0.5f};
    c.add(moon("Phobos", mars, 11.1, rock, "", 317.700, 52.900,
               fitted(9375, 0.0151, 1.0730, 214.9771, 41231058.5010, 25.3686, 15895.0616, 169.3317, -15916.7227)));
    c.add(moon("Deimos", mars, 6.2, rock, "", 316.600, 53.500,
               fitted(23458, 0.0000, 1.7791, 259.5947, 10415537.9949, 0.0000, 0.0000, 56.0638, -669.3212)));
    c.add(moon("Io", jup, 1821.6, {0.95f, 0.85f, 0.35f}, "io.jpg", 268.100, 64.500,
               fitted(421766, 0.0041, 0.0390, 19.9076, 7432434.2073, 49.3790, -27010.5046, 0.0000, 0.0000)));
    c.add(moon("Europa", jup, 1560.8, {0.85f, 0.8f, 0.7f}, "europa.jpg", 268.100, 64.500,
               fitted(671060, 0.0092, 0.4720, 214.4628, 3702711.8214, 229.4178, -27010.7270, 181.4133, -1173.1875)));
    c.add(moon("Ganymede", jup, 2631.2, {0.65f, 0.6f, 0.55f}, "ganymede.jpg", 268.200, 64.600,
               fitted(1070430, 0.0019, 0.2217, 221.6521, 1837850.6110, 285.7930, 207.4530, 35.6561, -180.7754)));
    c.add(moon("Callisto", jup, 2410.3, {0.45f, 0.4f, 0.35f}, "callisto.jpg", 268.700, 64.800,
               fitted(1882751, 0.0073, 0.2262, 80.3856, 787883.4302, 354.2303, 65.6668, 299.4732, -69.7621)));
    c.add(moon("Rhea", sat, 763.8, {0.8f, 0.8f, 0.8f}, "", 40.600, 83.500,
               fitted(527068, 0.0000, 0.3467, 52.1674, 2910678.9185, 0.0000, 0.0000, 338.7865, -920.2963)));
    c.add(moon("Titan", sat, 2574.7, {0.9f, 0.65f, 0.3f}, "titan.jpg", 36.400, 84.000,
               fitted(1221876, 0.0287, 0.3454, 11.7166, 824624.1111, 208.1247, 52.0114, 22.1497, -39.7529)));
    c.add(moon("Iapetus", sat, 734.5, {0.7f, 0.65f, 0.6f}, "", 288.700, 78.900,
               fitted(3560916, 0.0283, 7.5914, 200.1938, 165748.8843, 351.6501, 9.0249, 74.6247, -10.4515)));
    c.add(moon("Titania", ura, 788.4, {0.7f, 0.68f, 0.66f}, "", 77.311, 15.175,
               fitted(436282, 0.0018, 0.0693, 281.5696, 1510360.3700, 225.8046, 136.3602, 343.4798, 50.2332)));
    c.add(moon("Oberon", ura, 761.4, {0.65f, 0.6f, 0.58f}, "", 77.311, 15.175,
               fitted(583450, 0.0000, 0.1970, 352.5676, 976659.4972, 0.0000, 0.0000, 39.1353, -59.8485)));
    c.add(moon("Triton", nep, 1353.4, {0.85f, 0.8f, 0.8f}, "triton.jpg", 119.360, -43.460,
               fitted(354759, 0.0000, 23.7029, 60.7286, 2237421.4449, 0.0000, 0.0000, 182.1321, -52.3849)));
    {
        Body ch = moon("Charon", plu, 606.0, {0.6f, 0.58f, 0.55f}, "", 132.993, -6.163,
                       fitted(19596, 0.0000, 0.0827, 304.1200, 2058641.4310, 0.0000, 0.0000, 9.3541, 6.8335));
        ch.baryFraction = 1.586e21 / (1.303e22 + 1.586e21);
        c.add(ch);
    }

    // Masses (kg, IAU/JPL values) and short descriptions for the info panel.
    struct Fact { const char* name; double mass; const char* text; };
    static const Fact kFacts[] = {
        {"Sun", 1.98847e30, "G2V main-sequence star; holds 99.86% of the solar system's mass."},
        {"Mercury", 3.3011e23, "Smallest planet, closest to the Sun; 3:2 spin-orbit resonance."},
        {"Venus", 4.8675e24, "Hottest planet under a thick CO2 atmosphere; rotates retrograde."},
        {"Earth", 5.9722e24, "Our home; its tabulated orbit is the Earth-Moon barycenter."},
        {"Mars", 6.4171e23, "Cold desert world with the largest volcano, Olympus Mons."},
        {"Jupiter", 1.89819e27, "Largest planet; gas giant with the Great Red Spot."},
        {"Saturn", 5.6834e26, "Gas giant with the most prominent ring system; less dense than water."},
        {"Uranus", 8.6810e25, "Ice giant tipped on its side (obliquity about 98 deg)."},
        {"Neptune", 1.02413e26, "Outermost planet; ice giant with the fastest winds measured."},
        {"Pluto", 1.303e22, "Dwarf planet in the Kuiper belt; 2:3 resonance with Neptune."},
        {"Moon", 7.342e22, "Earth's only natural satellite; tidally locked, slowly receding."},
        {"Phobos", 1.0659e16, "Mars' larger moon; orbits faster than Mars rotates and is spiralling inward."},
        {"Deimos", 1.4762e15, "Mars' small outer moon."},
        {"Io", 8.931938e22, "Most volcanically active body known; tidally heated by Jupiter."},
        {"Europa", 4.799844e22, "Ice shell over a global subsurface ocean."},
        {"Ganymede", 1.4819e23, "Largest moon in the solar system; has its own magnetic field."},
        {"Callisto", 1.075938e23, "Heavily cratered, ancient surface; outermost Galilean moon."},
        {"Rhea", 2.306e21, "Saturn's second-largest moon; icy and heavily cratered."},
        {"Titan", 1.3452e23, "Thick nitrogen atmosphere and methane lakes; larger than Mercury."},
        {"Iapetus", 1.8056e21, "Two-toned moon with an equatorial ridge; inclined distant orbit."},
        {"Titania", 3.400e21, "Largest moon of Uranus."},
        {"Oberon", 3.076e21, "Outermost major moon of Uranus."},
        {"Triton", 2.139e22, "Retrograde orbit suggests a captured Kuiper-belt object; nitrogen geysers."},
        {"Charon", 1.586e21, "So massive relative to Pluto that they orbit a point between them."},
    };
    for (const Fact& f : kFacts) {
        int i = c.find(f.name);
        if (i >= 0) {
            c.setFacts(i, f.mass, f.text);
        }
    }

    c.finalize();
    return c;
}

} // namespace

const Catalog& Catalog::solarSystem() {
    static const Catalog c = build();
    return c;
}

} // namespace astro
