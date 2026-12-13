#include "ui/info.hpp"
#include "astro/time.hpp"
#include "sim/scale.hpp"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <imgui.h>

namespace ui {

using namespace astro;

namespace {

constexpr double kG = 6.67430e-20;          // km^3 kg^-1 s^-2
constexpr double kC = 299792.458;           // km/s
constexpr double kEarthMass = 5.9722e24;
constexpr double kEarthRadius = 6371.0;

void row(const char* label, const char* fmt, ...) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextDisabled("%s", label);
    ImGui::TableSetColumnIndex(1);
    va_list args;
    va_start(args, fmt);
    ImGui::TextWrappedV(fmt, args);
    va_end(args);
}

bool beginTable(const char* id) {
    if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp)) return false;
    ImGui::TableSetupColumn("k", ImGuiTableColumnFlags_WidthStretch, 0.9f);
    ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch, 1.3f);
    return true;
}

// "384,400 km" style distances that switch to AU when large.
void fmtDist(char* buf, size_t n, double km) {
    if (km >= 0.05 * kAU) std::snprintf(buf, n, "%.4f AU  (%.4g km)", km / kAU, km);
    else std::snprintf(buf, n, "%.6g km", km);
}

void fmtDuration(char* buf, size_t n, double days) {
    double a = std::abs(days);
    if (a < 1) std::snprintf(buf, n, "%.3f h", days * 24);
    else if (a < 800) std::snprintf(buf, n, "%.4f d", days);
    else std::snprintf(buf, n, "%.4f yr  (%.1f d)", days / 365.25, days);
}

const char* kindName(BodyKind k) {
    switch (k) {
    case BodyKind::Star: return "Star";
    case BodyKind::Planet: return "Planet";
    case BodyKind::DwarfPlanet: return "Dwarf planet";
    case BodyKind::Moon: return "Moon";
    }
    return "";
}

} // namespace

void infoPanel(int& body, const Ephemeris& eph, double jd, const AppState& st,
               const std::vector<glm::dvec3>& helio, UiActions& act) {
    if (body < 0) return;
    const Catalog& cat = eph.catalog();
    const Body& b = cat[body];
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    float scale = ImGui::GetIO().FontGlobalScale;
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 10, vp->WorkPos.y + 10), ImGuiCond_Always,
                            ImVec2(1, 0));
    ImGui::SetNextWindowSize(ImVec2(400 * scale, 0), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(300 * scale, 0), ImVec2(600 * scale, vp->WorkSize.y - 20));
    ImGui::SetNextWindowBgAlpha(0.95f);
    bool open = true;
    char title[96];
    std::snprintf(title, sizeof title, "%s###bodyinfo", b.name.c_str());
    if (!ImGui::Begin(title, &open, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        if (!open) body = -1;
        return;
    }

    // ---- Header ------------------------------------------------------------
    ImGui::TextColored(ImVec4(b.color.r * 0.6f + 0.4f, b.color.g * 0.6f + 0.4f, b.color.b * 0.6f + 0.4f, 1),
                       "%s", kindName(b.kind));
    if (b.parent >= 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("orbiting");
        ImGui::SameLine();
        if (ImGui::SmallButton(cat[b.parent].name.c_str())) body = b.parent;
    }
    if (!b.description.empty()) ImGui::TextWrapped("%s", b.description.c_str());
    ImGui::BeginDisabled(st.center == body);
    if (ImGui::Button("Center")) act.setCenter = body;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Follow")) act.setFollow = body;
    ImGui::SameLine();
    if (ImGui::Button("Zoom")) act.zoomTo = body;
    char buf[160], buf2[160];

    // ---- Physical ----------------------------------------------------------
    const glm::dmat3 orient = eph.orientation(body, jd, helio);
    if (ImGui::CollapsingHeader("Physical", ImGuiTreeNodeFlags_DefaultOpen) && beginTable("phys")) {
        row("Mean radius", "%.6g km  (%.4g R_Earth)", b.radiusKm, b.radiusKm / kEarthRadius);
        if (b.massKg > 0) {
            double gm = kG * b.massKg;
            double vol = 4.0 / 3.0 * kPi * std::pow(b.radiusKm * 1e5, 3);   // cm^3
            row("Mass", "%.4e kg  (%.4g M_Earth)", b.massKg, b.massKg / kEarthMass);
            row("Mean density", "%.3f g/cm3", b.massKg * 1000.0 / vol);
            double g = gm / (b.radiusKm * b.radiusKm) * 1000.0;
            row("Surface gravity", "%.4g m/s2  (%.3g g)", g, g / 9.80665);
            row("Escape velocity", "%.4g km/s", std::sqrt(2 * gm / b.radiusKm));
            row("GM", "%.6g km3/s2", gm);
        }
        if (b.rotation.tidallyLocked && b.parent >= 0) {
            fmtDuration(buf, sizeof buf, b.orbit.periodDays());
            row("Rotation", "synchronous (%s)", buf);
        } else if (b.rotation.Wdot != 0) {
            double period = 360.0 / std::abs(b.rotation.Wdot);
            fmtDuration(buf, sizeof buf, period);
            row("Rotation period", "%s%s", buf, b.rotation.Wdot < 0 ? "  retrograde" : "");
        }
        row("North pole (RA, Dec)", "%.3f, %.3f deg", b.rotation.poleRA, b.rotation.poleDec);
        if (b.parent >= 0) {
            glm::dvec3 r = eph.relative(body, jd);
            glm::dvec3 v = eph.relative(body, jd + 1e-3) - eph.relative(body, jd - 1e-3);
            glm::dvec3 n = glm::normalize(glm::cross(r, v));
            double tilt = std::acos(std::clamp(glm::dot(orient[2], n), -1.0, 1.0)) / kDeg;
            row("Axial tilt", "%.2f deg  (to orbit)", tilt);
        } else {
            double tilt = std::acos(std::clamp(orient[2].z, -1.0, 1.0)) / kDeg;
            row("Axial tilt", "%.2f deg  (to ecliptic)", tilt);
        }
        if (b.ringOuterKm > 0) {
            row("Rings", "%.0f - %.0f km  (%.2f - %.2f R)", b.ringInnerKm, b.ringOuterKm, b.ringInnerKm / b.radiusKm,
                b.ringOuterKm / b.radiusKm);
        }
        sim::ScaleMapper mapper(cat, st.scale);
        row("Display radius", "%.4g units", mapper.displayRadius(body));
        ImGui::EndTable();
    }

    // ---- Orbit -------------------------------------------------------------
    if (b.parent >= 0 && ImGui::CollapsingHeader("Orbit", ImGuiTreeNodeFlags_DefaultOpen) && beginTable("orbit")) {
        ElementsAt e = elementsAt(b.orbit, jd);
        const Body& p = cat[b.parent];
        double P = b.orbit.periodDays();
        fmtDist(buf, sizeof buf, e.a);
        row("Semi-major axis", "%s", buf);
        if (b.kind == BodyKind::Moon) row("", "%.2f parent radii", e.a / p.radiusKm);
        row("Eccentricity", "%.5f", e.e);
        fmtDist(buf, sizeof buf, e.a * (1 - e.e));
        fmtDist(buf2, sizeof buf2, e.a * (1 + e.e));
        row(b.parent == 0 ? "Perihelion" : "Periapsis", "%s", buf);
        row(b.parent == 0 ? "Aphelion" : "Apoapsis", "%s", buf2);
        const char* plane = b.eclipticRef ? "ecliptic" : "parent's Laplace plane";
        row("Inclination", "%.4f deg  (%s)", e.i, plane);
        fmtDuration(buf, sizeof buf, P);
        row("Sidereal period", "%s", buf);
        if (b.kind != BodyKind::Moon) {
            double Pe = cat[cat.find("Earth")].orbit.periodDays();
            if (body != cat.find("Earth")) {
                fmtDuration(buf, sizeof buf, 1.0 / std::abs(1.0 / P - 1.0 / Pe));
                row("Synodic period", "%s  (vs Earth)", buf);
            }
        }
        row("Mean orbital speed", "%.4g km/s", 2 * kPi * e.a / (P * 86400.0));
        row("Long. of asc. node", "%.4f deg", e.node);
        row("Long. of periapsis", "%.4f deg", e.varpi);
        row("Arg. of periapsis", "%.4f deg", std::fmod(e.varpi - e.node + 720.0, 360.0));
        row("Mean longitude", "%.4f deg", e.L);
        row("Mean anomaly", "%.4f deg", e.M);
        row("True anomaly", "%.4f deg", e.nu);
        // Moon element rates are physical precession; planet rates are just slow fit drift.
        if (b.kind == BodyKind::Moon && b.orbit.nodeRate != 0) {
            fmtDuration(buf, sizeof buf, 360.0 / std::abs(b.orbit.nodeRate) * 36525.0);
            row("Nodal precession", "%s  (%s)", buf, b.orbit.nodeRate < 0 ? "regressing" : "advancing");
        }
        if (b.kind == BodyKind::Moon && b.orbit.varpiRate != 0 && e.e > 0.001) {
            fmtDuration(buf, sizeof buf, 360.0 / std::abs(b.orbit.varpiRate) * 36525.0);
            row("Apsidal precession", "%s", buf);
        }
        glm::dvec3 r = eph.relative(body, jd);
        glm::dvec3 v = (eph.relative(body, jd + 1e-3) - eph.relative(body, jd - 1e-3)) / (2e-3 * 86400.0);
        fmtDist(buf, sizeof buf, glm::length(r));
        row(b.parent == 0 ? "Distance from Sun" : "Distance from parent", "%s", buf);
        row("Orbital speed now", "%.4g km/s", glm::length(v));
        if (b.lunarSeries) row("Model", "Meeus lunar series; elements shown are mean values");
        else if (b.kind == BodyKind::Moon) row("Model", "mean elements fitted to JPL Horizons");
        else row("Model", "JPL approximate elements (1800-2050)");
        if (b.baryFraction > 0) row("Barycenter", "%s sits %.4g km from the %s-%s barycenter", p.name.c_str(),
                                    glm::length(eph.relative(body, jd)) * b.baryFraction, p.name.c_str(), b.name.c_str());
        ImGui::EndTable();
    }

    // ---- Position ------------------------------------------------------------
    if (ImGui::CollapsingHeader("Position now", ImGuiTreeNodeFlags_DefaultOpen) && beginTable("pos")) {
        const glm::dvec3 h = helio[size_t(body)];
        row("Date", "%s UTC", formatDate(jd).c_str());
        if (body != 0) {
            fmtDist(buf, sizeof buf, glm::length(h));
            row("From Sun", "%s", buf);
            double lon = std::atan2(h.y, h.x) / kDeg;
            if (lon < 0) lon += 360;
            double lat = std::asin(h.z / glm::length(h)) / kDeg;
            row("Helio. ecl. lon / lat", "%.3f / %.3f deg", lon, lat);
        }
        int earth = cat.find("Earth");
        if (body != earth) {
            double d = glm::length(h - helio[size_t(earth)]);
            fmtDist(buf, sizeof buf, d);
            row("From Earth", "%s", buf);
            double lt = d / kC;
            if (lt < 120) row("Light time", "%.2f s", lt);
            else row("Light time", "%.2f min", lt / 60);
        }
        if (st.center != body && st.center != 0 && st.center != earth) {
            fmtDist(buf, sizeof buf, glm::length(h - helio[size_t(st.center)]));
            std::snprintf(buf2, sizeof buf2, "From %s", cat[st.center].name.c_str());
            row(buf2, "%s", buf);
        }
        row("Ecliptic J2000 (AU)", "%.5f, %.5f, %.5f", h.x / kAU, h.y / kAU, h.z / kAU);
        ImGui::EndTable();
    }

    // ---- System --------------------------------------------------------------
    std::vector<int> children;
    for (int i = 0; i < cat.size(); ++i)
        if (cat[i].parent == body) children.push_back(i);
    if (!children.empty() && ImGui::CollapsingHeader(body == 0 ? "Orbiting bodies" : "Moons",
                                                     ImGuiTreeNodeFlags_DefaultOpen)) {
        float avail = ImGui::GetContentRegionAvail().x, x = 0;
        for (int c : children) {
            float w = ImGui::CalcTextSize(cat[c].name.c_str()).x + ImGui::GetStyle().FramePadding.x * 2;
            if (x > 0 && x + w < avail) ImGui::SameLine();
            else x = 0;
            if (ImGui::SmallButton(cat[c].name.c_str())) body = c;
            x += w + ImGui::GetStyle().ItemSpacing.x;
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("Data: JPL SSD, JPL Horizons fit, IAU WGCCRE, Meeus.");
    ImGui::End();
    if (!open) body = -1;
}

} // namespace ui
