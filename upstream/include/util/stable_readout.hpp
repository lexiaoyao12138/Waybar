#pragma once
#include "util/ink_label.hpp"

namespace waybar::util {
// A compact ink label with a stable drawing width. InkLabel fits the actual
// drawing to this width, rather than adding empty alignment slots around it.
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
  void get_preferred_width_vfunc(int& minimum,int& natural) const override {
    if(reference_.empty()) {InkLabel::get_preferred_width_vfunc(minimum,natural);return;}
    auto* layout=pango_layout_copy(const_cast<PangoLayout*>(get_layout()->gobj()));
    pango_layout_set_width(layout,-1);
    auto markup="<span font_features=\"tnum=1\">"+reference_+"</span>";
    pango_layout_set_markup(layout,markup.c_str(),-1);
    PangoRectangle ink;pango_layout_get_pixel_extents(layout,&ink,nullptr);
    auto style=get_style_context();
    auto padding=style->get_padding(style->get_state());
    auto border=style->get_border(style->get_state());
    minimum=natural=ink.width+padding.get_left()+padding.get_right()+border.get_left()+border.get_right();
    g_object_unref(layout);
  }
 private:
  std::string reference_;
};
}
