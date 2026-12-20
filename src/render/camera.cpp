#include "render/camera.hpp"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace render {

void Camera::update(double dt) {
    double k = 1.0 - std::exp(-dt * 12.0);
    smoothTarget += (target - smoothTarget) * k;
    smoothDistance = std::exp(std::log(smoothDistance) + (std::log(distance) - std::log(smoothDistance)) * k);
}

glm::dvec3 Camera::eye() const {
    if (firstPerson) return fpEye;
    glm::dvec3 dir(std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch));
    return smoothTarget + dir * smoothDistance;
}

glm::mat4 Camera::viewRotation() const {
    if (firstPerson) return glm::mat4(glm::lookAt(glm::dvec3(0.0), fpForward, fpUp));
    glm::dvec3 e = eye();
    glm::dmat4 v = glm::lookAt(glm::dvec3(0.0), smoothTarget - e, glm::dvec3(0, 0, 1));
    return glm::mat4(v);
}

glm::mat4 Camera::projection(float aspect) const {
    float f = 1.0f / std::tan(float(fovY) * 0.5f);
    float n = firstPerson ? float(fpNear) : float(std::max(nearPlane, smoothDistance * 1e-4));
    glm::mat4 p(0.0f);
    p[0][0] = f / aspect;
    p[1][1] = f;
    p[2][3] = -1.0f;
    p[3][2] = n;   // depth = n / -z_view: 1 at the near plane, 0 at infinity
    return p;
}

void Camera::orbit(double dx, double dy) {
    yaw -= dx * 0.005;
    pitch = std::clamp(pitch + dy * 0.005, -1.55, 1.55);
}

void Camera::zoom(double steps) {
    distance = std::clamp(distance * std::pow(0.88, steps), 1e-3, 5e4);
}

} // namespace render
