#pragma once

#include <atomic>
#include <thread>

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    void SetEnabled(bool enabled);
    bool IsEnabled() const { return enabled_.load(); }
    void Toggle() { SetEnabled(!IsEnabled()); }

    void SetTension(float alert01);
    void TriggerBlinkSound();

private:
    void Run();

    std::atomic<bool> enabled_{false};
    std::atomic<bool> running_{false};
    std::atomic<float> tension_{0.0f};
    std::atomic<float> blinkPulse_{0.0f};
    std::thread worker_;
};
