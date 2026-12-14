#include "util/output_spectrum.hpp"

#include <glibmm/main.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace waybar::util {

SpectrumAnalyzer::SpectrumAnalyzer() {
  plan_ = fftwf_plan_dft_r2c_1d(samples, input_, output_, FFTW_ESTIMATE);
  if (!plan_) throw std::runtime_error("Cannot create output spectrum FFT");
  for (unsigned i = 0; i < samples; ++i) {
    window_[i] = 0.5f - 0.5f * std::cos(2 * std::numbers::pi_v<float> * i / samples);
  }
}

SpectrumAnalyzer::~SpectrumAnalyzer() { fftwf_destroy_plan(plan_); }

void SpectrumAnalyzer::clear() {
  used_ = 0;
  levels.fill(0);
}

bool SpectrumAnalyzer::push(const float* data, size_t count) {
  bool changed = false;
  for (size_t i = 0; i < count; ++i) {
    input_[used_] = data ? data[i] * window_[used_] : 0;
    if (++used_ < samples) continue;
    used_ = 0;
    fftwf_execute(plan_);
    // At 24 kHz each bin spans 23.44 Hz. Widen bands toward the treble.
    constexpr unsigned edges[bands + 1] = {2,  4,  6,   8,   11,  15,  21,  29, 40,
                                           55, 76, 104, 143, 196, 270, 372, 512};
    for (unsigned b = 0; b < bands; ++b) {
      float peak = 0;
      for (unsigned k = edges[b]; k < edges[b + 1]; ++k) {
        const auto& z = output_[k];
        peak = std::max(peak, z[0] * z[0] + z[1] * z[1]);
      }
      // Hann-windowed sine amplitude is N/4. Map -72..-12 dBFS to the bar height.
      const float db = 10 * std::log10(std::max(peak * 16 / (samples * samples), 1e-9f));
      const float target = std::clamp((db + 72) / 60, 0.f, 1.f);
      const float next = std::max(target, levels[b] - 0.12f);
      changed |= next != levels[b];
      levels[b] = next;
    }
  }
  return changed;
}

std::shared_ptr<AudioSpectrum> AudioSpectrum::acquire(Source source) {
  static std::weak_ptr<AudioSpectrum> input, output;
  auto& monitor = source == Source::Input ? input : output;
  auto shared = monitor.lock();
  if (!shared) {
    shared.reset(new AudioSpectrum(source));
    monitor = shared;
  }
  return shared;
}

AudioSpectrum::AudioSpectrum(Source source)
    : source_(source), loop_(pa_glib_mainloop_new(nullptr)) {
  connectMonitor();
}

AudioSpectrum::~AudioSpectrum() {
  disconnectMonitor();
  pa_glib_mainloop_free(loop_);
}

void AudioSpectrum::disconnectMonitor() {
  silence_.disconnect();
  retry_.disconnect();
  if (stream_) {
    pa_stream_set_state_callback(stream_, nullptr, nullptr);
    pa_stream_set_read_callback(stream_, nullptr, nullptr);
    pa_stream_disconnect(stream_);
    pa_stream_unref(stream_);
    stream_ = nullptr;
  }
  if (context_) {
    pa_context_set_subscribe_callback(context_, nullptr, nullptr);
    pa_context_set_state_callback(context_, nullptr, nullptr);
    pa_context_disconnect(context_);
    pa_context_unref(context_);
    context_ = nullptr;
  }
  analyzer_.clear();
}

void AudioSpectrum::retry() {
  if (retry_.connected()) return;
  analyzer_.clear();
  changed.emit();
  retry_ = Glib::signal_timeout().connect_seconds(
      [this] {
        disconnectMonitor();
        connectMonitor();
        return false;
      },
      3);
}

// PulseAudio callbacks run on GTK's GLib context. No polling or worker process.
void AudioSpectrum::connectMonitor() {
  context_ =
      pa_context_new(pa_glib_mainloop_get_api(loop_),
                     source_ == Source::Input ? "Waybar input spectrum" : "Waybar output spectrum");
  if (!context_) return retry();
  pa_context_set_state_callback(
      context_,
      [](pa_context* context, void* data) {
        auto& self = *static_cast<AudioSpectrum*>(data);
        const auto state = pa_context_get_state(context);
        if (!PA_CONTEXT_IS_GOOD(state)) return self.retry();
        if (state != PA_CONTEXT_READY) return;
        pa_context_set_subscribe_callback(
            context,
            [](pa_context*, pa_subscription_event_type_t, uint32_t, void* owner) {
              static_cast<AudioSpectrum*>(owner)->retry();
            },
            data);
        if (auto* subscription =
                pa_context_subscribe(context, PA_SUBSCRIPTION_MASK_SERVER, nullptr, nullptr))
          pa_operation_unref(subscription);
        if (self.source_ == Source::Output) return self.startStream("@DEFAULT_MONITOR@");
        auto* query = pa_context_get_source_info_by_name(
            context, "@DEFAULT_SOURCE@",
            [](pa_context*, const pa_source_info* info, int end, void* owner) {
              auto& capture = *static_cast<AudioSpectrum*>(owner);
              if (end != 0) {
                if (!capture.stream_) capture.retry();
                return;
              }
              if (info && info->monitor_of_sink == PA_INVALID_INDEX)
                capture.startStream(info->name);
            },
            data);
        if (!query) return self.retry();
        pa_operation_unref(query);
      },
      this);
  if (pa_context_connect(context_, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) < 0) retry();
}

void AudioSpectrum::startStream(const char* device) {
  const pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, 24000, 1};
  auto* stream = stream_ = pa_stream_new(
      context_, source_ == Source::Input ? "Input spectrum" : "Output spectrum", &spec, nullptr);
  if (!stream) return retry();
  pa_stream_set_state_callback(
      stream,
      [](pa_stream* s, void* owner) {
        if (!PA_STREAM_IS_GOOD(pa_stream_get_state(s))) static_cast<AudioSpectrum*>(owner)->retry();
      },
      this);
  pa_stream_set_read_callback(
      stream, [](pa_stream*, size_t, void* owner) { static_cast<AudioSpectrum*>(owner)->read(); },
      this);
  const pa_buffer_attr attr{UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX,
                            SpectrumAnalyzer::samples * sizeof(float)};
  if (pa_stream_connect_record(
          stream, device, &attr,
          static_cast<pa_stream_flags_t>(PA_STREAM_ADJUST_LATENCY | PA_STREAM_DONT_MOVE)) < 0)
    retry();
}

void AudioSpectrum::read() {
  const void* data;
  size_t bytes;
  if (pa_stream_peek(stream_, &data, &bytes) < 0) return retry();
  if (!bytes) return;
  if (analyzer_.push(static_cast<const float*>(data), bytes / sizeof(float))) changed.emit();
  if (pa_stream_drop(stream_) < 0) return retry();
  silence_.disconnect();
  silence_ = Glib::signal_timeout().connect(
      [this] {
        analyzer_.clear();
        changed.emit();
        return false;
      },
      200);
}

}  // namespace waybar::util
