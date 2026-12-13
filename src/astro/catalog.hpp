#pragma once
#include "astro/kepler.hpp"
#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace astro {

enum class BodyKind { Star, Planet, DwarfPlanet, Moon };

// IAU WGCCRE-style rotation model (pole and prime meridian, linear terms only).
struct RotationModel {
    double poleRA = 0, poleRARate = 0;    // deg, deg/century
    double poleDec = 90, poleDecRate = 0; // deg, deg/century
    double W0 = 0, Wdot = 0;              // deg, deg/day
    bool tidallyLocked = false;           // keep prime meridian facing the parent
};

struct Body {
    std::string name;
    BodyKind kind = BodyKind::Planet;
    int parent = -1;              // index into catalog, -1 for the Sun
    double radiusKm = 0;
    double massKg = 0;
    std::string description;      // one-line summary for the info panel
    glm::vec3 color{1.0f};
    std::string texture;          // file name under assets/textures (may be missing)
    OrbitElements orbit;          // relative to parent, in the reference plane below
    bool eclipticRef = true;      // false: orbit plane referred to pole (refPoleRA, refPoleDec)
    double refPoleRA = 0, refPoleDec = 90;
    // Fraction of the parent's tabulated position that is really a barycenter
    // with this body: parent = bary - baryFraction * (this - parent).
    double baryFraction = 0;
    bool lunarSeries = false;     // use the truncated Meeus lunar theory instead of `orbit`
    RotationModel rotation;
    double ringInnerKm = 0, ringOuterKm = 0;
    std::string ringTexture;
    char hotkey = 0;
};

class Catalog {
public:
    static const Catalog& solarSystem();

    const std::vector<Body>& bodies() const { return bodies_; }
    const Body& operator[](int i) const { return bodies_[size_t(i)]; }
    int size() const { return int(bodies_.size()); }
    int find(const std::string& name) const;

    // Rotation into the ecliptic for each body's orbit reference plane.
    const glm::dmat3& refFrame(int i) const { return refFrames_[size_t(i)]; }
    // Child that displaces this body around a shared barycenter (or -1).
    int baryChild(int i) const { return baryChild_[size_t(i)]; }
    // System root: the body itself for Sun/planets/dwarfs, the parent for moons.
    int systemRoot(int i) const;

    void add(Body b);   // parents must be added before children
    void setFacts(int i, double massKg, const std::string& text) {
        bodies_[size_t(i)].massKg = massKg;
        bodies_[size_t(i)].description = text;
    }
    void finalize();

private:
    std::vector<Body> bodies_;
    std::vector<glm::dmat3> refFrames_;
    std::vector<int> baryChild_;
};

} // namespace astro
