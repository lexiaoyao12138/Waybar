#pragma once

#include <gtkmm/label.h>

namespace waybar::util {
// Opt-in label whose horizontal request is its painted ink, rather than font advances.
// Vertical placement uses the alpha-weighted optical center, independently per label.
class InkLabel : public Gtk::Label {
 public:
  void setOpticalAlign(bool enabled) { optical_ = enabled; queue_resize(); queue_draw(); }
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
    int width() const { return right < left ? 0 : right - left + 1; }
  };
  Raster rasterize(const std::string& markup = {}) const;
  bool optical_ = false;
};
}
