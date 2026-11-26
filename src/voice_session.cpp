#include "jarvis/voice/voice_session.hpp"
#include <algorithm>
namespace jarvis::voice {
bool VoiceSession::transition(VoiceState next) noexcept {
 const auto s=state_.load(std::memory_order_relaxed);
 const bool ok=(s==VoiceState::Stopped&&(next==VoiceState::Idle||next==VoiceState::Error))||
 (s==VoiceState::Idle&&(next==VoiceState::WakeDetected||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::WakeDetected&&(next==VoiceState::Listening||next==VoiceState::Idle||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::Listening&&(next==VoiceState::Processing||next==VoiceState::Idle||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::Processing&&(next==VoiceState::CommandReady||next==VoiceState::Idle||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::CommandReady&&(next==VoiceState::Responding||next==VoiceState::Idle||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::Responding&&(next==VoiceState::Idle||next==VoiceState::Stopped||next==VoiceState::Error))||
 (s==VoiceState::Error&&(next==VoiceState::Idle||next==VoiceState::Stopped));
 if(ok) state_.store(next,std::memory_order_release);
 return ok;
}
bool VoiceSession::append(const float* p,std::size_t n,std::size_t maximum) {
 const auto accepted=std::min(n,maximum-std::min(maximum,samples_.size()));
 samples_.insert(samples_.end(),p,p+accepted); return accepted==n;
}
void VoiceSession::start() noexcept { started_at_=std::chrono::steady_clock::now(); started_=true; }
bool VoiceSession::silence_expired(unsigned ms) const noexcept {
 const auto since=has_voice_?last_voice_:started_at_;
 return started_&&std::chrono::steady_clock::now()-since>=std::chrono::milliseconds(ms);
}
}
