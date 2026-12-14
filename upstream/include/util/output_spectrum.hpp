#pragma once

#include <fftw3.h>
#include <pulse/glib-mainloop.h>
#include <pulse/pulseaudio.h>
#include <sigc++/sigc++.h>

#include <array>
#include <memory>

namespace waybar::util {

class SpectrumAnalyzer {
 public:
  static constexpr unsigned samples = 1024;
  static constexpr unsigned bands = 16;
  SpectrumAnalyzer();
  ~SpectrumAnalyzer();
  SpectrumAnalyzer(const SpectrumAnalyzer&) = delete;
  SpectrumAnalyzer& operator=(const SpectrumAnalyzer&) = delete;

  // A null buffer represents a hole in the audio stream.
  bool push(const float* data, size_t count);
  void clear();
  std::array<float, bands> levels{};

 private:
  unsigned used_ = 0;
  float window_[samples];
  float input_[samples];
  fftwf_complex output_[samples / 2 + 1];
  fftwf_plan plan_;
};

class AudioSpectrum {
 public:
  enum class Source { Output, Input };
  static std::shared_ptr<AudioSpectrum> acquire(Source source);
  ~AudioSpectrum();
  AudioSpectrum(const AudioSpectrum&) = delete;
  AudioSpectrum& operator=(const AudioSpectrum&) = delete;
  const auto& levels() const { return analyzer_.levels; }
  sigc::signal<void> changed;

 private:
  explicit AudioSpectrum(Source source);
  void startStream(const char* device);
  void connectMonitor();
  void disconnectMonitor();
  void retry();
  void read();

  const Source source_;
  SpectrumAnalyzer analyzer_;
  sigc::connection silence_;
  pa_glib_mainloop* loop_;
  pa_context* context_ = nullptr;
  pa_stream* stream_ = nullptr;
  sigc::connection retry_;
};

}  // namespace waybar::util
