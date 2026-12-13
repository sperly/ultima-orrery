#pragma once
#include "app.hpp"

namespace ui {

void controlPanel(AppState& st, const astro::Catalog& cat, UiActions& act, bool recording, int recordedFrames);
void helpOverlay();

} // namespace ui
