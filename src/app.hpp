#pragma once
#include "astro/ephemeris.hpp"
#include "io/capture.hpp"
#include "render/camera.hpp"
#include "render/renderer.hpp"
#include "sim/clock.hpp"
#include "sim/scale.hpp"
#include "sim/trails.hpp"
#include <string>

struct GLFWwindow;

// First-person view from a point on a body's surface.
struct SurfaceView {
    bool enabled = false;
    int body = 3;              // body stood on (Earth)
    double latDeg = 0, lonDeg = 0;   // planetocentric latitude, east longitude
    double azDeg = 0;          // look direction: azimuth from north towards east
    double altDeg = 10;        // and altitude above the horizon
    double heightPct = 1.0;    // eye height above the surface, % of the display radius
    double fovDeg = 70;        // vertical field of view
    bool rotate = true;        // turn with the body (sunrise/sunset); off: stay fixed against the stars
    int track = -1;            // keep this body in the middle of the view (-1 = look freely)
};

// Everything the UI can read or change.
struct AppState {
    sim::Clock clock;
    sim::ScaleParams scale;
    sim::TrailSettings trails;
    render::RenderSettings render;
    int center = 0;              // frame origin body
    int follow = 0;              // camera target body (-1 = free)
    SurfaceView surface;
    bool labels = true;
    bool showUI = true;
    bool smoothTransitions = true;
    double transitionSeconds = 1.6;
    // Capture
    double recordFps = 30.0;
    bool recordFfmpeg = true;
    bool captureUI = false;
    std::string lastCapture;
    // Stats
    float fps = 0;
    size_t trailSamples = 0, trailVertices = 0;
    float trailMs = 0;
};

// Requests from the UI, applied by the App after the panel is drawn.
struct UiActions {
    int setCenter = -1;
    int setFollow = -2;
    int zoomTo = -1;     // follow + move the camera close
    int showInfo = -1;
    int standOn = -1;    // enter the first-person view on this body at standLat/standLon (degrees)
    double standLat = 0, standLon = 0;
    bool faceSun = false;
    bool screenshot = false;
    bool toggleRecord = false;
    bool clearTrails = false;
    bool resetScale = false;
    bool reloadShaders = false;
    double jumpJD = 0;   // 0 = none
};

// Command-line options.
struct LaunchOptions {
    std::string center;        // body name
    std::string date;          // YYYY-MM-DD
    double rate = 0;           // days per second (0 = default)
    double years = 0;          // trail length override
    std::string drawIn;        // non-empty: draw-in mode
    std::string shot;          // render `shotFrames` frames, save PNG here, exit
    int shotFrames = 90;
    bool hideUI = false;
    bool paused = false;
    double distance = 0;       // camera distance override
    double pitchDeg = -999;
    std::string info;          // open the info panel for this body
    std::string then;          // switch to this center after `thenFrame` frames (scripted demos)
    int thenFrame = 30;
    bool axes = false;         // show polar axes
    std::string surface;       // start in first-person view on this body
    double lat = 0, lon = 0;   // surface point (degrees)
    double az = -999, alt = -999;   // look direction (degrees); default: towards the Sun
    std::string lookAt;        // keep this body in view
    double fov = 0;            // first-person field of view (degrees)
    double eyeHeight = 0;      // eye height, % of the body radius
};

class App {
public:
    bool init(GLFWwindow* window, const LaunchOptions& opt = {});
    bool wantsExit() const { return exit_; }
    void frame(double realDt);   // simulate + render the scene, build ImGui
    void afterUi();              // call after ImGui is rendered (captures that include the UI)
    void shutdown();

private:
    void handleInput(UiActions& act);
    void applyActions(const UiActions& act);
    void setCenter(int c);
    void updateScene();
    void drawLabels();
    // Body under the cursor, or -1. If `latLon` is given, receives the surface point under the cursor
    // (degrees; the point facing the camera when the cursor is beside a small body).
    int pickAt(double mx, double my, glm::dvec2* latLon = nullptr) const;
    void updateSurfaceCamera();
    bool occludedByObserver(const glm::dvec3& p) const;
    void contextMenu(UiActions& act);

    GLFWwindow* window_ = nullptr;
    const astro::Catalog& cat_ = astro::Catalog::solarSystem();
    astro::Ephemeris eph_{cat_};
    sim::TrailSystem trails_{eph_};
    render::Renderer renderer_;
    render::Camera camera_;
    io::Capture capture_;
    AppState st_;

    // Frame transition
    int fromCenter_ = -1;
    double transitionT_ = 0;
    double blend_ = 1.0;

    std::vector<glm::dvec3> helio_;
    std::vector<glm::dvec3> dispTo_, dispFrom_;
    render::SceneFrame scene_;
    double lastUploadJD_ = -1;
    bool pendingUiCapture_ = false, pendingScreenshot_ = false;
    LaunchOptions opt_;
    int ctxBody_ = -1;    // body the right-click menu is open for
    glm::dvec2 ctxLatLon_{0.0};   // surface point that was right-clicked
    bool aimAtSun_ = false;       // next surface-camera update: face the Sun
    glm::dmat3 frozenOrient_{1.0};   // surface frame used while "rotate with body" is off
    int frozenBody_ = -1;
    int infoBody_ = -1;   // body shown in the info panel
    int frameNo_ = 0;
    bool exit_ = false;
    float fpsAccum_ = 0;
    int fpsFrames_ = 0;
};
