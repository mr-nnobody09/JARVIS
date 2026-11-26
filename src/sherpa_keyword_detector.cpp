#include "jarvis/voice/sherpa_keyword_detector.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include <sherpa-onnx/c-api/c-api.h>

namespace jarvis::voice {

struct SherpaKeywordDetector::Impl {
    SherpaKeywordConfig config;
    float threshold = 0.5F;
    unsigned sample_rate = 16000;
    const SherpaOnnxKeywordSpotter* spotter = nullptr;
    const SherpaOnnxOnlineStream* stream = nullptr;

    explicit Impl(SherpaKeywordConfig c) : config(std::move(c)) {
        if (config.cpu_threads == 0 || config.cpu_threads > 64) {
            throw std::invalid_argument("KWS cpu_threads must be between 1 and 64");
        }
        if (config.model_directory.empty() || config.keywords_file.empty()) {
            throw std::invalid_argument("KWS model directory and keyword file are required");
        }
        if (config.wake_phrase.empty()) {
            throw std::invalid_argument("KWS wake phrase cannot be empty");
        }
    }

    ~Impl() { release(); }

    void release() noexcept {
        if (stream) SherpaOnnxDestroyOnlineStream(stream);
        stream = nullptr;
        if (spotter) SherpaOnnxDestroyKeywordSpotter(spotter);
        spotter = nullptr;
    }

    void initialize() {
        release();
        const auto model = config.model_directory;
        const auto encoder = (model / "encoder-epoch-12-avg-2-chunk-16-left-64.int8.onnx").string();
        const auto decoder = (model / "decoder-epoch-12-avg-2-chunk-16-left-64.int8.onnx").string();
        const auto joiner = (model / "joiner-epoch-12-avg-2-chunk-16-left-64.int8.onnx").string();
        const auto tokens = (model / "tokens.txt").string();
        const auto keywords = config.keywords_file.string();

        SherpaOnnxKeywordSpotterConfig c{};
        c.feat_config.sample_rate = 16000;
        c.feat_config.feature_dim = 80;
        c.model_config.transducer.encoder = encoder.c_str();
        c.model_config.transducer.decoder = decoder.c_str();
        c.model_config.transducer.joiner = joiner.c_str();
        c.model_config.tokens = tokens.c_str();
        c.model_config.provider = "cpu";
        c.model_config.num_threads = static_cast<int32_t>(config.cpu_threads);
        c.model_config.debug = 0;
        c.keywords_file = keywords.c_str();
        c.max_active_paths = 4;
        c.keywords_score = config.keywords_score;
        c.keywords_threshold = threshold;
        spotter = SherpaOnnxCreateKeywordSpotter(&c);
        if (!spotter) throw std::runtime_error("Sherpa-ONNX could not initialize the KWS model");
        stream = SherpaOnnxCreateKeywordStream(spotter);
        if (!stream) {
            release();
            throw std::runtime_error("Sherpa-ONNX could not create a KWS stream");
        }
    }
};

SherpaKeywordDetector::SherpaKeywordDetector(SherpaKeywordConfig config)
    : impl_(std::make_unique<Impl>(std::move(config))) {}

SherpaKeywordDetector::~SherpaKeywordDetector() = default;

void SherpaKeywordDetector::set_threshold(float threshold) {
    if (!std::isfinite(threshold) || threshold < 0.0F || threshold > 1.0F) {
        throw std::invalid_argument("KWS threshold must be between 0 and 1");
    }
    if (impl_->spotter && impl_->threshold == threshold) return;
    impl_->threshold = threshold;
    impl_->initialize();
}

void SherpaKeywordDetector::set_wake_phrase(const std::string& phrase) {
    if (phrase != impl_->config.wake_phrase) {
        throw std::invalid_argument("Sherpa KWS keyword file must be regenerated for the configured wake phrase");
    }
}

void SherpaKeywordDetector::set_sample_rate(unsigned sample_rate) {
    if (sample_rate != 16000) {
        throw std::invalid_argument("Sherpa KWS requires 16000 Hz audio");
    }
    impl_->sample_rate = sample_rate;
}

bool SherpaKeywordDetector::detect(const float* samples, std::size_t count) {
    if (!impl_->spotter || !impl_->stream) {
        throw std::logic_error("KWS threshold must be configured before detection");
    }
    if (samples == nullptr && count != 0) throw std::invalid_argument("audio samples cannot be null");
    if (count == 0) return false;
    if (count > static_cast<std::size_t>(std::numeric_limits<int32_t>::max())) {
        throw std::length_error("audio frame is too large for sherpa-onnx");
    }

    SherpaOnnxOnlineStreamAcceptWaveform(impl_->stream, static_cast<int32_t>(impl_->sample_rate), samples,
                                          static_cast<int32_t>(count));
    while (SherpaOnnxIsKeywordStreamReady(impl_->spotter, impl_->stream)) {
        SherpaOnnxDecodeKeywordStream(impl_->spotter, impl_->stream);
        const auto* result = SherpaOnnxGetKeywordResult(impl_->spotter, impl_->stream);
        const bool detected = result != nullptr && result->keyword != nullptr && result->keyword[0] != '\0';
        SherpaOnnxDestroyKeywordResult(result);
        if (detected) {
            SherpaOnnxResetKeywordStream(impl_->spotter, impl_->stream);
            return true;
        }
    }
    return false;
}

void SherpaKeywordDetector::reset() noexcept {
    if (impl_->spotter && impl_->stream) SherpaOnnxResetKeywordStream(impl_->spotter, impl_->stream);
}

} // namespace jarvis::voice
