#include "render/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace render {

namespace {
struct TrailVertex { float pos[3]; float t; float invDur; float body; };
struct MarkerVertex { float posSize[4]; float color[4]; };

// Trail-format vertex array (also used for the polar axes, which reuse the trail shader).
void setupTrailVao(GLVertexArray& vao, GLBuffer& vbo) {
    vao.create();
    vbo.create();
    glVertexArrayVertexBuffer(vao.id, 0, vbo.id, 0, sizeof(TrailVertex));
    for (GLuint a = 0; a < 4; ++a) glEnableVertexArrayAttrib(vao.id, a);
    glVertexArrayAttribFormat(vao.id, 0, 3, GL_FLOAT, GL_FALSE, offsetof(TrailVertex, pos));
    glVertexArrayAttribFormat(vao.id, 1, 1, GL_FLOAT, GL_FALSE, offsetof(TrailVertex, t));
    glVertexArrayAttribFormat(vao.id, 2, 1, GL_FLOAT, GL_FALSE, offsetof(TrailVertex, invDur));
    glVertexArrayAttribFormat(vao.id, 3, 1, GL_FLOAT, GL_FALSE, offsetof(TrailVertex, body));
    for (GLuint a = 0; a < 4; ++a) glVertexArrayAttribBinding(vao.id, a, 0);
}

// Color slots in the trail palette used by the polar axes.
constexpr int kAxisNorth = 62, kAxisSouth = 63;
} // namespace

bool Renderer::init(const astro::Catalog& cat) {
    cat_ = &cat;
    reloadShaders();
    Mesh::uvSphere(sphere_, 128, 64);
    Mesh::annulus(annulus_, 256);
    emptyVao_.create();

    int n = cat.size();
    day_.clear();
    night_.clear();
    clouds_.clear();
    rings_.clear();
    day_.resize(size_t(n));
    night_.resize(size_t(n));
    clouds_.resize(size_t(n));
    rings_.resize(size_t(n));
    for (int i = 0; i < n; ++i) {
        const astro::Body& b = cat[i];
        if (day_[size_t(i)].load(b.texture, true)) ++texturesLoaded_;
        if (b.name == "Earth") {
            night_[size_t(i)].load("2k_earth_nightmap.jpg", true);
            clouds_[size_t(i)].load("2k_earth_clouds.jpg", false);
        }
        if (!b.ringTexture.empty()) rings_[size_t(i)].load(b.ringTexture, true, true);
    }
    skyTex_.load("2k_stars_milky_way.jpg", true);

    setupTrailVao(trailVao_, trailVbo_);
    setupTrailVao(axisVao_, axisVbo_);
    glNamedBufferData(axisVbo_.id, GLsizeiptr(sizeof(TrailVertex) * 4 * 64), nullptr, GL_DYNAMIC_DRAW);

    markerVao_.create();
    markerVbo_.create();
    glNamedBufferData(markerVbo_.id, GLsizeiptr(sizeof(MarkerVertex) * 64), nullptr, GL_DYNAMIC_DRAW);
    glVertexArrayVertexBuffer(markerVao_.id, 0, markerVbo_.id, 0, sizeof(MarkerVertex));
    glEnableVertexArrayAttrib(markerVao_.id, 0);
    glEnableVertexArrayAttrib(markerVao_.id, 1);
    glVertexArrayAttribFormat(markerVao_.id, 0, 4, GL_FLOAT, GL_FALSE, offsetof(MarkerVertex, posSize));
    glVertexArrayAttribFormat(markerVao_.id, 1, 4, GL_FLOAT, GL_FALSE, offsetof(MarkerVertex, color));
    glVertexArrayAttribBinding(markerVao_.id, 0, 0);
    glVertexArrayAttribBinding(markerVao_.id, 1, 0);

    trailColors_.assign(64, glm::vec4(1.0f));
    for (int i = 0; i < n; ++i) trailColors_[size_t(i)] = glm::vec4(cat[i].color, cat[i].kind == astro::BodyKind::Moon ? 0.6f : 1.0f);
    trailColors_[kAxisNorth] = glm::vec4(1.0f, 0.32f, 0.25f, 1.0f);
    trailColors_[kAxisSouth] = glm::vec4(0.3f, 0.55f, 1.0f, 1.0f);

    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);   // reversed-Z with [0,1] depth
    return true;
}

void Renderer::reloadShaders() {
    planet_.load("planet.vert", "planet.frag");
    ring_.load("ring.vert", "ring.frag");
    trail_.load("trail.vert", "trail.frag", "trail.geom");
    marker_.load("marker.vert", "marker.frag");
    sky_.load("fullscreen.vert", "sky.frag");
    bright_.load("fullscreen.vert", "bright.frag");
    blur_.load("fullscreen.vert", "blur.frag");
    composite_.load("fullscreen.vert", "composite.frag");
}

void Renderer::resize(int w, int h, int msaa) {
    if (w == w_ && h == h_ && msaa == msaa_) return;
    w_ = w;
    h_ = h;
    msaa_ = msaa;
    if (w <= 0 || h <= 0) return;
    sceneMS_.create(w, h, GL_RGBA16F, std::max(1, msaa), true);
    scene_.create(w, h, GL_RGBA16F, 1, false);
    for (int i = 0; i < 3; ++i) {
        int bw = std::max(1, w >> (i + 1)), bh = std::max(1, h >> (i + 1));
        bloomA_[i].create(bw, bh, GL_R11F_G11F_B10F, 1, false);
        bloomB_[i].create(bw, bh, GL_R11F_G11F_B10F, 1, false);
    }
}

bool Renderer::project(const glm::dvec3& p, const Camera& cam, glm::vec2& out) const {
    glm::vec4 c = cam.projection(float(w_) / float(std::max(1, h_))) * cam.viewRotation() *
                  glm::vec4(glm::vec3(p - cam.eye()), 1.0f);
    if (c.w <= 1e-6f) return false;
    out = glm::vec2((c.x / c.w * 0.5f + 0.5f) * w_, (1.0f - (c.y / c.w * 0.5f + 0.5f)) * h_);
    return true;
}

glm::dvec3 Renderer::rayDir(double mx, double my, const Camera& cam) const {
    glm::dmat4 vp = glm::dmat4(cam.projection(float(w_) / float(std::max(1, h_)))) * glm::dmat4(cam.viewRotation());
    double x = 2.0 * mx / std::max(1, w_) - 1.0, y = 1.0 - 2.0 * my / std::max(1, h_);
    glm::dvec4 p = glm::inverse(vp) * glm::dvec4(x, y, 0.5, 1.0);   // a point in front of the eye
    return glm::normalize(glm::dvec3(p) / p.w);
}

double Renderer::pixelsPerUnitAt(double distance, const Camera& cam) const {
    return (h_ * 0.5) / (std::tan(cam.fovY * 0.5) * std::max(distance, 1e-12));
}

void Renderer::uploadTrails(const sim::TrailSystem& trails, const SceneFrame& scene, double blend, double jd,
                            int center, int fromCenter) {
    trailEpoch_ = std::floor(jd);
    static std::vector<TrailVertex> verts;
    verts.clear();
    trailFirst_.clear();
    trailCount_.clear();
    trailBody_.clear();
    const auto& tr = trails.trails();
    float b = float(blend);
    for (size_t i = 0; i < tr.size(); ++i) {
        const auto& q = tr[i].samples;
        if (q.size() < 1) continue;
        if (int(i) == center && fromCenter < 0) continue;
        GLint first = GLint(verts.size());
        float invDur = float(1.0 / std::max(tr[i].duration, 1e-6));
        for (const sim::TrailSample& s : q) {
            glm::vec3 p = fromCenter >= 0 ? glm::mix(s.from, s.to, b) : s.to;
            verts.push_back({{p.x, p.y, p.z}, float(s.t - trailEpoch_), invDur, float(i)});
        }
        // Head: connect to the body's current position.
        glm::vec3 head(scene.pos[i]);
        verts.push_back({{head.x, head.y, head.z}, float(jd - trailEpoch_), invDur, float(i)});
        GLsizei count = GLsizei(verts.size()) - first;
        if (count >= 2) {
            trailFirst_.push_back(first);
            trailCount_.push_back(count);
            trailBody_.push_back(int(i));
        }
    }
    trailVerts_ = verts.size();
    size_t bytes = verts.size() * sizeof(TrailVertex);
    if (bytes > trailCapacity_) {
        trailCapacity_ = std::max(bytes * 3 / 2, size_t(1 << 20));
        glNamedBufferData(trailVbo_.id, GLsizeiptr(trailCapacity_), nullptr, GL_DYNAMIC_DRAW);
    } else {
        glInvalidateBufferData(trailVbo_.id);
    }
    if (bytes) glNamedBufferSubData(trailVbo_.id, 0, GLsizeiptr(bytes), verts.data());
}

// One line per body through its poles, drawn with the trail shader (depth-tested, so the part inside
// the body is hidden). Fades towards the tips; north half red, south half blue.
void Renderer::drawAxes(const SceneFrame& scene, const Camera& cam, const RenderSettings& rs, const glm::mat4& viewProj) {
    std::vector<TrailVertex> v;
    const glm::dvec3 eye = cam.eye();
    const float tipT = -0.35f;   // "age" at the tips: alpha falls to about half
    for (int i = 0; i < cat_->size() && i < 62; ++i) {
        if (!scene.visible[size_t(i)]) continue;
        double R = scene.radius[size_t(i)];
        double dist = glm::length(scene.pos[size_t(i)] - eye);
        double ppu = pixelsPerUnitAt(dist, cam);
        if (R * ppu < 1.0) continue;
        // At least ~10 px beyond the surface, so axes stay readable on small bodies.
        double half = std::max(R * double(rs.axisLength), R + 10.0 / ppu);
        glm::vec3 c(scene.pos[size_t(i)] - eye);
        // Red half: the spin pole by the right-hand rule (the body turns counter-clockwise seen from it).
        double s = i < int(scene.spin.size()) ? scene.spin[size_t(i)] : 1.0;
        glm::vec3 n(glm::dvec3(scene.orient[size_t(i)][2]) * half * s);
        auto push = [&](glm::vec3 p, float t, int slot) { v.push_back({{p.x, p.y, p.z}, t, 1.0f, float(slot)}); };
        push(c, 0.0f, kAxisNorth);
        push(c + n, tipT, kAxisNorth);
        push(c, 0.0f, kAxisSouth);
        push(c - n, tipT, kAxisSouth);
    }
    if (v.empty()) return;
    glNamedBufferSubData(axisVbo_.id, 0, GLsizeiptr(v.size() * sizeof(TrailVertex)), v.data());
    trail_.use();
    trail_.set("uViewProj", viewProj);
    trail_.set("uOrigin", glm::vec3(0.0f));   // vertices are already camera-relative
    trail_.set("uNow", 0.0f);
    trail_.set("uViewport", glm::vec2(float(w_), float(h_)));
    trail_.set("uWidth", rs.axisWidth);
    trail_.set("uIntensity", 1.3f);
    trail_.setArray("uColors", trailColors_.data(), 64);
    glBindVertexArray(axisVao_.id);
    glDrawArrays(GL_LINES, 0, GLsizei(v.size()));
}

void Renderer::drawFullscreen() {
    glBindVertexArray(emptyVao_.id);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::bloom(const RenderSettings& rs) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    // Bright pass into the half-res target.
    glBindFramebuffer(GL_FRAMEBUFFER, bloomA_[0].fbo);
    glViewport(0, 0, bloomA_[0].width, bloomA_[0].height);
    bright_.use();
    bright_.set("uSrc", 0);
    bright_.set("uThreshold", rs.bloomThreshold);
    glBindTextureUnit(0, scene_.color);
    drawFullscreen();
    for (int lvl = 0; lvl < 3; ++lvl) {
        if (lvl > 0) {
            glBlitNamedFramebuffer(bloomA_[lvl - 1].fbo, bloomA_[lvl].fbo, 0, 0, bloomA_[lvl - 1].width,
                                   bloomA_[lvl - 1].height, 0, 0, bloomA_[lvl].width, bloomA_[lvl].height,
                                   GL_COLOR_BUFFER_BIT, GL_LINEAR);
        }
        glViewport(0, 0, bloomA_[lvl].width, bloomA_[lvl].height);
        blur_.use();
        blur_.set("uSrc", 0);
        for (int pass = 0; pass < 2; ++pass) {
            glBindFramebuffer(GL_FRAMEBUFFER, bloomB_[lvl].fbo);
            blur_.set("uDir", glm::vec2(1.0f / bloomA_[lvl].width, 0.0f));
            glBindTextureUnit(0, bloomA_[lvl].color);
            drawFullscreen();
            glBindFramebuffer(GL_FRAMEBUFFER, bloomA_[lvl].fbo);
            blur_.set("uDir", glm::vec2(0.0f, 1.0f / bloomA_[lvl].height));
            glBindTextureUnit(0, bloomB_[lvl].color);
            drawFullscreen();
        }
    }
}

void Renderer::render(const SceneFrame& scene, const Camera& cam, const RenderSettings& rs,
                      const sim::TrailSettings& ts, double jd) {
    if (w_ <= 0 || h_ <= 0) return;
    const float aspect = float(w_) / float(h_);
    const glm::mat4 view = cam.viewRotation();
    const glm::mat4 proj = cam.projection(aspect);
    const glm::mat4 viewProj = proj * view;
    const glm::dvec3 eye = cam.eye();
    auto rel = [&](const glm::dvec3& p) { return glm::vec3(p - eye); };
    const glm::vec3 sunRel = rel(scene.pos[size_t(scene.sun)]);

    glBindFramebuffer(GL_FRAMEBUFFER, sceneMS_.fbo);
    glViewport(0, 0, w_, h_);
    glDepthMask(GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClearDepth(0.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Sky
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    if (rs.sky) {
        sky_.use();
        sky_.set("uInvViewProj", glm::inverse(viewProj));
        sky_.set("uSky", 0);
        sky_.set("uHasSky", skyTex_.valid() ? 1 : 0);
        sky_.set("uBrightness", rs.skyBrightness);
        if (skyTex_.valid()) skyTex_.bind(0);
        drawFullscreen();
    }

    // Bodies
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    planet_.use();
    planet_.set("uViewProj", viewProj);
    planet_.set("uSunPos", sunRel);
    planet_.set("uSunIntensity", rs.sunIntensity);
    planet_.set("uAmbient", rs.ambient);
    planet_.set("uDay", 0);
    planet_.set("uNight", 1);
    planet_.set("uClouds", 2);
    for (int i = 0; i < cat_->size(); ++i) {
        if (!scene.visible[size_t(i)]) continue;
        const astro::Body& b = (*cat_)[i];
        double dist = glm::length(scene.pos[size_t(i)] - eye);
        if (scene.radius[size_t(i)] * pixelsPerUnitAt(dist, cam) < 0.5) continue;
        planet_.set("uOrient", glm::mat3(scene.orient[size_t(i)]));
        planet_.set("uCenter", rel(scene.pos[size_t(i)]));
        planet_.set("uRadius", float(scene.radius[size_t(i)]));
        planet_.set("uColor", b.color);
        planet_.set("uSeed", float(i) * 0.137f);
        planet_.set("uEmissive", b.kind == astro::BodyKind::Star ? 1 : 0);
        planet_.set("uEmissiveGain", rs.sunGain);
        const Texture& d = day_[size_t(i)];
        planet_.set("uHasDay", d.valid() ? 1 : 0);
        if (d.valid()) d.bind(0);
        planet_.set("uHasNight", night_[size_t(i)].valid() ? 1 : 0);
        if (night_[size_t(i)].valid()) night_[size_t(i)].bind(1);
        planet_.set("uHasClouds", clouds_[size_t(i)].valid() ? 1 : 0);
        if (clouds_[size_t(i)].valid()) clouds_[size_t(i)].bind(2);
        glm::vec3 atmo(0.0f);
        if (b.name == "Earth") atmo = {0.25f, 0.45f, 1.0f};
        else if (b.name == "Venus") atmo = {0.6f, 0.5f, 0.3f};
        else if (b.name == "Titan") atmo = {0.6f, 0.4f, 0.15f};
        else if (b.name == "Mars") atmo = {0.4f, 0.2f, 0.1f};
        else if (b.kind == astro::BodyKind::Planet && b.radiusKm > 20000) atmo = b.color * 0.35f;
        planet_.set("uAtmosphere", atmo);
        sphere_.draw();
    }
    glDisable(GL_CULL_FACE);

    // Rings (premultiplied alpha, no depth write)
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    ring_.use();
    ring_.set("uViewProj", viewProj);
    ring_.set("uSunPos", sunRel);
    ring_.set("uSunIntensity", rs.sunIntensity);
    ring_.set("uRing", 0);
    for (int i : scene.ringBodies) {
        if (!scene.visible[size_t(i)]) continue;
        const astro::Body& b = (*cat_)[i];
        double k = scene.radius[size_t(i)] / b.radiusKm;
        ring_.set("uOrient", glm::mat3(scene.orient[size_t(i)]));
        ring_.set("uCenter", rel(scene.pos[size_t(i)]));
        ring_.set("uInner", float(b.ringInnerKm * k));
        ring_.set("uOuter", float(b.ringOuterKm * k));
        ring_.set("uPlanetRadius", float(scene.radius[size_t(i)]));
        ring_.set("uHasRing", rings_[size_t(i)].valid() ? 1 : 0);
        if (rings_[size_t(i)].valid()) rings_[size_t(i)].bind(0);
        annulus_.draw();
    }

    // Trails: max blending so overlapping laps don't saturate into a blob.
    glBlendFunc(GL_ONE, GL_ONE);
    glBlendEquation(GL_MAX);
    if (ts.show && !trailCount_.empty()) {
        trail_.use();
        trail_.set("uViewProj", viewProj);
        trail_.set("uOrigin", glm::vec3(eye));
        trail_.set("uNow", float(jd - trailEpoch_));
        trail_.set("uViewport", glm::vec2(float(w_), float(h_)));
        trail_.set("uWidth", ts.width);
        trail_.set("uIntensity", ts.intensity);
        trail_.setArray("uColors", trailColors_.data(), 64);
        glBindVertexArray(trailVao_.id);
        // First-person: leave out the trail of the body underfoot (it would rise out of the ground).
        std::vector<GLint> first;
        std::vector<GLsizei> count;
        for (size_t k = 0; k < trailBody_.size(); ++k) {
            if (trailBody_[k] == scene.observer) continue;
            first.push_back(trailFirst_[k]);
            count.push_back(trailCount_[k]);
        }
        if (!first.empty()) glMultiDrawArrays(GL_LINE_STRIP, first.data(), count.data(), GLsizei(first.size()));
    }

    if (rs.axes) drawAxes(scene, cam, rs, viewProj);

    glBlendEquation(GL_FUNC_ADD);

    // Markers keep sub-pixel bodies visible.
    if (rs.markers) {
        std::vector<MarkerVertex> mv;
        for (int i = 0; i < cat_->size(); ++i) {
            if (!scene.visible[size_t(i)]) continue;
            double dist = glm::length(scene.pos[size_t(i)] - eye);
            double px = scene.radius[size_t(i)] * pixelsPerUnitAt(dist, cam);
            if (px > 3.0) continue;
            glm::vec3 p = rel(scene.pos[size_t(i)]);
            glm::vec3 c = (*cat_)[i].color;
            float size = (*cat_)[i].kind == astro::BodyKind::Moon ? 5.0f : 8.0f;
            mv.push_back({{p.x, p.y, p.z, size}, {c.r * 1.5f, c.g * 1.5f, c.b * 1.5f, 1.0f}});
        }
        if (!mv.empty()) {
            glNamedBufferSubData(markerVbo_.id, 0, GLsizeiptr(mv.size() * sizeof(MarkerVertex)), mv.data());
            glEnable(GL_PROGRAM_POINT_SIZE);
            marker_.use();
            marker_.set("uViewProj", viewProj);
            glBindVertexArray(markerVao_.id);
            glDrawArrays(GL_POINTS, 0, GLsizei(mv.size()));
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);

    // Resolve MSAA, bloom, tonemap to the default framebuffer.
    glBlitNamedFramebuffer(sceneMS_.fbo, scene_.fbo, 0, 0, w_, h_, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    bloom(rs);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    composite_.use();
    composite_.set("uScene", 0);
    composite_.set("uBloom0", 1);
    composite_.set("uBloom1", 2);
    composite_.set("uBloom2", 3);
    composite_.set("uBloomStrength", rs.bloomStrength);
    composite_.set("uExposure", rs.exposure);
    glBindTextureUnit(0, scene_.color);
    glBindTextureUnit(1, bloomA_[0].color);
    glBindTextureUnit(2, bloomA_[1].color);
    glBindTextureUnit(3, bloomA_[2].color);
    drawFullscreen();
}

} // namespace render
