#pragma once
#include "jarvis/voice/voice_config.hpp"
#include "jarvis/voice/voice_session.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <vector>
namespace jarvis::voice {
struct Transcription { std::string text; std::string language; };
struct AudioFrame { std::vector<float> samples; };
class IAudioCapture {
public:
 virtual ~IAudioCapture()=default;
 virtual void start(unsigned sample_rate,const std::string& device_id)=0;
 virtual bool read(AudioFrame& frame,unsigned timeout_ms)=0;
 virtual void stop() noexcept=0;
 // Drop frames captured while inference or response handling was in progress.
 virtual void discard_pending() noexcept {}
};
class IWakeWordDetector {
public:
 virtual ~IWakeWordDetector()=default;
 virtual void set_wake_phrase(const std::string& phrase) { (void)phrase; }
 virtual void set_threshold(float threshold) { (void)threshold; }
 virtual void set_sample_rate(unsigned sample_rate) { (void)sample_rate; }
 virtual bool detect(const float* samples,std::size_t count)=0;
 virtual void reset() noexcept=0;
};
class IVoiceActivityDetector {
public:
 virtual ~IVoiceActivityDetector()=default;
 virtual bool is_speech(const float* samples,std::size_t count,float threshold)=0;
};
class ISpeechRecognizer {
public:
 virtual ~ISpeechRecognizer()=default;
 virtual Transcription transcribe(const std::vector<float>& audio,unsigned sample_rate,const std::string& language)=0;
};
// Implement this sink with Jarvis's existing Event Bus when integrating the core.
class IVoiceEventSink {
public:
 virtual ~IVoiceEventSink()=default;
 virtual void on_state_changed(VoiceState state)=0;
 virtual void on_transcription(const Transcription& result)=0;
 virtual void on_error(const std::string& message)=0;
};
// run() belongs on a dedicated worker thread; it performs no UI-thread inference.
class VoiceInputManager {
public:
 VoiceInputManager(VoiceConfig config,std::unique_ptr<IAudioCapture> capture,
   std::unique_ptr<IWakeWordDetector> wake,std::unique_ptr<IVoiceActivityDetector> vad,
   std::unique_ptr<ISpeechRecognizer> recognizer,std::shared_ptr<IVoiceEventSink> events);
 ~VoiceInputManager();
 void run(const std::atomic<bool>& stop_requested);
 VoiceState state() const noexcept { return session_.state(); }
private:
 void set_state(VoiceState next);
 VoiceConfig config_;
 std::unique_ptr<IAudioCapture> capture_;
 std::unique_ptr<IWakeWordDetector> wake_;
 std::unique_ptr<IVoiceActivityDetector> vad_;
 std::unique_ptr<ISpeechRecognizer> recognizer_;
 std::shared_ptr<IVoiceEventSink> events_;
 VoiceSession session_;
};
}
