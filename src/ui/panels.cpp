#include "ui/panels.hpp"
#include "astro/time.hpp"
#include "version.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <imgui.h>

namespace ui {

namespace {

// Log-scaled slider for a signed rate (days per second).
bool rateSlider(double& rate) {
    double mag = std::abs(rate);
    float lg = float(std::log10(std::max(mag, 1e-3)));
    bool neg = rate < 0;
    char label[64];
    if (mag < 1.0 / 24) std::snprintf(label, sizeof label, "%.1f min/s", mag * 1440);
    else if (mag < 1) std::snprintf(label, sizeof label, "%.2f h/s", mag * 24);
    else if (mag < 60) std::snprintf(label, sizeof label, "%.1f d/s", mag);
    else std::snprintf(label, sizeof label, "%.2f yr/s", mag / 365.25);
    ImGui::SetNextItemWidth(-60);
    bool ch = ImGui::SliderFloat("##rate", &lg, -3.0f, 4.6f, label);
    ImGui::SameLine();
    ch |= ImGui::Checkbox("rev", &neg);
    if (ch) rate = (neg ? -1 : 1) * std::pow(10.0, double(lg));
    return ch;
}

bool sliderD(const char* label, double& v, double lo, double hi, const char* fmt = "%.3f", bool log = false) {
    float f = float(v);
    bool ch = ImGui::SliderFloat(label, &f, float(lo), float(hi), fmt, log ? ImGuiSliderFlags_Logarithmic : 0);
    if (ch) v = f;
    return ch;
}

// Dim "(?)" icon that shows `text` in a tooltip on hover; the next item continues on the same line.
void help(const char* text) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::SameLine();
}

} // namespace

void controlPanel(AppState& st, const astro::Catalog& cat, UiActions& act, bool recording, int recordedFrames) {
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(430, 0), ImGuiCond_FirstUseEver);
    ImGui::Begin("Ultima Orrery", nullptr, ImGuiWindowFlags_NoFocusOnAppearing);
    // Sliders/combos leave room on the right for the longest label, at any panel width.
    ImGui::PushItemWidth(-(ImGui::CalcTextSize("Moon trail (orbits)").x + ImGui::GetStyle().ItemInnerSpacing.x * 2));

    // ---- Frame -----------------------------------------------------------
    ImGui::SeparatorText("Reference frame");
    const char* quick[] = {"Sun", "Earth", "Moon", "Mars", "Jupiter", "Saturn"};
    help("Quick picks for the frame center: the body everything is drawn relative to. "
         "Its trail disappears and all other paths are shown as seen from it.");
    for (int k = 0; k < 6; ++k) {
        int idx = cat.find(quick[k]);
        if (k) ImGui::SameLine();
        bool on = st.center == idx;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::SmallButton(quick[k])) act.setCenter = idx;
        if (on) ImGui::PopStyleColor();
    }
    help("Frame center. Pick any body, moons included. You can also click a body in the view, "
         "or press 0-9 / M.");
    if (ImGui::BeginCombo("Center", cat[st.center].name.c_str())) {
        for (int i = 0; i < cat.size(); ++i) {
            std::string label = (cat[i].kind == astro::BodyKind::Moon ? "   " : "") + cat[i].name;
            if (ImGui::Selectable(label.c_str(), st.center == i)) act.setCenter = i;
        }
        ImGui::EndCombo();
    }
    help("When the center changes, morph smoothly from the old view to the new one over the "
         "given number of seconds. Off: switch instantly.");
    ImGui::Checkbox("Animate frame changes", &st.smoothTransitions);
    if (st.smoothTransitions) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        sliderD("##tdur", st.transitionSeconds, 0.2, 6.0, "%.1f s");
    }
    {
        const char* fl = st.follow < 0 ? "(free)" : cat[st.follow].name.c_str();
        help("Which body the camera stays pointed at. Usually the frame center, but you can follow "
             "another body without changing the frame. (free) leaves the camera where it is. Esc resets.");
        if (ImGui::BeginCombo("Camera follows", fl)) {
            if (ImGui::Selectable("(free)", st.follow < 0)) act.setFollow = -1;
            for (int i = 0; i < cat.size(); ++i)
                if (ImGui::Selectable(cat[i].name.c_str(), st.follow == i)) act.setFollow = i;
            ImGui::EndCombo();
        }
    }

    // ---- Time ------------------------------------------------------------
    ImGui::SeparatorText("Time");
    help("Current simulated date (UTC) and Julian Date. Orbits are most accurate between "
         "1800 and 2050.");
    ImGui::Text("%s UTC", astro::formatDate(st.clock.jd).c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("JD %.2f", st.clock.jd);
    help("Play/Pause (Space). Now jumps to today's date. Type a date as YYYY-MM-DD and press Go "
         "or Enter to jump there.");
    if (ImGui::Button(st.clock.paused ? "  Play  " : " Pause  ")) st.clock.paused = !st.clock.paused;
    ImGui::SameLine();
    if (ImGui::Button("Now")) {
        double unixDays = double(std::time(nullptr)) / 86400.0;
        act.jumpJD = 2440587.5 + unixDays;
    }
    ImGui::SameLine();
    static char dateBuf[16] = "2000-01-01";
    ImGui::SetNextItemWidth(90);
    bool enter = ImGui::InputText("##date", dateBuf, sizeof dateBuf, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Go") || enter) {
        astro::CalendarDate c;
        c.hour = 0;
        if (std::sscanf(dateBuf, "%d-%d-%d", &c.year, &c.month, &c.day) == 3) act.jumpJD = astro::julianDate(c);
    }
    help("Simulation speed: how much simulated time passes per real second (logarithmic, from "
         "about 1 minute to 100 years per second). Tick rev to run time backwards (R). [ and ] halve "
         "or double it.");
    rateSlider(st.clock.rate);
    struct Preset { const char* label; double rate; };
    const Preset presets[] = {{"1h", 1.0 / 24}, {"1d", 1}, {"1w", 7}, {"1mo", 30.44}, {"1y", 365.25}, {"10y", 3652.5}};
    help("Speed presets: simulated time per real second. The direction (forward/reverse) is kept.");
    for (int k = 0; k < 6; ++k) {
        if (k) ImGui::SameLine();
        if (ImGui::SmallButton(presets[k].label)) st.clock.rate = (st.clock.rate < 0 ? -1 : 1) * presets[k].rate;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("per second");

    // ---- First-person ----------------------------------------------------
    {
        SurfaceView& sv = st.surface;
        static bool wasEnabled = false;
        if (sv.enabled && !wasEnabled) ImGui::SetNextItemOpen(true);   // opened by the menu, V or the command line
        wasEnabled = sv.enabled;
        if (ImGui::CollapsingHeader("First-person view")) {
            help("Stand on a body's surface and look at the sky from there (V toggles, Esc leaves). Switching it on here stands on the body the camera follows. "
                 "Right-drag looks around, the wheel zooms (field of view). Tip: right-click any body and "
                 "choose \"Stand here\" to stand on the clicked spot. The scene uses the same exaggerated "
                 "sizes and distances as the overview.");
            bool on = sv.enabled;
            if (ImGui::Checkbox("Stand on the surface", &on)) {
                if (on) {
                    // Stand on the body the camera looks at (as V does); keep the spot if it's the same body.
                    act.standOn = st.follow >= 0 ? st.follow : st.center;
                    act.standLat = act.standOn == sv.body ? sv.latDeg : 0.0;
                    act.standLon = act.standOn == sv.body ? sv.lonDeg : 0.0;
                } else {
                    sv.enabled = false;
                }
            }
            if (sv.enabled) {
                help("The body you stand on. Changing it keeps the latitude and longitude.");
                if (ImGui::BeginCombo("Stand on", cat[sv.body].name.c_str())) {
                    for (int i = 0; i < cat.size(); ++i) {
                        std::string label = (cat[i].kind == astro::BodyKind::Moon ? "   " : "") + cat[i].name;
                        if (ImGui::Selectable(label.c_str(), sv.body == i)) {
                            act.standOn = i;
                            act.standLat = sv.latDeg;
                            act.standLon = sv.lonDeg;
                        }
                    }
                    ImGui::EndCombo();
                }
                help("Where you stand: latitude (+ north of the equator, along the body's spin axis) and "
                     "east longitude from the prime meridian.");
                sliderD("Latitude", sv.latDeg, -90.0, 90.0, "%.1f deg");
                help("East longitude of the standpoint. For tidally locked moons, 0 faces the planet.");
                sliderD("Longitude", sv.lonDeg, -180.0, 180.0, "%.1f deg");
                help("Keep a body in the middle of the view as it moves across the sky (e.g. Earth seen from "
                     "the Moon). Dragging the view switches back to free looking.");
                const char* tl = sv.track < 0 ? "(free look)" : cat[sv.track].name.c_str();
                if (ImGui::BeginCombo("Look at", tl)) {
                    if (ImGui::Selectable("(free look)", sv.track < 0)) sv.track = -1;
                    for (int i = 0; i < cat.size(); ++i)
                        if (i != sv.body && ImGui::Selectable(cat[i].name.c_str(), sv.track == i)) sv.track = i;
                    ImGui::EndCombo();
                }
                ImGui::BeginDisabled(sv.track >= 0);
                help("Look direction: compass azimuth (0 north, 90 east, 180 south, 270 west) and altitude "
                     "above the horizon (90 = straight up). Right-drag in the view does the same.");
                sliderD("Azimuth", sv.azDeg, 0.0, 360.0, "%.1f deg");
                sliderD("Altitude", sv.altDeg, -89.9, 89.9, "%.1f deg");
                ImGui::EndDisabled();
                help("Turn towards the Sun's compass direction (with the horizon still in view).");
                if (ImGui::SmallButton("Face the Sun")) act.faceSun = true;
                ImGui::SameLine();
                if (ImGui::SmallButton("Zenith")) {
                    sv.track = -1;
                    sv.altDeg = 89.9;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Horizon")) {
                    sv.track = -1;
                    sv.altDeg = 5.0;
                }
                help("Vertical field of view. Small values zoom in like a telescope (mouse wheel).");
                sliderD("Field of view", sv.fovDeg, 5.0, 120.0, "%.0f deg");
                help("Eye height above the ground, in percent of the body's display radius. Higher shows "
                     "more of the curved surface; lower gives a flat horizon.");
                sliderD("Eye height (%)", sv.heightPct, 0.05, 100.0, "%.2f", true);
                help("On: you stand on the spinning surface, so the Sun rises and sets and the sky wheels "
                     "past. Off: the view stays fixed against the stars while the body turns beneath you "
                     "(easier to watch at high time rates).");
                ImGui::Checkbox("Rotate with body", &sv.rotate);
            }
        }
    }

    // ---- Scale -----------------------------------------------------------
    if (ImGui::CollapsingHeader("Scale", ImGuiTreeNodeFlags_DefaultOpen)) {
        sim::ScaleParams& s = st.scale;
        int mode = int(s.mode);
        help("How distances are compressed so near and far bodies fit on one screen.\n"
             "Power: distance^exponent (exponent 1 is true proportions).\n"
             "Log: logarithmic, which squeezes the outer planets much harder.");
        ImGui::RadioButton("Power", &mode, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Log", &mode, 1);
        s.mode = sim::ScaleParams::Mode(mode);
        help("Overall size of the system on screen: the display distance of 1 AU (in Power mode with "
             "exponent 1). Bigger spreads the planets out relative to their exaggerated sizes.");
        sliderD("Distance scale", s.distScale, 1.0, 200.0, "%.1f", true);
        if (s.mode == sim::ScaleParams::Mode::Power) {
            help("Exponent applied to distances. 1 = true proportions (outer planets very far away); "
                 "lower values pull the outer system in. 0.5 is a square-root scale.");
            sliderD("Distance exponent", s.distPow, 0.15, 1.0, "%.2f");
        } else {
            help("Distance where the log curve bends. Closer than this, distances stay roughly "
                 "proportional; beyond it they are compressed logarithmically.");
            sliderD("Log knee (AU)", s.logR0, 0.005, 5.0, "%.3f", true);
        }
        help("Display radius of an Earth-sized body. Every body is scaled from this. At true scale "
             "the planets would be invisible dots.");
        sliderD("Body size", s.sizeBase, 0.005, 2.0, "%.3f", true);
        help("How much the size differences between bodies are kept. 1 = true relative sizes "
             "(Jupiter 11x Earth); lower values even sizes out so small moons stay visible.");
        sliderD("Size exponent", s.sizePow, 0.1, 1.0, "%.2f");
        help("Upper limit on the Sun's display radius, so it doesn't swallow the inner planets once "
             "sizes are exaggerated.");
        sliderD("Sun max radius", s.sunMax, 0.05, 20.0, "%.2f", true);
        help("How far moons are drawn from their planet, in units of the planet's display radius. "
             "Moons are always kept clear of the planet and its rings.");
        sliderD("Moon spread", s.satSpread, 0.1, 10.0, "%.2f", true);
        help("Exponent for moon distances (like Distance exponent, but within each planet's system). "
             "Lower values bring distant moons such as Iapetus closer.");
        sliderD("Moon exponent", s.satPow, 0.2, 1.0, "%.2f");
        help("Reset scale: restore the default exaggerated view.\n"
             "True proportions: real distances and sizes, where the bodies are mostly sub-pixel and "
             "shown as markers.");
        if (ImGui::Button("Reset scale")) act.resetScale = true;
        ImGui::SameLine();
        if (ImGui::Button("True proportions")) {
            s.mode = sim::ScaleParams::Mode::Power;
            s.distPow = 1.0;
            s.sizePow = 1.0;
            s.satPow = 1.0;
            s.sizeBase = s.distScale * 6371.0 / 149597870.7;
            s.sunMax = 1e9;
            s.satSpread = 1.0;
        }
    }

    // ---- Trails ----------------------------------------------------------
    if (ImGui::CollapsingHeader("Trails", ImGuiTreeNodeFlags_DefaultOpen)) {
        sim::TrailSettings& t = st.trails;
        help("Show trails: draw each body's path in the current frame (T).\n"
             "Instant: the full history is drawn immediately whenever the frame changes.\n"
             "Draw-in: trails start empty and grow as time runs, like a spirograph being drawn. "
             "Clear restarts them.");
        ImGui::Checkbox("Show trails", &t.show);
        if (t.show) {
            ImGui::SameLine();
            int mode = int(t.mode);
            ImGui::RadioButton("Instant", &mode, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Draw-in", &mode, 1);
            t.mode = sim::TrailSettings::Mode(mode);
            if (t.mode == sim::TrailSettings::Mode::DrawIn) {
                ImGui::SameLine();
                if (ImGui::SmallButton("Clear")) act.clearTrails = true;
            }
            help("How far back in time the trails reach. Longer trails show more loops but can get busy.");
            sliderD("Length (years)", t.windowYears, 0.05, 250.0, "%.2f", true);
            help("Trail smoothness: points per period of the fastest motion that matters in the "
                 "current frame (e.g. the Moon's month in a Moon-centered view). Higher is smoother and slower.");
            ImGui::SliderInt("Samples/orbit", &t.samplesPerOrbit, 8, 256, "%d", ImGuiSliderFlags_Logarithmic);
            help("Cap on points per trail. If Length x Samples/orbit would exceed it, the trail is "
                 "shortened instead of getting coarser. Very high values cost memory and frame time.");
            ImGui::SliderInt("Max samples", &t.maxSamples, 500, 100000, "%d", ImGuiSliderFlags_Logarithmic);
            help("Trail length, in laps, for paths that repeat: moons seen from outside their own system, "
                 "and simple two-body views (e.g. Earth around the Moon). Keeps them from piling up.");
            sliderD("Moon trail (orbits)", t.moonOrbits, 0.5, 50.0, "%.1f", true);
            help("Trail line thickness in screen pixels.");
            ImGui::SliderFloat("Width (px)", &t.width, 0.5f, 8.0f, "%.1f");
            help("Trail brightness. Above about 1 the trails start to glow through bloom.");
            ImGui::SliderFloat("Intensity", &t.intensity, 0.1f, 4.0f, "%.2f");
        }
    }

    // ---- View ------------------------------------------------------------
    if (ImGui::CollapsingHeader("View")) {
        render::RenderSettings& r = st.render;
        help("Labels: body names on screen (L). Crowded moon labels are hidden.\n"
             "Starfield: background Milky Way / stars.\n"
             "Markers: glowing dots that keep bodies visible when they are smaller than a few pixels.");
        ImGui::Checkbox("Labels", &st.labels);
        ImGui::SameLine();
        ImGui::Checkbox("Starfield", &r.sky);
        ImGui::SameLine();
        ImGui::Checkbox("Markers", &r.markers);
        help("Polar axes (P): a line through each body's spin axis. The red half points to the pole "
             "the body turns counter-clockwise around (right-hand rule), the blue half to the other. "
             "So the tilts stand out: Earth's red end leans 23 deg from ecliptic north, Uranus lies on "
             "its side and Venus' red end points down (it spins backwards).");
        ImGui::Checkbox("Polar axes", &r.axes);
        if (r.axes) {
            help("How far the axis reaches out of each body, in body radii (at least a few pixels).");
            ImGui::SliderFloat("Axis length", &r.axisLength, 1.05f, 5.0f, "%.2f x radius");
            help("Axis line thickness in pixels.");
            ImGui::SliderFloat("Axis width (px)", &r.axisWidth, 0.5f, 6.0f, "%.1f");
        }
        help("Overall image brightness before tone mapping, like a camera's exposure.");
        ImGui::SliderFloat("Exposure", &r.exposure, 0.2f, 4.0f, "%.2f");
        help("Strength of the glow around bright things (the Sun, bright trails). 0 turns it off.");
        ImGui::SliderFloat("Bloom", &r.bloomStrength, 0.0f, 3.0f, "%.2f");
        help("How bright a pixel must be before it glows. Lower values make more of the scene glow.");
        ImGui::SliderFloat("Bloom threshold", &r.bloomThreshold, 0.2f, 4.0f, "%.2f");
        help("Brightness of the starfield background.");
        ImGui::SliderFloat("Sky brightness", &r.skyBrightness, 0.0f, 1.5f, "%.2f");
        help("How strongly the Sun lights the planets and rings.");
        ImGui::SliderFloat("Sunlight", &r.sunIntensity, 0.2f, 4.0f, "%.2f");
        help("Fill light on the night sides of bodies. 0 = physically dark night sides.");
        ImGui::SliderFloat("Ambient", &r.ambient, 0.0f, 0.3f, "%.3f");
        int msaa = r.msaa;
        help("Multisample anti-aliasing: samples per pixel for smoother edges. 1 = off; "
             "higher is smoother but costs GPU time.");
        if (ImGui::SliderInt("MSAA", &msaa, 1, 8)) r.msaa = msaa;
        help("Reload the GLSL shaders from the shaders/ folder (F5). For tweaking visuals without restarting.");
        if (ImGui::Button("Reload shaders")) act.reloadShaders = true;
    }

    // ---- Capture ---------------------------------------------------------
    if (ImGui::CollapsingHeader("Capture")) {
        help("Save a PNG of the view to captures/ (F12). Include UI also captures the panels and labels.");
        if (ImGui::Button("Screenshot (F12)")) act.screenshot = true;
        ImGui::SameLine();
        ImGui::Checkbox("Include UI", &st.captureUI);
        float fps = float(st.recordFps);
        ImGui::BeginDisabled(recording);
        help("Frame rate of the recorded video. While recording, each frame advances time by "
             "rate / fps, so the video plays smoothly regardless of how fast the app renders.");
        if (ImGui::SliderFloat("Video fps", &fps, 10, 60, "%.0f")) st.recordFps = fps;
        bool ff = io::Capture::ffmpegAvailable();
        if (!ff) st.recordFfmpeg = false;
        help("On: pipe frames to ffmpeg and write an H.264 mp4. Off (or no ffmpeg installed): write a "
             "numbered PNG sequence to a folder in captures/.");
        ImGui::BeginDisabled(!ff);
        ImGui::Checkbox(ff ? "Encode mp4 with ffmpeg" : "ffmpeg not found: PNG sequence", &st.recordFfmpeg);
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        help("Start or stop recording (F9). Resizing the window ends the recording.");
        if (ImGui::Button(recording ? "Stop recording (F9)" : "Record (F9)")) act.toggleRecord = true;
        if (recording) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1, 0.3f, 0.3f, 1), "REC %d frames", recordedFrames);
        }
        if (!st.lastCapture.empty()) ImGui::TextWrapped("Saved: %s", st.lastCapture.c_str());
    }

    ImGui::Separator();
    ImGui::TextDisabled("%.0f fps | trails %zu pts, %.1f ms", st.fps, st.trailSamples, st.trailMs);
    ImGui::TextDisabled("H: hide UI   F1: controls   hover (?) for help");
    ImGui::TextDisabled("v" ORRERY_VERSION);
    ImGui::PopItemWidth();
    ImGui::End();
}

void helpOverlay() {
    if (!ImGui::IsKeyDown(ImGuiKey_F1)) return;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::Begin("Controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
    ImGui::Text("Right drag      orbit camera");
    ImGui::Text("Middle drag     pan");
    ImGui::Text("Wheel           zoom");
    ImGui::Text("Click body      make it the frame center");
    ImGui::Text("Double-click    center on it and zoom in");
    ImGui::Text("Right-click     body menu: center, follow, zoom, info");
    ImGui::Text("Esc             follow frame center again / leave first-person");
    ImGui::Text("Right-click     ... Stand here: first-person view from that spot");
    ImGui::Text("V               first-person view on/off");
    ImGui::Text("  right drag    look around      wheel  field of view");
    ImGui::Text("P               polar axes");
    ImGui::Text("0-9             center on Sun / planets 1-8 / Pluto");
    ImGui::Text("M               center on the Moon");
    ImGui::Text("Space           pause      R  reverse");
    ImGui::Text("[ / ]           slower / faster");
    ImGui::Text("T / L           trails / labels");
    ImGui::Text("H               hide UI");
    ImGui::Text("F9 / F12        record / screenshot");
    ImGui::End();
}

} // namespace ui
