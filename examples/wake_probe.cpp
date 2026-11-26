#include "jarvis/voice/miniaudio_capture.hpp"
#include "jarvis/voice/sherpa_keyword_detector.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>

int main(int argc, char** argv) {
    if (argc < 3 || argc > 5) {
        std::cerr << "Usage: jarvis_wake_probe <model-directory> <keywords-file> [microphone-name] [threshold]\n";
        return 2;
    }

    const std::string microphone = argc >= 4 ? argv[3] : "";
    const float threshold = argc >= 5 ? std::strtof(argv[4], nullptr) : 0.25F;

    try {
        jarvis::voice::SherpaKeywordConfig kws_config;
        kws_config.model_directory = argv[1];
        kws_config.keywords_file = argv[2];
        jarvis::voice::SherpaKeywordDetector detector(std::move(kws_config));
        detector.set_wake_phrase("Hey Jarvis");
        detector.set_sample_rate(16000);
        detector.set_threshold(threshold);

        jarvis::voice::MiniaudioAudioCapture capture;
        capture.start(16000, microphone);
        std::cout << "Listening locally for Hey Jarvis for 30 seconds. No audio is saved.\n";

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        jarvis::voice::AudioFrame frame;
        while (std::chrono::steady_clock::now() < deadline) {
            if (!capture.read(frame, 100)) continue;
            if (detector.detect(frame.samples.data(), frame.samples.size())) {
                capture.stop();
                std::cout << "Hey Jarvis detected.\n";
                return 0;
            }
        }
        capture.stop();
        std::cout << "No wake phrase detected. Check mic level, keyword file, and threshold.\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Wake-word check failed: " << error.what() << '\n';
        return 2;
    }
}
