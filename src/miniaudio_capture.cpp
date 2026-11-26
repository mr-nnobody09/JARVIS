#ifndef NOMINMAX
#define NOMINMAX
#endif
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_IMPLEMENTATION
#include "../third_party/miniaudio/miniaudio.h"

#include "jarvis/voice/audio_buffer.hpp"
#include "jarvis/voice/miniaudio_capture.hpp"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace jarvis::voice {

struct MiniaudioAudioCapture::Impl {
    ma_context context{};
    ma_device device{};
    bool context_initialized = false;
    bool device_initialized = false;
    std::atomic<bool> running{false};
    std::unique_ptr<AudioBuffer> buffer;
    unsigned sample_rate = 0;

    static void callback(ma_device* device, void*, const void* input, ma_uint32 frames) {
        auto* self = static_cast<Impl*>(device->pUserData);
        if (input != nullptr && self->buffer) {
            self->buffer->write(static_cast<const float*>(input), frames);
        }
    }

    void release() noexcept {
        running.store(false, std::memory_order_release);
        if (device_initialized) {
            ma_device_uninit(&device);
            device_initialized = false;
        }
        if (context_initialized) {
            ma_context_uninit(&context);
            context_initialized = false;
        }
        buffer.reset();
        sample_rate = 0;
    }

    ~Impl() { release(); }
};

MiniaudioAudioCapture::MiniaudioAudioCapture() : impl_(std::make_unique<Impl>()) {}
MiniaudioAudioCapture::~MiniaudioAudioCapture() { stop(); }

std::vector<std::string> MiniaudioAudioCapture::list_devices() {
    ma_context context{};
    auto result = ma_context_init(nullptr, 0, nullptr, &context);
    if (result != MA_SUCCESS) {
        throw std::runtime_error(std::string("audio context initialization failed: ") + ma_result_description(result));
    }
    ma_device_info* devices = nullptr;
    ma_uint32 count = 0;
    result = ma_context_get_devices(&context, nullptr, nullptr, &devices, &count);
    std::vector<std::string> names;
    if (result == MA_SUCCESS) {
        names.reserve(count);
        for (ma_uint32 i = 0; i < count; ++i) names.emplace_back(devices[i].name);
    }
    ma_context_uninit(&context);
    if (result != MA_SUCCESS) {
        throw std::runtime_error(std::string("microphone enumeration failed: ") + ma_result_description(result));
    }
    return names;
}

void MiniaudioAudioCapture::start(unsigned sample_rate, const std::string& device_name) {
    stop();
    if (sample_rate != 16000 && sample_rate != 32000 && sample_rate != 48000) {
        throw std::invalid_argument("miniaudio capture supports 16000, 32000, or 48000 Hz");
    }

    auto& state = *impl_;
    auto result = ma_context_init(nullptr, 0, nullptr, &state.context);
    if (result != MA_SUCCESS) {
        throw std::runtime_error(std::string("audio context initialization failed: ") + ma_result_description(result));
    }
    state.context_initialized = true;

    ma_device_id* selected_id = nullptr;
    ma_device_info* capture_devices = nullptr;
    ma_uint32 capture_count = 0;
    result = ma_context_get_devices(&state.context, nullptr, nullptr, &capture_devices, &capture_count);
    if (result != MA_SUCCESS) {
        state.release();
        throw std::runtime_error(std::string("microphone enumeration failed: ") + ma_result_description(result));
    }
    if (!device_name.empty()) {
        for (ma_uint32 i = 0; i < capture_count; ++i) {
            if (device_name == capture_devices[i].name) {
                selected_id = &capture_devices[i].id;
                break;
            }
        }
        if (selected_id == nullptr) {
            state.release();
            throw std::runtime_error("selected microphone was not found: " + device_name);
        }
    }

    state.buffer = std::make_unique<AudioBuffer>(static_cast<std::size_t>(sample_rate) * 2);
    state.sample_rate = sample_rate;
    auto config = ma_device_config_init(ma_device_type_capture);
    config.capture.pDeviceID = selected_id;
    config.capture.format = ma_format_f32;
    config.capture.channels = 1;
    config.sampleRate = sample_rate;
    config.periodSizeInMilliseconds = 20;
    config.dataCallback = &Impl::callback;
    config.pUserData = &state;

    result = ma_device_init(&state.context, &config, &state.device);
    if (result != MA_SUCCESS) {
        state.release();
        throw std::runtime_error(std::string("microphone initialization failed: ") + ma_result_description(result));
    }
    state.device_initialized = true;
    result = ma_device_start(&state.device);
    if (result != MA_SUCCESS) {
        state.release();
        throw std::runtime_error(std::string("microphone start failed: ") + ma_result_description(result));
    }
    state.running.store(true, std::memory_order_release);
}

bool MiniaudioAudioCapture::read(AudioFrame& frame, unsigned timeout_ms) {
    auto& state = *impl_;
    if (!state.running.load(std::memory_order_acquire) || !state.buffer) return false;
    const auto target = state.sample_rate / 50U;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (state.buffer->available() < target) {
        if (!state.running.load(std::memory_order_acquire)) return false;
        if (std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto available = state.buffer->available();
    const auto target_size = static_cast<std::size_t>(target);
    const auto count = available < target_size ? available : target_size;
    frame.samples.resize(count);
    const auto read_count = state.buffer->read(frame.samples.data(), count);
    frame.samples.resize(read_count);
    return read_count != 0;
}

void MiniaudioAudioCapture::stop() noexcept {
    if (impl_) impl_->release();
}

void MiniaudioAudioCapture::discard_pending() noexcept {
    if (impl_ && impl_->buffer) impl_->buffer->clear();
}

} // namespace jarvis::voice
