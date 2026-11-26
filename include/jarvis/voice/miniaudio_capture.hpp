#pragma once

#include "jarvis/voice/voice_input_manager.hpp"
#include <memory>
#include <string>
#include <vector>

namespace jarvis::voice {

// Local microphone capture through miniaudio. device_id is the exact device
// name returned by miniaudio; an empty string selects the OS default input.
class MiniaudioAudioCapture final : public IAudioCapture {
public:
    MiniaudioAudioCapture();
    ~MiniaudioAudioCapture() override;
    MiniaudioAudioCapture(const MiniaudioAudioCapture&) = delete;
    MiniaudioAudioCapture& operator=(const MiniaudioAudioCapture&) = delete;

    void start(unsigned sample_rate, const std::string& device_id) override;
    bool read(AudioFrame& frame, unsigned timeout_ms) override;
    void stop() noexcept override;
    void discard_pending() noexcept override;
    static std::vector<std::string> list_devices();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jarvis::voice
