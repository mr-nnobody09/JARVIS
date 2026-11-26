#include "jarvis/voice/voice_input_manager.hpp"
#include <algorithm>
#include <stdexcept>
namespace jarvis::voice {
VoiceInputManager::VoiceInputManager(VoiceConfig c,std::unique_ptr<IAudioCapture> audio,
 std::unique_ptr<IWakeWordDetector> wake,std::unique_ptr<IVoiceActivityDetector> vad,
 std::unique_ptr<ISpeechRecognizer> stt,std::shared_ptr<IVoiceEventSink> events)
 :config_(std::move(c)),capture_(std::move(audio)),wake_(std::move(wake)),vad_(std::move(vad)),
 recognizer_(std::move(stt)),events_(std::move(events)) {
 config_.validate();
 if(!capture_||!wake_||!vad_||!recognizer_||!events_) throw std::invalid_argument("voice dependencies must not be null");
 wake_->set_wake_phrase(config_.wake_phrase);
 wake_->set_sample_rate(config_.sample_rate);
 wake_->set_threshold(config_.wake_threshold);
}
VoiceInputManager::~VoiceInputManager(){capture_->stop();}
void VoiceInputManager::set_state(VoiceState s) {
 if(!session_.transition(s)) throw std::logic_error("invalid voice state transition");
 events_->on_state_changed(s);
}
void VoiceInputManager::run(const std::atomic<bool>& stop) {
 if(!config_.enabled) return;
 try {
  capture_->start(config_.sample_rate,config_.microphone_id);
  set_state(VoiceState::Idle);
  AudioFrame frame;
  const auto max_ms=std::min<std::size_t>(config_.max_command_duration_ms,config_.max_buffer_seconds*1000);
  const auto max_samples=static_cast<std::size_t>(config_.sample_rate)*max_ms/1000;
  while(!stop.load(std::memory_order_relaxed)) {
   if(!capture_->read(frame,100)||frame.samples.empty()) continue;
   if(session_.state()==VoiceState::Idle) {
    // Retain the detector frame as pre-roll so post-wake speech isn't thrown away.
    if(!wake_->detect(frame.samples.data(),frame.samples.size())) continue;
    set_state(VoiceState::WakeDetected);
    session_.clear();
    session_.start();
    session_.append(frame.samples.data(),frame.samples.size(),max_samples);
    wake_->reset();
    set_state(VoiceState::Listening);
    continue;
   }
   if(session_.state()!=VoiceState::Listening) continue;
   if(vad_->is_speech(frame.samples.data(),frame.samples.size(),config_.vad_threshold)) session_.mark_voice();
   session_.append(frame.samples.data(),frame.samples.size(),max_samples);
   const bool limit=session_.samples().size()>=max_samples;
   if(!limit&&!session_.silence_expired(config_.silence_timeout_ms)) continue;
   if(!session_.has_voice()||session_.samples().empty()) {
    session_.clear(); set_state(VoiceState::Idle); continue;
   }
   set_state(VoiceState::Processing);
   const auto result=recognizer_->transcribe(session_.samples(),config_.sample_rate,config_.language);
   if(!result.text.empty()) {
    set_state(VoiceState::CommandReady);
    events_->on_transcription(result);
    set_state(VoiceState::Responding);
   }
   capture_->discard_pending();
   session_.clear(); wake_->reset(); set_state(VoiceState::Idle);
  }
  capture_->stop(); session_.clear(); wake_->reset(); set_state(VoiceState::Stopped);
 } catch(const std::exception& e) {
  capture_->stop(); session_.clear(); wake_->reset();
  if(session_.state()!=VoiceState::Error) set_state(VoiceState::Error);
  events_->on_error(e.what());
 }
}
}
