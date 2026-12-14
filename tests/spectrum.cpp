#include "util/output_spectrum.hpp"
#include "modules/mpris/music.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <numbers>

using waybar::util::SpectrumAnalyzer;

int main() {
  auto music = [](const char* player, const char* url, const char* type = "") {
    GVariantBuilder tags;
    g_variant_builder_init(&tags, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&tags, "{sv}", "xesam:url", g_variant_new_string(url));
    g_variant_builder_add(&tags, "{sv}", "xesam:contentType", g_variant_new_string(type));
    auto* metadata = g_variant_builder_end(&tags);
    const bool result = waybar::modules::mpris::isMusic(player, metadata);
    g_variant_unref(metadata);
    return result;
  };
  assert(music("firefox", "https://music.youtube.com/watch?v=test"));
  assert(!music("firefox", "https://www.bilibili.com/video/test"));
  assert(!music("firefox", "https://www.youtube.com/watch?v=test"));
  assert(!music("firefox", ""));
  assert(music("mpv", "file:///album/song.FLAC"));
  assert(!music("mpv", "file:///movie.mp4"));
  assert(music("spotify", "spotify:track:test"));
  assert(!music("spotify", "spotify:episode:test"));
  assert(music("unknown", "", "Music"));
  assert(!music("spotify", "", "video/mp4"));
  SpectrumAnalyzer spectrum;
  float samples[SpectrumAnalyzer::samples];
  for (const auto [bin, band] : {std::pair{5, 1}, {64, 9}, {320, 14}}) {
    spectrum.clear();
    for (unsigned i = 0; i < spectrum.samples; ++i)
      samples[i] = 0.1f * std::sin(2 * std::numbers::pi * bin * i / spectrum.samples);
    assert(!spectrum.push(samples, 137));
    assert(spectrum.push(samples + 137, spectrum.samples - 137));
    const auto& levels = spectrum.levels;
    assert(std::max_element(levels.begin(), levels.end()) == levels.begin() + band);
    assert(levels[band] > 0.8f && levels[band] < 0.9f);
    const float peak = levels[band];
    assert(spectrum.push(nullptr, spectrum.samples));
    assert(levels[band] > 0 && levels[band] < peak);
    for (int i = 0; i < 9; ++i) spectrum.push(nullptr, spectrum.samples);
    assert(*std::max_element(levels.begin(), levels.end()) == 0);
    assert(!spectrum.push(nullptr, spectrum.samples));
  }
  std::cout << "Spectrum bands, partial frames, decay and silence passed\n";
}
