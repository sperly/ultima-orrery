#include "io/capture.hpp"
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <glad/glad.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8
#include <stb_image_write.h>

#ifdef _WIN32
#define ORRERY_POPEN _popen
#define ORRERY_PCLOSE _pclose
#define ORRERY_NULL_DEVICE "NUL"
#define ORRERY_PIPE_MODE "wb"   // binary: no CRLF translation of pixel data
#else
#define ORRERY_POPEN popen
#define ORRERY_PCLOSE pclose
#define ORRERY_NULL_DEVICE "/dev/null"
#define ORRERY_PIPE_MODE "w"
#endif

namespace io {

namespace fs = std::filesystem;

static std::string stamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d_%H%M%S", &tm);
    return buf;
}

bool Capture::ffmpegAvailable() {
    static int cached = -1;
    if (cached < 0) cached = std::system("ffmpeg -version > " ORRERY_NULL_DEVICE " 2>&1") == 0 ? 1 : 0;
    return cached == 1;
}

void Capture::read(int w, int h) {
    pixels_.resize(size_t(w) * size_t(h) * 3);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels_.data());
}

std::string Capture::screenshot(int w, int h, const std::string& target) {
    std::string path = target.empty() ? "captures/orrery_" + stamp() + ".png" : target;
    fs::path dir = fs::path(path).parent_path();
    if (!dir.empty()) fs::create_directories(dir);
    read(w, h);
    stbi_flip_vertically_on_write(1);
    if (!stbi_write_png(path.c_str(), w, h, 3, pixels_.data(), w * 3)) return {};
    return path;
}

bool Capture::start(int w, int h, double fps, bool useFfmpeg) {
    stop();
    fs::create_directories("captures");
    w_ = w;
    h_ = h;
    frames_ = 0;
    if (useFfmpeg && ffmpegAvailable()) {
        output_ = "captures/orrery_" + stamp() + ".mp4";
        char cmd[1024];
        std::snprintf(cmd, sizeof cmd,
                      "ffmpeg -loglevel error -y -f rawvideo -pixel_format rgb24 -video_size %dx%d -framerate %g -i - "
                      "-vf \"vflip,crop=trunc(iw/2)*2:trunc(ih/2)*2\" -c:v libx264 -preset medium -crf 18 "
                      "-pix_fmt yuv420p \"%s\"",
                      w, h, fps, output_.c_str());
        pipe_ = ORRERY_POPEN(cmd, ORRERY_PIPE_MODE);
        if (!pipe_) return false;
    } else {
        output_ = "captures/seq_" + stamp();
        fs::create_directories(output_);
    }
    recording_ = true;
    return true;
}

void Capture::frame(int w, int h) {
    if (!recording_) return;
    if (w != w_ || h != h_) { stop(); return; }   // size changed: end the clip cleanly
    read(w, h);
    if (pipe_) {
        fwrite(pixels_.data(), 1, pixels_.size(), pipe_);
    } else {
        char name[64];
        std::snprintf(name, sizeof name, "/frame_%05d.png", frames_);
        stbi_flip_vertically_on_write(1);
        stbi_write_png((output_ + name).c_str(), w, h, 3, pixels_.data(), w * 3);
    }
    ++frames_;
}

void Capture::stop() {
    if (pipe_) {
        ORRERY_PCLOSE(pipe_);
        pipe_ = nullptr;
    }
    recording_ = false;
}

} // namespace io
