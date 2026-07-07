#pragma once
#include <string>
#include <vector>
#include <chrono>

struct ProfileSample {
    std::string name;
    double elapsed_ms = 0;
};

class Profiler {
public:
    static Profiler& instance();

    void begin_frame();
    void end_frame();

    void begin_sample(const char* name);
    void end_sample();

    double fps() const { return fps_; }
    double frame_ms() const { return frame_ms_; }
    double gpu_ms() const { return gpu_ms_; }
    void set_gpu_ms(double ms) { gpu_ms_ = ms; }

    const std::vector<ProfileSample>& samples() const { return samples_; }

private:
    Profiler() = default;
    double fps_ = 0;
    double frame_ms_ = 0;
    double gpu_ms_ = 0;
    int frame_count_ = 0;
    double fps_accum_ = 0;
    std::vector<ProfileSample> samples_;
    std::chrono::steady_clock::time_point frame_start_;
    std::chrono::steady_clock::time_point sample_start_;
    int current_sample_ = -1;
};
