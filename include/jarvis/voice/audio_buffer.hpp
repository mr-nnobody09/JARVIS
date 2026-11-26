#pragma once
#include <atomic>
#include <cstddef>
#include <vector>
namespace jarvis::voice {
// Single-producer/single-consumer ring. Overflow drops newest samples.
class AudioBuffer {
public:
 explicit AudioBuffer(std::size_t capacity);
 AudioBuffer(const AudioBuffer&) = delete;
 AudioBuffer& operator=(const AudioBuffer&) = delete;
 std::size_t write(const float* samples, std::size_t count) noexcept;
 std::size_t read(float* destination, std::size_t count) noexcept;
 std::size_t available() const noexcept;
 std::size_t capacity() const noexcept { return data_.size(); }
 std::size_t dropped_samples() const noexcept { return dropped_.load(); }
 void clear() noexcept;
private:
 std::vector<float> data_;
 alignas(64) std::atomic<std::size_t> head_{0}, tail_{0};
 std::atomic<std::size_t> dropped_{0};
};
}
