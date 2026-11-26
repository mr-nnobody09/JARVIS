#pragma once

#include "jarvis/voice/voice_input_manager.hpp"

#include <filesystem>
#include <memory>

namespace jarvis::voice {

struct SherpaKeywordConfig {
    std::filesystem::path model_directory;
    std::filesystem::path keywords_file;
    std::string wake_phrase = "Hey Jarvis";
    unsigned cpu_threads = 1;
    float keywords_score = 1.5F;
};

// Optional native CPU wake-word adapter. Build with JARVIS_VOICE_ENABLE_SHERPA_KWS.
// The model directory must contain the English GigaSpeech KWS int8 model files.
class SherpaKeywordDetector final : public IWakeWordDetector {
public:
    explicit SherpaKeywordDetector(SherpaKeywordConfig config);
    ~SherpaKeywordDetector() override;
    SherpaKeywordDetector(const SherpaKeywordDetector&) = delete;
    SherpaKeywordDetector& operator=(const SherpaKeywordDetector&) = delete;

    void set_threshold(float threshold) override;
    void set_wake_phrase(const std::string& phrase) override;
    void set_sample_rate(unsigned sample_rate) override;
    bool detect(const float* samples, std::size_t count) override;
    void reset() noexcept override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace jarvis::voice
