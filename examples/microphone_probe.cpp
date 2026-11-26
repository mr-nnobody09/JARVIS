#include "jarvis/voice/miniaudio_capture.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    jarvis::voice::MiniaudioAudioCapture capture;
    if (argc > 1 && std::string(argv[1]) == "--list-devices") {
        try {
            const auto names = capture.list_devices();
            if (names.empty()) {
                std::cout << "No microphone input devices found.\n";
                return 2;
            }
            for (std::size_t i = 0; i < names.size(); ++i) {
                std::cout << i + 1 << ". " << names[i] << '\n';
            }
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Microphone enumeration failed: " << error.what() << '\n';
            return 2;
        }
    }
    const std::string device = argc > 1 ? argv[1] : "";
    try {
        capture.start(16000, device);
        std::cout << "Microphone active for 5 seconds. Speak normally to check input levels.\n";
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        std::size_t samples_seen = 0;
        float peak = 0.0F;
        double squares = 0.0;
        jarvis::voice::AudioFrame frame;
        while (std::chrono::steady_clock::now() < end) {
            if (!capture.read(frame, 100)) continue;
            for (const float sample : frame.samples) {
                peak = std::max(peak, std::abs(sample));
                squares += static_cast<double>(sample) * sample;
            }
            samples_seen += frame.samples.size();
        }
        capture.stop();
        if (samples_seen == 0) {
            std::cerr << "No audio frames received. Check the selected device and microphone permission.\n";
            return 2;
        }
        const double rms = std::sqrt(squares / static_cast<double>(samples_seen));
        std::cout << "Received " << samples_seen << " samples. Peak=" << peak << ", RMS=" << rms << '\n';
        if (peak < 0.005F) {
            std::cout << "Input is nearly silent. Check the mic mute switch, input level, and device selection.\n";
            return 1;
        }
        std::cout << "Microphone input looks active. No audio was written to disk.\n";
        return 0;
    } catch (const std::exception& error) {
        capture.stop();
        std::cerr << "Microphone check failed: " << error.what() << '\n';
        return 2;
    }
}
