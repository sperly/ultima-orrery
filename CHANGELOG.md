# Changelog

All notable changes to this project are documented here. Versions follow [Semantic Versioning](https://semver.org/).
The release workflow publishes the section matching the version in `CMakeLists.txt`.

## [1.1.0] - 2026-12-20

### Added
- Polar axes (`P`, View panel, `--axes`): a line through each body's spin axis, red towards the
  right-hand-rule spin pole and blue towards the other, with adjustable length and width.
- First-person view (`V`, right-click "Stand here", `--surface`): stand on any body's surface at a chosen
  latitude/longitude and look around (right-drag), zoom with the field of view (wheel), track a body
  with *Look at*, face the Sun, set the eye height, and turn with the body or stay fixed against the stars.
  Bodies below the horizon are hidden, labels included.
- Command-line options `--axes`, `--surface`, `--lat`, `--lon`, `--look-at`, `--az`, `--alt`, `--fov`,
  `--eye-height`.

### Changed
- Control panel: Time moved up under Reference frame; the first-person and trail sections show only
  their on/off checkbox until switched on.
- Clicking picks the body whose disc is under the cursor (nearest first) before falling back to the
  nearest small body, so the ground in the first-person view hides what is behind it.

### Fixed
- Hotkeys (H, Space, T, L, ...) stopped working after clicking in the control panel until the 3D view
  was clicked: ImGui keyboard navigation captured the keyboard. It is now off.

## [1.0.1] - 2026-12-14

### Fixed
- Body labels were drawn in the wrong place, and clicking/hovering picked the wrong body, on monitors with
  display scaling (HiDPI or fractional scale): screen positions are now converted from framebuffer pixels
  to window coordinates.

## [1.0.0] - 2026-12-13

First release.

### Features
- 3D orrery that re-centers the solar system on any of 24 bodies (Sun, planets, Pluto and 14 major moons),
  showing e.g. the lunar-centric loops-on-loops and geocentric retrograde loops.
- Analytic ephemeris checked against JPL Horizons: planets within 0.1 deg (1800-2050), Moon via a Meeus
  lunar series, other moons via mean elements fitted to Horizons (within 0.5 deg), barycenter offsets for
  Earth-Moon and Pluto-Charon.
- Adjustable scaling: power or log distance compression, size exaggeration, moon spread that keeps moons
  clear of their exaggerated planets and rings.
- Trails in Instant or Draw-in mode, adaptive sampling, parallel resampling, smooth animated frame changes.
- Textured, Sun-lit bodies with IAU rotation, Earth night lights and clouds, Saturn's shadowed rings,
  starfield, HDR bloom.
- Click a body to center on it, double-click to zoom, right-click menu (Center, Follow, Zoom, Info) and a
  body info panel with physical, orbital and positional data.
- Help tooltips on every setting, labels, screenshots (F12) and video recording (F9, mp4 via ffmpeg or PNG
  sequence), scriptable command line (`--center`, `--date`, `--shot`, ...).
- Linux and Windows builds (MSVC or MinGW cross-compile), self-contained release zips with textures.
