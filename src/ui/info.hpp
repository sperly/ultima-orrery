#pragma once
#include "app.hpp"

namespace ui {

// Right-hand panel with everything known about `body`. Sets body = -1 when closed.
void infoPanel(int& body, const astro::Ephemeris& eph, double jd, const AppState& st,
               const std::vector<glm::dvec3>& helio, UiActions& act);

} // namespace ui
