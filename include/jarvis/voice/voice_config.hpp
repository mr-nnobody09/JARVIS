#pragma once
#include <cstddef>
#include <string>
namespace jarvis::voice {
struct VoiceConfig {
 bool enabled=false;
 std::string wake_phrase="Hey Jarvis";
 float wake_threshold=0.25F;
 std::string microphone_id;
 unsigned sample_rate=16000;
 std::string language="auto";
 float vad_threshold=0.5F;
 unsigned silence_timeout_ms=900;
 unsigned max_command_duration_ms=15000;
 std::string whisper_model="models/ggml-base.bin";
 unsigned inference_threads=4;
 bool use_gpu=false;
 bool offline_only=true;
 std::size_t max_buffer_seconds=20;
 void validate() const;
};
}
