#pragma once

#include <gtkmm/label.h>
#include <vector>

namespace waybar::util {
// Opt-in label whose horizontal request is its painted ink, rather than font advances.
// Vertical placement uses the alpha-weighted optical center, independently per label.
class InkLabel : public Gtk::Label {
 public:
  void setOpticalAlign(bool enabled) { optical_ = enabled; queue_resize(); queue_draw(); }
  // Keep both painted edges fixed; absorb spare width inside a text separator.
  // Empty samples use the current format's tabular advances (e.g. a clock).
  void setFixedReadout(const std::vector<std::string>& samples = {},
                       const std::string& separator = {}) {
    optical_ = true; fixed_ = true; samples_ = samples; separator_ = separator;
    queue_resize(); queue_draw();
  }
 protected:
  virtual int rasterScale() const { return get_scale_factor(); }
  virtual std::string verticalReferenceMarkup() const { return {}; }
  virtual bool fitAllocationWidth() const { return true; }
  void get_preferred_width_vfunc(int& minimum, int& natural) const override;
  bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override;
 private:
  struct Raster {
    Cairo::RefPtr<Cairo::ImageSurface> surface;
    int left = 0, top = 0, right = -1, bottom = -1;
    double center_y = 0;
    double baseline = 0;
    int scale = 1;
    double split = -1;
    int width() const { return right < left ? 0 : right - left + 1; }
  };
  Raster rasterize(const std::string& markup = {}, bool reference_digits = false) const;
  PangoLayout* readoutLayout(const std::string& markup = {}) const;
  int fixedWidth() const;
  bool optical_ = false;
  bool fixed_ = false;
  std::vector<std::string> samples_;
  std::string separator_;
};
}
