#include "util/ink_label.hpp"
#include <pango/pangocairo.h>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace waybar::util {
InkLabel::Raster InkLabel::rasterize(const std::string& markup) const {
  Raster r;
  r.scale = std::max(1, rasterScale());
  auto* layout = pango_layout_copy(const_cast<PangoLayout*>(get_layout()->gobj()));
  if (!markup.empty()) pango_layout_set_markup(layout, markup.c_str(), -1);
  pango_layout_set_width(layout, -1);
  pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_NONE);
  PangoRectangle ink;
  pango_layout_get_pixel_extents(layout, &ink, nullptr);
  const int guard = 4;
  r.baseline = (guard - ink.y + double(pango_layout_get_baseline(layout))/PANGO_SCALE) * r.scale;
  int w = std::max(1, (ink.width + 2 * guard) * r.scale);
  int h = std::max(1, (ink.height + 2 * guard) * r.scale);
  r.surface = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, w, h);
  auto cr = Cairo::Context::create(r.surface);
  cr->scale(r.scale, r.scale);
  // GTK supplies the current foreground, including hover/state and markup colors.
  gtk_render_layout(get_style_context()->gobj(), cr->cobj(), guard - ink.x, guard - ink.y, layout);
  g_object_unref(layout);
  r.surface->flush();
  const auto* pixels = r.surface->get_data();
  int stride = r.surface->get_stride();
  r.left = w; r.top = h;
  double weight = 0, moment = 0;
  for (int y = 0; y < h; ++y) {
    const auto* row = reinterpret_cast<const uint32_t*>(pixels + y * stride);
    for (int x = 0; x < w; ++x) {
      unsigned alpha = row[x] >> 24;
      if (alpha <= 8) continue;
      r.left = std::min(r.left, x); r.right = std::max(r.right, x);
      r.top = std::min(r.top, y); r.bottom = std::max(r.bottom, y);
      weight += alpha; moment += alpha * (y + 0.5);
    }
  }
  r.center_y = weight ? moment / weight : h / 2.0;
  return r;
}

void InkLabel::get_preferred_width_vfunc(int& minimum, int& natural) const {
  if (!optical_) { Gtk::Label::get_preferred_width_vfunc(minimum, natural); return; }
  const auto r = rasterize();
  auto style = get_style_context();
  auto padding = style->get_padding(style->get_state());
  auto border = style->get_border(style->get_state());
  minimum = natural = static_cast<int>(std::ceil(double(r.width()) / r.scale)) +
      padding.get_left() + padding.get_right() + border.get_left() + border.get_right();
}

bool InkLabel::on_draw(const Cairo::RefPtr<Cairo::Context>& cr) {
  if (!optical_) return Gtk::Label::on_draw(cr);
  auto style = get_style_context();
  int w = get_allocated_width(), h = get_allocated_height();
  style->render_background(cr, 0, 0, w, h);
  style->render_frame(cr, 0, 0, w, h);
  const auto r = rasterize();
  if (!r.width()) return true;
  const auto padding = style->get_padding(style->get_state());
  const auto border = style->get_border(style->get_state());
  const double content = w - padding.get_left() - padding.get_right() - border.get_left() - border.get_right();
  const double stretch = fitAllocationWidth() ? content * r.scale / r.width() : 1.0;
  const double x = padding.get_left() + border.get_left();
  double center = g_object_get_data(G_OBJECT(gobj()), "waybar-optical-center-bounds")
                      ? (r.top + r.bottom + 1) / 2.0
                      : r.center_y;
  const auto reference_markup = verticalReferenceMarkup();
  if (!reference_markup.empty()) {
    // Center the reference once in font coordinates, then keep its baseline for
    // every reading. The digit mix must never move the line up or down.
    const auto reference = rasterize(reference_markup);
    center = reference.center_y - reference.baseline + r.baseline;
  }
  double y = std::round(h * r.scale / 2.0 - center) / r.scale;
  cr->save();
  cr->translate(x, y);
  cr->scale(stretch / r.scale, 1.0 / r.scale);
  cr->set_source(r.surface, -r.left, 0);
  cr->paint();
  cr->restore();
  return true;
}
}
