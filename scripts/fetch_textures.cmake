# Downloads planet textures from Solar System Scope (CC BY 4.0) into assets/textures/.
# Works on Windows, Linux and macOS:  cmake -P scripts/fetch_textures.cmake
# (or: cmake --build build --target textures). Bodies without a texture fall back to procedural shading.
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(dest "${root}/assets/textures")
file(MAKE_DIRECTORY "${dest}")
set(base "https://www.solarsystemscope.com/textures/download")
set(files
  2k_sun.jpg 2k_mercury.jpg 2k_venus_atmosphere.jpg 2k_earth_daymap.jpg 2k_earth_nightmap.jpg
  2k_earth_clouds.jpg 2k_moon.jpg 2k_mars.jpg 2k_jupiter.jpg 2k_saturn.jpg 2k_saturn_ring_alpha.png
  2k_uranus.jpg 2k_neptune.jpg 2k_stars_milky_way.jpg)
foreach(f IN LISTS files)
  set(out "${dest}/${f}")
  if(EXISTS "${out}")
    file(SIZE "${out}" sz)
    if(sz GREATER 0)
      message(STATUS "have ${f}")
      continue()
    endif()
  endif()
  message(STATUS "fetch ${f}")
  file(DOWNLOAD "${base}/${f}" "${out}.part" STATUS st TLS_VERIFY ON)
  list(GET st 0 code)
  if(code EQUAL 0)
    file(RENAME "${out}.part" "${out}")
  else()
    file(REMOVE "${out}.part")
    list(GET st 1 msg)
    message(WARNING "failed to download ${f}: ${msg}")
  endif()
endforeach()
file(WRITE "${dest}/ATTRIBUTION.txt"
"Planet, Sun, ring and star-field textures: Solar System Scope (https://www.solarsystemscope.com/textures/),
licensed under Creative Commons Attribution 4.0 International (CC BY 4.0).

Optional extra textures are picked up by file name if present in this folder:
pluto.jpg io.jpg europa.jpg ganymede.jpg callisto.jpg titan.jpg triton.jpg
(equirectangular maps, prime meridian at the image center).
")
message(STATUS "done -> ${dest}")
