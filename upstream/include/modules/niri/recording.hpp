#pragma once
#include <array>

#include "AModule.hpp"
#include "bar.hpp"
#include "modules/niri/backend.hpp"
#ifdef HAVE_MPRIS_SPECTRUM
#include "util/output_spectrum.hpp"
#endif

namespace waybar::modules::niri {
class Recording : public AModule, public EventHandler {
 public:
  Recording(const std::string&, const Bar&, const Json::Value&);
  ~Recording() override;
  void update() override;

 private:
  void onEvent(const Json::Value&) override;
  void setup(Gtk::Window&, const char*, int, int);
  void position();
  void hover(bool);
  bool stop(GdkEventButton*);
  bool animate();
  bool draw(const Cairo::RefPtr<Cairo::Context>&);
  bool drawHint(const Cairo::RefPtr<Cairo::Context>&);

  const Bar& bar_;
  RecordingState state_;
  Gtk::Window pill_, hint_;
  sigc::connection animation_, clock_;
  bool pending_ = false;
  std::array<float, 12> heights_{};
#ifdef HAVE_MPRIS_SPECTRUM
  std::shared_ptr<util::AudioSpectrum> spectrum_;
#endif
};
}  // namespace waybar::modules::niri
