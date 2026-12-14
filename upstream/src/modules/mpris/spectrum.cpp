#include "modules/mpris/spectrum.hpp"

#include <gtkmm/stylecontext.h>

namespace waybar::modules::mpris {
Spectrum::Spectrum(int width) {
  set_has_window(false);
  set_name("mpris-spectrum");
  set_size_request(width, -1);
  get_style_context()->add_class("paused");
}

void Spectrum::setPlaying(bool playing) {
  if (playing == bool(spectrum_)) return;
  if (playing) {
    get_style_context()->remove_class("paused");
    spectrum_ = util::AudioSpectrum::acquire(util::AudioSpectrum::Source::Output);
    changed_ = spectrum_->changed.connect(sigc::mem_fun(*this, &Spectrum::queue_draw));
  } else {
    get_style_context()->add_class("paused");
    changed_.disconnect();
    spectrum_.reset();
  }
  queue_draw();
}

bool Spectrum::on_draw(const Cairo::RefPtr<Cairo::Context>& cr) {
  const auto style = get_style_context();
  const auto color = style->get_color(style->get_state());
  cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(), color.get_alpha());
  const double step = get_allocated_width() / (util::SpectrumAnalyzer::bands - 0.5);
  cr->set_line_width(step / 2);
  cr->set_line_cap(Cairo::LINE_CAP_ROUND);
  const double center = get_allocated_height() / 2.0;
  for (unsigned i = 0; i < util::SpectrumAnalyzer::bands; ++i) {
    const double x = step * (i + 0.25);
    const double height = spectrum_ ? spectrum_->levels()[i] * 7 : 0;
    cr->move_to(x, center - height);
    cr->line_to(x, center + height);
  }
  cr->stroke();
  return true;
}

}  // namespace waybar::modules::mpris
