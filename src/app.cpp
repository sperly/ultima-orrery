#include "app.hpp"
#include "astro/time.hpp"
#include "ui/info.hpp"
#include "ui/panels.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <imgui.h>

namespace {
double smoothstep(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * x * (x * (x * 6 - 15) + 10);   // smootherstep
}
} // namespace

bool App::init(GLFWwindow* window, const LaunchOptions& opt) {
    window_ = window;
    opt_ = opt;
    if (!renderer_.init(cat_)) return false;
    st_.clock.jd = 2440587.5 + double(std::time(nullptr)) / 86400.0;
    st_.center = 0;
    st_.follow = 0;
    camera_.distance = camera_.smoothDistance = 55.0;
    if (!opt.center.empty()) {
        int c = cat_.find(opt.center);
        if (c < 0) std::fprintf(stderr, "unknown body '%s'\n", opt.center.c_str());
        else st_.center = st_.follow = c;
    }
    if (!opt.date.empty()) {
        astro::CalendarDate c;
        c.hour = 0;
        if (std::sscanf(opt.date.c_str(), "%d-%d-%d", &c.year, &c.month, &c.day) == 3) st_.clock.jd = astro::julianDate(c);
    }
    if (opt.rate != 0) st_.clock.rate = opt.rate;
    if (!opt.info.empty()) infoBody_ = cat_.find(opt.info);
    if (opt.years > 0) st_.trails.windowYears = opt.years;
    if (!opt.drawIn.empty()) st_.trails.mode = sim::TrailSettings::Mode::DrawIn;
    if (opt.hideUI) st_.showUI = false;
    if (opt.paused || !opt.shot.empty()) st_.clock.paused = opt.paused;
    if (opt.distance > 0) camera_.distance = camera_.smoothDistance = opt.distance;
    if (opt.pitchDeg > -900) camera_.pitch = opt.pitchDeg * 3.14159265358979 / 180.0;
    std::printf("%d of %d body textures loaded\n", renderer_.texturesLoaded(), cat_.size());
    return true;
}

void App::shutdown() { capture_.stop(); }

void App::setCenter(int c) {
    if (c < 0 || c >= cat_.size() || c == st_.center) return;
    if (st_.follow == st_.center) {
        st_.follow = c;
        camera_.panOffset = glm::dvec3(0.0);
    }
    if (st_.smoothTransitions) {
        fromCenter_ = st_.center;
        transitionT_ = 0;
        blend_ = 0;
    } else {
        fromCenter_ = -1;
        blend_ = 1;
    }
    st_.center = c;
}

int App::pickAt(double mx, double my) const {
    // Input is handled before the first scene update: no positions to pick from yet.
    if (scene_.pos.size() != size_t(cat_.size()) || renderer_.width() <= 0) return -1;
    // The mouse is in window coordinates, projection is in framebuffer pixels: they differ on
    // scaled (HiDPI / fractional-scale) monitors.
    const ImVec2 fbScale = ImGui::GetIO().DisplayFramebufferScale;
    mx *= fbScale.x;
    my *= fbScale.y;
    int best = -1;
    double bestD = 1e9;
    for (int i = 0; i < cat_.size(); ++i) {
        glm::vec2 s;
        if (!renderer_.project(scene_.pos[size_t(i)], camera_, s)) continue;
        double dist = glm::length(scene_.pos[size_t(i)] - camera_.eye());
        double rpx = std::max(12.0 * fbScale.y, scene_.radius[size_t(i)] * renderer_.pixelsPerUnitAt(dist, camera_));
        double d = std::hypot(s.x - mx, s.y - my);
        // Prefer the body whose center is closest on screen, so moons beside a big planet stay clickable.
        if (d < rpx && d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void App::handleInput(UiActions& act) {
    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureMouse) {
        if (io.MouseWheel != 0) camera_.zoom(io.MouseWheel);
        if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) camera_.orbit(io.MouseDelta.x, io.MouseDelta.y);
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle) && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
            glm::dvec3 fwd = glm::normalize(camera_.smoothTarget - camera_.eye());
            glm::dvec3 right = glm::normalize(glm::cross(fwd, glm::dvec3(0, 0, 1)));
            glm::dvec3 up = glm::cross(right, fwd);
            camera_.panOffset += (-double(io.MouseDelta.x) * right + double(io.MouseDelta.y) * up) *
                                 camera_.smoothDistance * 0.0015;
        }
        int hover = pickAt(io.MousePos.x, io.MousePos.y);
        // Right click without dragging (dragging orbits the camera): context menu for the body.
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) &&
            io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 25.0f && hover >= 0) {
            ctxBody_ = hover;
            ImGui::OpenPopup("##bodymenu");
        }
        if (hover >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Right) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle) &&
            !ImGui::IsPopupOpen("##bodymenu")) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::SetTooltip("%s%s", cat_[hover].name.c_str(),
                              hover == st_.center ? "  (center)  - right-click for more" : "  - click to center, right-click for more");
        }
        // Click (without dragging) on a body: make it the frame center.
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < 25.0f &&
            hover >= 0) {
            act.setCenter = hover;
            act.setFollow = hover;
        }
        // Double-click: also bring the camera close to it.
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && hover >= 0) {
            act.setCenter = hover;
            act.zoomTo = hover;
        }
    }
    if (!io.WantCaptureKeyboard) {
        for (int k = 0; k <= 9; ++k)
            if (ImGui::IsKeyPressed(ImGuiKey(ImGuiKey_0 + k), false))
                for (int i = 0; i < cat_.size(); ++i)
                    if (cat_[i].hotkey == '0' + k) act.setCenter = i;
        if (ImGui::IsKeyPressed(ImGuiKey_M, false)) act.setCenter = cat_.find("Moon");
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) st_.clock.paused = !st_.clock.paused;
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) st_.clock.rate = -st_.clock.rate;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) st_.clock.rate /= 2;
        if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) st_.clock.rate *= 2;
        if (ImGui::IsKeyPressed(ImGuiKey_T, false)) st_.trails.show = !st_.trails.show;
        if (ImGui::IsKeyPressed(ImGuiKey_L, false)) st_.labels = !st_.labels;
        if (ImGui::IsKeyPressed(ImGuiKey_H, false)) st_.showUI = !st_.showUI;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) act.setFollow = st_.center;
        if (ImGui::IsKeyPressed(ImGuiKey_F12, false)) act.screenshot = true;
        if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) act.toggleRecord = true;
        if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) act.reloadShaders = true;
    }
}

void App::contextMenu(UiActions& act) {
    if (!ImGui::BeginPopup("##bodymenu")) return;
    if (ctxBody_ < 0 || ctxBody_ >= cat_.size()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const astro::Body& b = cat_[ctxBody_];
    ImGui::TextColored(ImVec4(b.color.r * 0.6f + 0.4f, b.color.g * 0.6f + 0.4f, b.color.b * 0.6f + 0.4f, 1), "%s",
                       b.name.c_str());
    ImGui::Separator();
    if (ImGui::MenuItem("Center", "click", false, ctxBody_ != st_.center)) act.setCenter = ctxBody_;
    if (ImGui::MenuItem("Follow", nullptr, st_.follow == ctxBody_)) act.setFollow = ctxBody_;
    if (ImGui::MenuItem("Zoom", "double-click")) act.zoomTo = ctxBody_;
    ImGui::Separator();
    if (ImGui::MenuItem("Info", nullptr, infoBody_ == ctxBody_)) act.showInfo = ctxBody_;
    ImGui::EndPopup();
}

void App::applyActions(const UiActions& act) {
    if (act.setCenter >= 0) setCenter(act.setCenter);
    if (act.setFollow >= -1) {
        st_.follow = act.setFollow;
        camera_.panOffset = glm::dvec3(0.0);
    }
    if (act.zoomTo >= 0 && act.zoomTo < cat_.size()) {
        st_.follow = act.zoomTo;
        camera_.panOffset = glm::dvec3(0.0);
        if (!scene_.radius.empty()) camera_.distance = std::max(scene_.radius[size_t(act.zoomTo)] * 10.0, 0.05);
    }
    if (act.showInfo >= 0) infoBody_ = act.showInfo;
    if (act.clearTrails) trails_.reset();
    if (act.resetScale) st_.scale = sim::ScaleParams{};
    if (act.reloadShaders) renderer_.reloadShaders();
    if (act.jumpJD != 0) {
        st_.clock.jd = act.jumpJD;
        if (st_.trails.mode == sim::TrailSettings::Mode::DrawIn) trails_.reset();
    }
    if (act.toggleRecord) {
        if (capture_.recording()) {
            capture_.stop();
            st_.lastCapture = capture_.output();
            st_.clock.fixedStep = false;
        } else if (capture_.start(renderer_.width(), renderer_.height(), st_.recordFps, st_.recordFfmpeg)) {
            st_.clock.fixedStep = true;
            st_.clock.fixedFps = st_.recordFps;
        }
    }
}

void App::updateScene() {
    const int n = cat_.size();
    eph_.computeAll(st_.clock.jd, helio_);
    sim::ScaleMapper mapper(cat_, st_.scale);
    mapper.mapAll(st_.center, helio_, dispTo_);
    if (fromCenter_ >= 0) mapper.mapAll(fromCenter_, helio_, dispFrom_);

    scene_.pos.resize(size_t(n));
    scene_.radius.resize(size_t(n));
    scene_.orient.resize(size_t(n));
    scene_.visible.assign(size_t(n), true);
    scene_.ringBodies.clear();
    for (int i = 0; i < n; ++i) {
        scene_.pos[size_t(i)] = fromCenter_ >= 0 ? glm::mix(dispFrom_[size_t(i)], dispTo_[size_t(i)], blend_)
                                                 : dispTo_[size_t(i)];
        scene_.radius[size_t(i)] = mapper.displayRadius(i);
        scene_.orient[size_t(i)] = eph_.orientation(i, st_.clock.jd, helio_);
        if (cat_[i].ringOuterKm > 0) scene_.ringBodies.push_back(i);
    }
    scene_.sun = 0;

    sim::FrameSpec frame{st_.center, fromCenter_, blend_};
    auto t0 = std::chrono::steady_clock::now();
    trails_.update(st_.clock.jd, frame, mapper, st_.trails);
    float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    st_.trailMs = st_.trailMs * 0.9f + ms * 0.1f;
    bool dirty = trails_.consumeDirty();
    if (dirty || fromCenter_ >= 0 || st_.clock.jd != lastUploadJD_) {
        renderer_.uploadTrails(trails_, scene_, blend_, st_.clock.jd, st_.center, fromCenter_);
        lastUploadJD_ = st_.clock.jd;
    }
    st_.trailSamples = trails_.sampleCount();
    st_.trailVertices = renderer_.trailVertexCount();
}

void App::drawLabels() {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    std::vector<glm::vec2> screen(size_t(cat_.size()));
    std::vector<bool> onScreen(size_t(cat_.size()), false);
    // Projection gives framebuffer pixels; ImGui draws in window coordinates. They differ on scaled
    // (HiDPI / fractional-scale) monitors, so convert.
    const ImVec2 fbScale = ImGui::GetIO().DisplayFramebufferScale;
    for (int i = 0; i < cat_.size(); ++i) {
        onScreen[size_t(i)] = renderer_.project(scene_.pos[size_t(i)], camera_, screen[size_t(i)]);
        screen[size_t(i)] /= glm::vec2(fbScale.x, fbScale.y);
    }
    for (int i = 0; i < cat_.size(); ++i) {
        if (!onScreen[size_t(i)]) continue;
        const astro::Body& b = cat_[i];
        double dist = glm::length(scene_.pos[size_t(i)] - camera_.eye());
        double rpx = scene_.radius[size_t(i)] * renderer_.pixelsPerUnitAt(dist, camera_) / fbScale.y;
        if (b.kind == astro::BodyKind::Moon && i != st_.follow && i != st_.center) {
            int p = b.parent;
            if (onScreen[size_t(p)] && glm::length(screen[size_t(i)] - screen[size_t(p)]) < 28.0f) continue;
        }
        glm::vec3 c = glm::min(b.color * 0.6f + 0.45f, glm::vec3(1.0f));
        ImU32 col = ImGui::GetColorU32(ImVec4(c.r, c.g, c.b, b.kind == astro::BodyKind::Moon ? 0.75f : 0.95f));
        float off = float(std::min(rpx, 400.0)) * 0.72f + 5.0f;
        ImVec2 at(screen[size_t(i)].x + off, screen[size_t(i)].y - off - 6.0f);
        dl->AddText(ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 160), b.name.c_str());
        dl->AddText(at, col, b.name.c_str());
    }
}

void App::frame(double realDt) {
    fpsAccum_ += float(realDt);
    if (++fpsFrames_ >= 20) {
        st_.fps = fpsFrames_ / std::max(fpsAccum_, 1e-6f);
        fpsAccum_ = 0;
        fpsFrames_ = 0;
    }

    UiActions act;
    handleInput(act);
    contextMenu(act);
    if (st_.showUI) ui::controlPanel(st_, cat_, act, capture_.recording(), capture_.frames());
    if (infoBody_ >= 0 && helio_.size() == size_t(cat_.size()))
        ui::infoPanel(infoBody_, eph_, st_.clock.jd, st_, helio_, act);
    ui::helpOverlay();
    applyActions(act);

    st_.clock.advance(realDt);
    double stepDt = st_.clock.fixedStep ? 1.0 / st_.clock.fixedFps : realDt;
    if (fromCenter_ >= 0) {
        transitionT_ += stepDt;
        blend_ = smoothstep(transitionT_ / st_.transitionSeconds);
        if (transitionT_ >= st_.transitionSeconds) {
            fromCenter_ = -1;
            blend_ = 1.0;
        }
    }

    int fbw = 0, fbh = 0;
    glfwGetFramebufferSize(window_, &fbw, &fbh);
    renderer_.resize(fbw, fbh, st_.render.msaa);
    if (fbw <= 0 || fbh <= 0) return;

    updateScene();

    camera_.target = (st_.follow >= 0 ? scene_.pos[size_t(st_.follow)] : glm::dvec3(0.0)) + camera_.panOffset;
    // While following, track the target exactly (no lag behind fast bodies); smoothing applies to jumps.
    camera_.update(stepDt);
    if (st_.follow >= 0 && glm::length(camera_.target - camera_.smoothTarget) < camera_.smoothDistance * 0.02)
        camera_.smoothTarget = camera_.target;

    renderer_.render(scene_, camera_, st_.render, st_.trails, st_.clock.jd);
    if (st_.labels) drawLabels();

    if (!st_.captureUI) {
        if (act.screenshot) st_.lastCapture = capture_.screenshot(fbw, fbh);
        capture_.frame(fbw, fbh);
    }
    if (!capture_.recording() && st_.clock.fixedStep) {
        st_.clock.fixedStep = false;   // recording ended (e.g. window resized)
        st_.lastCapture = capture_.output();
    }
    ++frameNo_;
    if (!opt_.then.empty() && frameNo_ == opt_.thenFrame) setCenter(cat_.find(opt_.then));
    pendingUiCapture_ = st_.captureUI && (act.screenshot || capture_.recording());
    pendingScreenshot_ = act.screenshot;
}

void App::afterUi() {
    if (!opt_.shot.empty() && frameNo_ >= opt_.shotFrames) {
        capture_.screenshot(renderer_.width(), renderer_.height(), opt_.shot);
        std::printf("saved %s (%.0f fps, %zu trail samples, last trail update %.1f ms)\n", opt_.shot.c_str(), st_.fps,
                    st_.trailSamples, st_.trailMs);
        exit_ = true;
    }
    if (!pendingUiCapture_) return;
    int w = renderer_.width(), h = renderer_.height();
    if (pendingScreenshot_) st_.lastCapture = capture_.screenshot(w, h);
    capture_.frame(w, h);
    pendingUiCapture_ = pendingScreenshot_ = false;
}
