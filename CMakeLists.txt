set(CMAKE_WARN_DEPRECATED OFF CACHE BOOL "" FORCE)
cmake_minimum_required(VERSION 3.24)
project(ultima_orrery
  VERSION 1.1.0
  DESCRIPTION "3D orrery showing solar-system orbits from any body"
  HOMEPAGE_URL "https://github.com/sperly/ultima-orrery"
  LANGUAGES C CXX)

# Single source of truth for the version: generated header (+ Windows resource below).
configure_file(cmake/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp @ONLY)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET ON)
# CMake 4 rejects cmake_minimum_required(VERSION < 3.5); doctest 2.4.11 asks for 3.0.
# Let such dependencies configure with 3.5 policies (no effect on CMake 3.x).
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "Minimum policy version for fetched dependencies")

# --- GLFW -------------------------------------------------------------------
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
set(GLM_BUILD_INSTALL OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)

# --- GLM --------------------------------------------------------------------
FetchContent_Declare(glm GIT_REPOSITORY https://github.com/g-truc/glm.git GIT_TAG 1.0.1 GIT_SHALLOW TRUE)

# --- Dear ImGui (docking) ---------------------------------------------------
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.5-docking GIT_SHALLOW TRUE)

# --- stb (header only) ------------------------------------------------------
FetchContent_Declare(stb GIT_REPOSITORY https://github.com/nothings/stb.git GIT_TAG master GIT_SHALLOW TRUE)

# --- doctest ----------------------------------------------------------------
FetchContent_Declare(doctest GIT_REPOSITORY https://github.com/doctest/doctest.git GIT_TAG v2.4.11 GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(glfw glm imgui stb doctest)

# --- glad: pre-generated GL 4.5 core loader (no Python needed) ---------------
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)
target_link_libraries(glad PUBLIC ${CMAKE_DL_LIBS})

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw)

add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE ${stb_SOURCE_DIR})

# --- astro core (no GL; unit-tested) ----------------------------------------
add_library(orrery_astro STATIC
  src/astro/kepler.cpp
  src/astro/catalog.cpp
  src/astro/ephemeris.cpp
  src/astro/lunar.cpp
  src/sim/scale.cpp)
target_include_directories(orrery_astro PUBLIC src)
target_link_libraries(orrery_astro PUBLIC glm::glm)

# --- app --------------------------------------------------------------------
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)
add_executable(orrery
  src/main.cpp
  src/app.cpp
  src/sim/clock.cpp
  src/sim/trails.cpp
  src/render/gl_util.cpp
  src/render/shader.cpp
  src/render/texture.cpp
  src/render/mesh.cpp
  src/render/camera.cpp
  src/render/renderer.cpp
  src/ui/panels.cpp
  src/ui/info.cpp
  src/io/capture.cpp)
target_link_libraries(orrery PRIVATE orrery_astro glad glfw imgui stb OpenGL::GL Threads::Threads)
target_include_directories(orrery PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_definitions(orrery PRIVATE
  ORRERY_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

if(WIN32)
  configure_file(cmake/orrery.rc.in ${CMAKE_CURRENT_BINARY_DIR}/generated/orrery.rc @ONLY)
  target_sources(orrery PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/orrery.rc)
  target_compile_definitions(orrery PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  # A GUI app: no console window when launched from Explorer (main() still runs; when started
  # from a terminal the app attaches to it so messages remain visible).
  set_target_properties(orrery PROPERTIES WIN32_EXECUTABLE ON)
  if(MSVC)
    target_link_options(orrery PRIVATE /ENTRY:mainCRTStartup)
  elseif(MINGW)
    # Self-contained exe: no libstdc++/libgcc/winpthread DLLs to ship.
    target_link_options(orrery PRIVATE -static)
  endif()
  # Multi-config generators (Visual Studio) put the exe in build/<Config>/: make the debugger start in the repo.
  set_target_properties(orrery PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT orrery)
endif()

# --- textures: `cmake --build build --target textures` ------------------------
add_custom_target(textures
  COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/scripts/fetch_textures.cmake
  COMMENT "Downloading planet textures into assets/textures")

# --- install / package: exe + shaders (+ textures if downloaded) -------------
install(TARGETS orrery RUNTIME DESTINATION .)
install(DIRECTORY shaders DESTINATION .)
install(DIRECTORY assets DESTINATION . OPTIONAL)
install(FILES README.md LICENSE DESTINATION .)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "ultima-orrery")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME "ultima-orrery-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-x86_64")
include(CPack)

# --- tests ------------------------------------------------------------------
enable_testing()
add_executable(orrery_tests tests/test_main.cpp tests/test_kepler.cpp tests/test_ephemeris.cpp tests/test_scale.cpp tests/test_trails.cpp src/sim/trails.cpp)
target_link_libraries(orrery_tests PRIVATE orrery_astro doctest::doctest)
if(MINGW)
  target_link_options(orrery_tests PRIVATE -static)
endif()
add_test(NAME orrery_tests COMMAND orrery_tests)

# --- compiler flags (after all targets exist) ---------------------------------
if(MSVC)
  foreach(t orrery orrery_astro orrery_tests)
    target_compile_options(${t} PRIVATE /W3 /utf-8 /permissive- /Zc:__cplusplus)
    target_compile_definitions(${t} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
  endforeach()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(orrery PRIVATE -Wall -Wextra)
  target_compile_options(orrery_astro PRIVATE -Wall -Wextra)
endif()
