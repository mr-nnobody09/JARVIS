#include "jarvis/voice/audio_buffer.hpp"
#include <algorithm>
#include <stdexcept>
namespace jarvis::voice {
AudioBuffer::AudioBuffer(std::size_t capacity) : data_(capacity) {
 if (capacity < 2) throw std::invalid_argument("audio buffer capacity must be at least 2");
}
std::size_t AudioBuffer::write(const float* samples, std::size_t count) noexcept {
 const auto head=head_.load(std::memory_order_relaxed), tail=tail_.load(std::memory_order_acquire);
 const auto written=std::min(data_.size()-(head-tail),count);
 for(std::size_t i=0;i<written;++i) data_[(head+i)%data_.size()]=samples[i];
 head_.store(head+written,std::memory_order_release);
 dropped_.fetch_add(count-written,std::memory_order_relaxed);
 return written;
}
std::size_t AudioBuffer::read(float* out,std::size_t count) noexcept {
 const auto tail=tail_.load(std::memory_order_relaxed), head=head_.load(std::memory_order_acquire);
 const auto n=std::min(head-tail,count);
 for(std::size_t i=0;i<n;++i) out[i]=data_[(tail+i)%data_.size()];
 tail_.store(tail+n,std::memory_order_release);
 return n;
}
std::size_t AudioBuffer::available() const noexcept {
 return head_.load(std::memory_order_acquire)-tail_.load(std::memory_order_acquire);
}
void AudioBuffer::clear() noexcept { tail_.store(head_.load(std::memory_order_acquire),std::memory_order_release); }
}
