#pragma once
#include <gtkmm/drawingarea.h>

#include "util/output_spectrum.hpp"

namespace waybar::modules::mpris {
class Spectrum : public Gtk::DrawingArea {
 public:
  explicit Spectrum(int width);
  void setPlaying(bool playing);

 private:
  bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override;
  std::shared_ptr<util::AudioSpectrum> spectrum_;
  sigc::connection changed_;
};
}  // namespace waybar::modules::mpris
