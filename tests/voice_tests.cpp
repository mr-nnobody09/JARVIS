#include "jarvis/voice/audio_buffer.hpp"
#include "jarvis/voice/voice_config.hpp"
#include "jarvis/voice/voice_session.hpp"
#include "jarvis/voice/voice_input_manager.hpp"
#include <atomic>
#include <cassert>
#include <deque>
#include <stdexcept>
#include <thread>
using namespace jarvis::voice;
namespace {
class FakeCapture final:public IAudioCapture {
public:
 void start(unsigned,const std::string&)override{if(fail_start)throw std::runtime_error("no microphone");}
 bool read(AudioFrame& f,unsigned)override {
  if(frames.empty()){running->store(true);return false;}
  f=frames.front();frames.pop_front();
  if(!f.samples.empty()&&f.samples.front()==0.0F)std::this_thread::sleep_for(std::chrono::milliseconds(220));
  if(frames.empty())running->store(true);
  return true;
 }
 void stop()noexcept override{}
 std::deque<AudioFrame> frames;std::atomic<bool>* running=nullptr;bool fail_start=false;
};
class Wake final:public IWakeWordDetector {
public:void set_wake_phrase(const std::string& value)override{phrase=value;}
 void set_threshold(float value)override{threshold=value;}
 void set_sample_rate(unsigned value)override{sample_rate=value;}
 bool detect(const float*,std::size_t)override{return calls++==0;}void reset()noexcept override{}
 int calls=0;std::string phrase;float threshold=-1;unsigned sample_rate=0;
};
class Vad final:public IVoiceActivityDetector {
public:bool is_speech(const float*,std::size_t,float)override{return calls++==0;}int calls=0;
};
class Stt final:public ISpeechRecognizer {
public:Transcription transcribe(const std::vector<float>& a,unsigned,const std::string& lang)override{
  seen=a;return {"नमस्ते Jarvis",lang=="auto"?"hi":lang};}
 std::vector<float> seen;
};
class Events final:public IVoiceEventSink {
public:void on_state_changed(VoiceState s)override{states.push_back(s);}
 void on_transcription(const Transcription& t)override{result=t;}
 void on_error(const std::string& message)override{error=message;}
 std::vector<VoiceState> states;Transcription result;std::string error;
};
}
int main(){
 AudioBuffer b(4);const float in[]={1,2,3,4,5};assert(b.write(in,5)==4);assert(b.available()==4);assert(b.dropped_samples()==1);
 float out[3]{};assert(b.read(out,3)==3);assert(out[0]==1&&out[2]==3);assert(b.write(in+4,1)==1);float rest[2]{};assert(b.read(rest,2)==2);assert(rest[0]==4&&rest[1]==5);
 VoiceConfig config;config.validate();config.wake_threshold=2;try{config.validate();assert(false);}catch(const std::invalid_argument&){}
 config.wake_threshold=0.5F;
 VoiceSession session;assert(!session.transition(VoiceState::Listening));assert(session.transition(VoiceState::Idle));assert(session.transition(VoiceState::WakeDetected));assert(session.transition(VoiceState::Listening));assert(session.transition(VoiceState::Processing));assert(session.transition(VoiceState::CommandReady));assert(session.transition(VoiceState::Responding));assert(session.transition(VoiceState::Idle));
 std::atomic<bool> stop{false};auto cap=std::make_unique<FakeCapture>();cap->running=&stop;
 cap->frames.push_back({{0.1F,0.2F}});cap->frames.push_back({{0.3F,0.4F}});cap->frames.push_back({{0.0F,0.0F}});
 auto stt=std::make_unique<Stt>();auto* stt_ptr=stt.get();auto events=std::make_shared<Events>();auto* event_ptr=events.get();
 config.enabled=true;config.silence_timeout_ms=200;auto wake=std::make_unique<Wake>();auto* wake_ptr=wake.get();
 VoiceInputManager manager(config,std::move(cap),std::move(wake),std::make_unique<Vad>(),std::move(stt),events);manager.run(stop);
 assert(event_ptr->result.text=="नमस्ते Jarvis");assert(event_ptr->result.language=="hi");assert(stt_ptr->seen.size()==6); // wake frame plus two command frames
 assert(event_ptr->states.front()==VoiceState::Idle);assert(event_ptr->states.back()==VoiceState::Stopped);
 assert(wake_ptr->phrase==config.wake_phrase);assert(wake_ptr->threshold==config.wake_threshold);assert(wake_ptr->sample_rate==config.sample_rate);
 auto bad_capture=std::make_unique<FakeCapture>();bad_capture->fail_start=true;
 auto* bad_capture_ptr=bad_capture.get();auto failure_events=std::make_shared<Events>();auto* failure_ptr=failure_events.get();
 VoiceInputManager recovering(config,std::move(bad_capture),std::make_unique<Wake>(),std::make_unique<Vad>(),std::make_unique<Stt>(),failure_events);
 std::atomic<bool> keep_running{false};recovering.run(keep_running);assert(recovering.state()==VoiceState::Error);assert(failure_ptr->error=="no microphone");
 bad_capture_ptr->fail_start=false;keep_running.store(true);recovering.run(keep_running);
 assert(recovering.state()==VoiceState::Stopped);
}
