#pragma once
#include "util/ink_label.hpp"

namespace waybar::util {
// A natural-width readout with a stable baseline and unscaled glyphs.
class StableReadout : public InkLabel {
 public:
  void setReference(const std::string& reference) {
    reference_=reference;
    setOpticalAlign(true);
    queue_resize();
  }
 protected:
  std::string verticalReferenceMarkup() const override {
    return reference_.empty() ? std::string{} : "<span font_features=\"tnum=1\">"+reference_+"</span>";
  }
  bool fitAllocationWidth() const override { return false; }
 private:
  std::string reference_;
};
}
