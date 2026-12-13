#pragma once
#include "astro/catalog.hpp"
#include "render/camera.hpp"
#include "render/gl_util.hpp"
#include "render/mesh.hpp"
#include "render/shader.hpp"
#include "render/texture.hpp"
#include "sim/trails.hpp"
#include <glm/glm.hpp>
#include <vector>

namespace render {

struct RenderSettings {
    float exposure = 1.0f;
    float bloomStrength = 0.8f;
    float bloomThreshold = 1.0f;
    float skyBrightness = 0.35f;
    float sunGain = 6.0f;
    float sunIntensity = 1.6f;
    float ambient = 0.025f;
    bool sky = true;
    bool markers = true;
    int msaa = 4;
};

// Per-frame scene description in display units.
struct SceneFrame {
    std::vector<glm::dvec3> pos;      // display positions
    std::vector<double> radius;       // display radii
    std::vector<glm::dmat3> orient;   // body-fixed -> world
    std::vector<bool> visible;
    std::vector<int> ringBodies;
    int sun = 0;
};

class Renderer {
public:
    bool init(const astro::Catalog& cat);
    void resize(int w, int h, int msaa);
    // Rebuild trail vertex data (blend = transition progress, jd = now).
    void uploadTrails(const sim::TrailSystem& trails, const SceneFrame& scene, double blend, double jd,
                      int center, int fromCenter);
    void render(const SceneFrame& scene, const Camera& cam, const RenderSettings& rs, const sim::TrailSettings& ts,
                double jd);
    void reloadShaders();

    // Project a display-space point to window pixels. Returns false if behind the camera.
    bool project(const glm::dvec3& p, const Camera& cam, glm::vec2& out) const;
    double pixelsPerUnitAt(double distance, const Camera& cam) const;
    int width() const { return w_; }
    int height() const { return h_; }
    size_t trailVertexCount() const { return trailVerts_; }
    int texturesLoaded() const { return texturesLoaded_; }

private:
    void drawFullscreen();
    void bloom(const RenderSettings& rs);

    const astro::Catalog* cat_ = nullptr;
    int w_ = 0, h_ = 0, msaa_ = 0;
    Shader planet_, ring_, trail_, marker_, sky_, bright_, blur_, composite_;
    Mesh sphere_, annulus_;
    GLVertexArray emptyVao_;
    std::vector<Texture> day_, night_, clouds_, rings_;
    Texture skyTex_;
    RenderTarget sceneMS_, scene_, bloomA_[3], bloomB_[3];

    GLVertexArray trailVao_;
    GLBuffer trailVbo_;
    std::vector<GLint> trailFirst_;
    std::vector<GLsizei> trailCount_;
    std::vector<glm::vec4> trailColors_;
    size_t trailVerts_ = 0, trailCapacity_ = 0;
    double trailEpoch_ = 0;

    GLVertexArray markerVao_;
    GLBuffer markerVbo_;
    int texturesLoaded_ = 0;
};

} // namespace render
