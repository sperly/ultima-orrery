# ultima-orrery

A 3D orrery that shows what the solar system's motion looks like **from any body**. Pick the Moon as
the center and the planets trace loops-on-loops around it. Pick Earth and you get the Ptolemaic retrograde
loops. Pick Io and Jupiter's other moons draw spirographs. The physics stays real; only the reference
frame changes. Body sizes and distances are exaggerated or compressed (adjustable) so the result is readable.

C++20, OpenGL 4.5 core, GLFW, Dear ImGui, GLM. All dependencies are fetched by CMake.

## Build

Needs CMake ≥ 3.24, a C++20 compiler and an OpenGL 4.5 driver. Dependencies (GLFW, GLM, Dear ImGui,
stb, doctest) are fetched by CMake; the OpenGL loader is pre-generated in `third_party/glad`.

### Linux

Install the X11/Wayland dev headers GLFW needs (Ubuntu:
`libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libwayland-dev libxkbcommon-dev`), then:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build              # ephemeris checks against JPL Horizons
cmake --build build --target textures   # optional: planet textures (≈7 MB, CC BY 4.0)
./build/orrery
```

### Windows

Needs Visual Studio 2022 (the "Desktop development with C++" workload includes CMake) and Git.
From a *Developer PowerShell for VS 2022*:

```powershell
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release
cmake --build build --config Release --target textures
.\build\Release\orrery.exe
```

Or open the folder in Visual Studio (File → Open → Folder) and run the `orrery.exe` target.

On Windows the app has no console window. Started from a terminal, it prints messages there.
To make a self-contained zip (exe + shaders + textures) to share, run `cd build; cpack -C Release`.
The exe finds `shaders/` and `assets/` next to itself.

### Windows binaries from Linux (MinGW-w64)

With `mingw-w64` installed (and optionally Wine, to run the tests):

```bash
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win -j
ctest --test-dir build-win          # runs orrery_tests.exe through Wine
cd build-win && cpack               # ultima-orrery-<version>-Windows-x86_64.zip
```

The exe is statically linked and needs no MinGW DLLs.

Without textures, bodies are drawn with procedural shading.

## Releases and versioning

The version lives in one place: `project(... VERSION x.y.z)` in `CMakeLists.txt`. It appears in the
window title, `orrery --version`, the control panel, the Windows file properties and the package names.

GitHub Actions ([build.yml](.github/workflows/build.yml)) builds and tests every push and pull request on
Linux and Windows (MSVC), and checks the MinGW cross-build. When a push to `main` builds successfully and
no release `v<version>` exists yet, it tags the commit and publishes a GitHub release with the Linux and
Windows zips. The release notes come from that version's section in [CHANGELOG.md](CHANGELOG.md).

To release: bump the version in `CMakeLists.txt`, add a `CHANGELOG.md` section, and push to `main`.

## Controls

| Input | Action |
|---|---|
| Right drag / middle drag / wheel | orbit / pan / zoom |
| Click a body | make it the frame center (animated switch) |
| Double-click a body | center on it and zoom in close |
| Right-click a body | menu: Center, Follow, Zoom, Stand here, Info (info panel on the right) |
| Esc | camera follows the frame center again; leaves the first-person view |
| `V` | first-person view on/off (right drag looks around, wheel sets the field of view) |
| `P` | polar axes |
| `0`–`9`, `M` | center on Sun, Mercury … Neptune, Pluto, Moon |
| Space, `R`, `[` `]` | pause, reverse, slower/faster |
| `T`, `L`, `H` | trails, labels, hide UI |
| `F12`, `F9` | screenshot, start/stop recording |
| `F1` (hold) | control cheat sheet |

The panel covers everything else: any body as center (all 24), date jumps, time-rate presets, scale
sliders (power or log distance compression, size exaggeration, moon spread), trail length/density,
*Instant* vs *Draw-in* trails, bloom/exposure, and capture settings.

**Polar axes** draw a line through each body's spin axis. The red half points to the pole the body turns
counter-clockwise around (right-hand rule) and the blue half to the other, so Earth's 23° tilt, Uranus
lying on its side and Venus' backwards spin (red end pointing down) are easy to see.

**First-person view** puts the camera on a body's surface. Right-click a body and pick *Stand here*, or
use the *First-person view* section: choose the body, latitude/longitude, look direction (or *Look at*
to keep a body centered, e.g. Earth from the Moon), field of view and eye height. By default you turn
with the body, so the Sun rises and sets; untick *Rotate with body* to stay fixed against the stars.
The sky uses the same exaggerated sizes and distances as the overview.

Recording steps simulated time by `rate / fps` each frame, so videos play smoothly whatever the render
speed. With `ffmpeg` on PATH it writes an mp4; otherwise a PNG sequence. Output goes to `captures/`.

### Command line

```bash
./build/orrery --center Moon --date 2027-01-01 --years 8 --rate 30
./build/orrery --center Io --hide-ui --paused --shot io.png --frames 60   # render one image and exit
./build/orrery --center Sun --then Moon --then-frame 60 ...               # scripted frame switch
./build/orrery --axes                                                     # polar axes on
./build/orrery --surface Moon --lat 0 --lon 0 --look-at Earth --fov 60    # first-person: Earth from the Moon
./build/orrery --surface Saturn --lat 25 --az 180 --alt 15 --fov 90       # look at the rings from Saturn
```

## How it works

- **Ephemeris** (`src/astro`): analytic and double precision, heliocentric J2000 ecliptic.
  - Planets and Pluto use JPL's *Approximate Positions of the Planets* (valid 1800–2050).
  - The Moon uses a truncated Meeus lunar series.
  - The other 13 moons use mean elements fitted to 30 years (2000–2030) of JPL Horizons vectors. JPL's
    published satellite tables use mixed conventions; the fitted elements reproduce Horizons to within ~0.5°.
  - Earth and Pluto are offset from their tabulated barycenters by the Moon and Charon.
  - Tests compare against Horizons: within 0.1° for planets and 0.5° for moons.
- **Frames and scale** (`src/sim/scale`): positions are re-centered on the chosen body.
  - Distances between systems are compressed (power or log). Moon orbits are scaled around their
    parent's *displayed* radius, so moons never sink into an exaggerated planet or Saturn's rings.
- **Trails** (`src/sim/trails`): each body is sampled on a fixed time grid, so playback only adds and drops
  samples at the ends.
  - Sample spacing adapts to the fastest motion that matters in the current frame.
  - Each sample keeps its raw vectors, so dragging a scale slider re-maps the trails without re-solving
    any orbits.
  - Frame changes resample in parallel and morph smoothly: every point blends between its old-frame and
    new-frame positions.
- **Data lookup**: shaders and textures are searched in `$ORRERY_DATA`, the working directory, the
  source tree the binary was built from, and finally next to the executable.
- **Rendering** (`src/render`):
  - HDR multisampled target with reversed-Z depth (sharp from moon close-ups out to Neptune).
  - Textured, Sun-lit planets with IAU rotation models. Earth has night lights and clouds.
  - Saturn's rings carry the planet's shadow.
  - Thick screen-space trail lines from a geometry shader, a starfield, and bloom + ACES tonemapping.

## Textures

`scripts/fetch_textures.sh` downloads maps from [Solar System Scope](https://www.solarsystemscope.com/textures/)
(CC BY 4.0, attribution in `assets/textures/ATTRIBUTION.txt`). Extra equirectangular maps named
`pluto.jpg`, `io.jpg`, `europa.jpg`, `ganymede.jpg`, `callisto.jpg`, `titan.jpg`, `triton.jpg` are used
automatically when you drop them into `assets/textures/`.
