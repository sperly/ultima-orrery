#pragma once
#include <glm/glm.hpp>

namespace render {

// Orbit camera around a target point, z-up (ecliptic north). Reversed-Z infinite projection.
struct Camera {
    glm::dvec3 target{0.0};      // display-space point the camera orbits
    glm::dvec3 panOffset{0.0};   // offset added to the followed body's position
    double yaw = -1.2, pitch = 0.5, distance = 40.0;
    double fovY = 0.8;           // radians
    double nearPlane = 1e-4;

    // Smoothed values actually used for rendering.
    glm::dvec3 smoothTarget{0.0};
    double smoothDistance = 40.0;

    // First-person override: eye, view direction and near plane set directly (surface view).
    bool firstPerson = false;
    glm::dvec3 fpEye{0.0}, fpForward{1, 0, 0}, fpUp{0, 0, 1};
    double fpNear = 1e-6;

    void update(double dt);
    glm::dvec3 eye() const;
    glm::mat4 viewRotation() const;              // view matrix with the eye at the origin
    glm::mat4 projection(float aspect) const;    // reversed-Z, infinite far
    void orbit(double dx, double dy);
    void zoom(double steps);
};

} // namespace render
