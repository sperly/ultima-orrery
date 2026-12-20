#include "app.hpp"
#include "render/gl_util.hpp"
#include "version.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

static void usage() {
    std::puts("Ultima Orrery " ORRERY_VERSION);
    std::puts("usage: orrery [--center NAME] [--date YYYY-MM-DD] [--rate DAYS_PER_SEC] [--years N]\n"
              "              [--draw-in] [--paused] [--hide-ui] [--distance D] [--pitch DEG]\n"
              "              [--shot FILE.png [--frames N]] [--then NAME [--then-frame N]] [--info NAME] [--axes]\n"
              "              [--surface NAME [--lat DEG] [--lon DEG] [--look-at NAME] [--az DEG] [--alt DEG]\n"
              "               [--fov DEG] [--eye-height PCT]] [--version]");
}

#ifdef _WIN32
#include <windows.h>
// Built as a GUI app (no console window). When started from a terminal, reuse it for output.
static void attachParentConsole() {
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
}
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    attachParentConsole();
#endif
    LaunchOptions opt;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--center") opt.center = next();
        else if (a == "--date") opt.date = next();
        else if (a == "--rate") opt.rate = std::atof(next().c_str());
        else if (a == "--years") opt.years = std::atof(next().c_str());
        else if (a == "--draw-in") opt.drawIn = "1";
        else if (a == "--paused") opt.paused = true;
        else if (a == "--hide-ui") opt.hideUI = true;
        else if (a == "--distance") opt.distance = std::atof(next().c_str());
        else if (a == "--pitch") opt.pitchDeg = std::atof(next().c_str());
        else if (a == "--shot") opt.shot = next();
        else if (a == "--frames") opt.shotFrames = std::atoi(next().c_str());
        else if (a == "--then") opt.then = next();
        else if (a == "--info") opt.info = next();
        else if (a == "--then-frame") opt.thenFrame = std::atoi(next().c_str());
        else if (a == "--axes") opt.axes = true;
        else if (a == "--surface") opt.surface = next();
        else if (a == "--lat") opt.lat = std::atof(next().c_str());
        else if (a == "--lon") opt.lon = std::atof(next().c_str());
        else if (a == "--look-at") opt.lookAt = next();
        else if (a == "--az") opt.az = std::atof(next().c_str());
        else if (a == "--alt") opt.alt = std::atof(next().c_str());
        else if (a == "--fov") opt.fov = std::atof(next().c_str());
        else if (a == "--eye-height") opt.eyeHeight = std::atof(next().c_str());
        else if (a == "--version" || a == "-v") { std::puts("Ultima Orrery " ORRERY_VERSION); return 0; }
        else { usage(); return a == "--help" || a == "-h" ? 0 : 2; }
    }

    glfwSetErrorCallback([](int code, const char* msg) { std::fprintf(stderr, "GLFW %d: %s\n", code, msg); });
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif
    GLFWwindow* window = glfwCreateWindow(1600, 900, "Ultima Orrery " ORRERY_VERSION, nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Failed to create an OpenGL 4.5 core window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::fprintf(stderr, "Failed to load OpenGL\n");
        return 1;
    }
    render::installDebugOutput();
    std::printf("OpenGL %s on %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    // No keyboard navigation: it would capture the keyboard whenever the panel has focus (after any
    // click on it), swallowing the app hotkeys (H, Space, T, ...). Text fields still capture while typing.
    float xs = 1, ys = 1;
    glfwGetWindowContentScale(window, &xs, &ys);
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6;
    style.FrameRounding = 4;
    style.Colors[ImGuiCol_WindowBg].w = 0.82f;
    style.ScaleAllSizes(xs);
    io.FontGlobalScale = xs;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 450 core");

    App app;
    if (!app.init(window, opt)) return 1;

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window) && !app.wantsExit()) {
        glfwPollEvents();
        double now = glfwGetTime();
        double dt = now - last;
        last = now;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        app.frame(dt);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        app.afterUi();
        glfwSwapBuffers(window);
    }
    app.shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
