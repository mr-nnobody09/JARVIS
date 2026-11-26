#include "jarvis/voice/voice_config.hpp"
#include <cmath>
#include <stdexcept>
namespace jarvis::voice {
void VoiceConfig::validate() const {
 if(wake_phrase.empty()) throw std::invalid_argument("wake_phrase cannot be empty");
 if(!std::isfinite(wake_threshold)||wake_threshold<0||wake_threshold>1) throw std::invalid_argument("wake_threshold must be between 0 and 1");
 if(sample_rate!=16000&&sample_rate!=32000&&sample_rate!=48000) throw std::invalid_argument("sample_rate must be 16000, 32000, or 48000 Hz");
 if(!std::isfinite(vad_threshold)||vad_threshold<0||vad_threshold>1) throw std::invalid_argument("vad_threshold must be between 0 and 1");
 if(silence_timeout_ms<200||silence_timeout_ms>5000) throw std::invalid_argument("silence_timeout_ms must be between 200 and 5000");
 if(max_command_duration_ms<1000||max_command_duration_ms>120000) throw std::invalid_argument("max_command_duration_ms must be between 1000 and 120000");
 if(inference_threads==0||inference_threads>64) throw std::invalid_argument("inference_threads must be between 1 and 64");
 if(max_buffer_seconds==0||max_buffer_seconds>120) throw std::invalid_argument("max_buffer_seconds must be between 1 and 120");
}
}
