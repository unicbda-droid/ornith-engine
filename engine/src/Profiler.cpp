#include "engine/Profiler.h"

Profiler& Profiler::instance() {
    static Profiler p;
    return p;
}

void Profiler::begin_frame() {
    frame_start_ = std::chrono::steady_clock::now();
    samples_.clear();
    current_sample_ = -1;
}

void Profiler::end_frame() {
    auto end = std::chrono::steady_clock::now();
    frame_ms_ = std::chrono::duration<double, std::milli>(end - frame_start_).count();

    frame_count_++;
    fps_accum_ += frame_ms_;
    if (fps_accum_ >= 1000.0) {
        fps_ = frame_count_ * 1000.0 / fps_accum_;
        frame_count_ = 0;
        fps_accum_ = 0;
    }
}

void Profiler::begin_sample(const char* name) {
    samples_.push_back({name, 0});
    current_sample_ = (int)samples_.size() - 1;
    sample_start_ = std::chrono::steady_clock::now();
}

void Profiler::end_sample() {
    if (current_sample_ < 0) return;
    auto end = std::chrono::steady_clock::now();
    samples_[current_sample_].elapsed_ms =
        std::chrono::duration<double, std::milli>(end - sample_start_).count();
    current_sample_ = -1;
}
