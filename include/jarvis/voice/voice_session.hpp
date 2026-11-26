#pragma once
#include <chrono>
#include <cstddef>
#include <atomic>
#include <vector>
namespace jarvis::voice {
enum class VoiceState { Stopped, Idle, WakeDetected, Listening, Processing, CommandReady, Responding, Error };
class VoiceSession {
public:
 VoiceSession() = default;
 bool transition(VoiceState next) noexcept;
 VoiceState state() const noexcept { return state_.load(std::memory_order_acquire); }
 bool append(const float* samples,std::size_t count,std::size_t maximum_samples);
 const std::vector<float>& samples() const noexcept { return samples_; }
 void clear() noexcept { samples_.clear(); has_voice_=false; started_=false; }
 void start() noexcept;
 void mark_voice() noexcept { last_voice_=std::chrono::steady_clock::now(); has_voice_=true; }
 bool silence_expired(unsigned timeout_ms) const noexcept;
 bool has_voice() const noexcept { return has_voice_; }
private:
 std::atomic<VoiceState> state_{VoiceState::Stopped};
 std::vector<float> samples_;
 std::chrono::steady_clock::time_point last_voice_{};
 std::chrono::steady_clock::time_point started_at_{};
 bool has_voice_=false;
 bool started_=false;
};
}
