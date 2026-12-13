#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace io {

// Screenshots and frame-sequence / video recording of the default framebuffer.
class Capture {
public:
    ~Capture() { stop(); }

    // Returns the written path (empty on failure). Default path: captures/orrery_<time>.png
    std::string screenshot(int w, int h, const std::string& path = {});

    // Start recording. With ffmpeg, frames are piped to an mp4; otherwise a PNG sequence is written.
    bool start(int w, int h, double fps, bool useFfmpeg);
    void frame(int w, int h);   // grab the current framebuffer
    void stop();

    bool recording() const { return recording_; }
    int frames() const { return frames_; }
    const std::string& output() const { return output_; }
    static bool ffmpegAvailable();

private:
    void read(int w, int h);
    std::vector<unsigned char> pixels_;
    bool recording_ = false;
    FILE* pipe_ = nullptr;
    int w_ = 0, h_ = 0, frames_ = 0;
    std::string output_;
};

} // namespace io
