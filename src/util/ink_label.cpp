#include "util/ink_label.hpp"
#include <pango/pangocairo.h>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace waybar::util {
namespace {
int volumeLevel(const std::string& text) {
  if (text == "") return 0;
  if (text == "") return 1;
  if (text == "") return 2;
  if (text == "") return 3;
  return -1;
}

void drawVolume(const Cairo::RefPtr<Cairo::Context>& cr, const Gdk::RGBA& color, int level) {
  cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(), color.get_alpha());
  cr->set_line_join(Cairo::LINE_JOIN_ROUND);
  cr->set_line_width(1.4);
  cr->move_to(0.7, 5);
  cr->line_to(3.2, 5);
  cr->line_to(7, 1.8);
  cr->line_to(7, 13.2);
  cr->line_to(3.2, 10);
  cr->line_to(0.7, 10);
  cr->close_path();
  cr->fill_preserve();
  cr->stroke();

  cr->set_line_cap(Cairo::LINE_CAP_ROUND);
  cr->set_line_width(1.6);
  for (int i = 0; i < 3; ++i) {
    if (i == level) {
      cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(),
                         color.get_alpha() * 0.35);
    }
    cr->arc(7, 7.5, 4.2 + 3 * i, -0.66, 0.66);
    cr->stroke();
  }
}
}  // namespace

PangoLayout* InkLabel::readoutLayout(const std::string& markup) const {
  auto* layout = pango_layout_copy(const_cast<PangoLayout*>(get_layout()->gobj()));
  if (!markup.empty()) pango_layout_set_markup(layout, markup.c_str(), -1);
  pango_layout_set_width(layout, -1);
  pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_NONE);
  if (fixed_) {
    auto* existing = pango_layout_get_attributes(layout);
    auto* attrs = existing ? pango_attr_list_copy(existing) : pango_attr_list_new();
    pango_attr_list_change(attrs, pango_attr_font_features_new("tnum=1"));
    pango_layout_set_attributes(layout, attrs);
    pango_attr_list_unref(attrs);
  }
  return layout;
}

int InkLabel::fixedWidth() const {
  int width = 0;
  const auto measure = [&](const std::string& sample) {
    auto* layout = readoutLayout(sample);
    int logical_width;
    pango_layout_get_pixel_size(layout, &logical_width, nullptr);
    // A suffix can paint beyond its advance (e.g. SF Pro's percent sign at 1x).
    // Reserve that ink as well so fixing the allocation never clips the glyph.
    PangoRectangle ink;
    pango_layout_get_pixel_extents(layout, &ink, nullptr);
    logical_width = std::max(logical_width, ink.width);
    width = std::max(width, logical_width);
    g_object_unref(layout);
  };
  if (samples_.empty()) measure({});
  else for (const auto& sample : samples_) measure(sample);
  return width;
}

InkLabel::Raster InkLabel::rasterize(const std::string& markup, bool reference_digits) const {
  Raster r;
  r.scale = std::max(1, rasterScale());
  auto* layout = readoutLayout(markup);
  std::string text = pango_layout_get_text(layout);
  if (reference_digits) {
    for (auto& c : text) if (c >= '0' && c <= '9') c = '8';
    pango_layout_set_text(layout, text.c_str(), -1);
  }
  PangoRectangle ink;
  pango_layout_get_pixel_extents(layout, &ink, nullptr);
  const int level = get_name() == "custom-audio" ? volumeLevel(text) : -1;
  if (level >= 0) {
    auto* context = pango_layout_get_context(layout);
    const auto* font = pango_context_get_font_description(context);
    double size = pango_font_description_get_size(font) / double(PANGO_SCALE);
    if (!pango_font_description_get_size_is_absolute(font)) {
      const double dpi = pango_cairo_context_get_resolution(context);
      size *= (dpi > 0 ? dpi : 96) / 72;
    }
    ink.height = std::max(1, int(std::lround(size)));
    ink.width = std::lround(ink.height * 18.0 / 15);
  }
  const int guard = 4;
  auto split = separator_.empty() ? text.find(' ') : text.find(separator_);
  if (split == std::string::npos && separator_.empty()) split = text.find(':');
  if (split != std::string::npos) {
    PangoRectangle pos;
    pango_layout_index_to_pos(layout, split, &pos);
    // Percent readouts put spare width before the suffix, never through its ink.
    const int offset = text[split] == '%' ? 0 : text[split] == ':' ? pos.width : pos.width / 2;
    r.split = (guard - ink.x + double(pos.x + offset) / PANGO_SCALE) * r.scale;
  }
  r.baseline = (guard - ink.y + double(pango_layout_get_baseline(layout))/PANGO_SCALE) * r.scale;
  int w = std::max(1, (ink.width + 2 * guard) * r.scale);
  int h = std::max(1, (ink.height + 2 * guard) * r.scale);
  r.surface = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, w, h);
  auto cr = Cairo::Context::create(r.surface);
  cr->scale(r.scale, r.scale);
  // GTK supplies the current foreground, including hover/state and markup colors.
  if (level >= 0) {
    auto style = get_style_context();
    cr->translate(guard, guard);
    cr->scale(ink.width / 18.0, ink.height / 15.0);
    drawVolume(cr, style->get_color(style->get_state()), level);
  } else {
    gtk_render_layout(get_style_context()->gobj(), cr->cobj(), guard - ink.x, guard - ink.y, layout);
  }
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
  r.center_y = level >= 0 || !weight ? h / 2.0 : moment / weight;
  return r;
}

void InkLabel::get_preferred_width_vfunc(int& minimum, int& natural) const {
  if (!optical_) { Gtk::Label::get_preferred_width_vfunc(minimum, natural); return; }
  const auto r = rasterize();
  auto style = get_style_context();
  auto padding = style->get_padding(style->get_state());
  auto border = style->get_border(style->get_state());
  minimum = natural = (fixed_ ? fixedWidth() : static_cast<int>(std::ceil(double(r.width()) / r.scale))) +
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
  const double stretch = !fixed_ && fitAllocationWidth() ? content * r.scale / r.width() : 1.0;
  const double x = padding.get_left() + border.get_left();
  double center = g_object_get_data(G_OBJECT(gobj()), "waybar-optical-center-bounds")
                      ? (r.top + r.bottom + 1) / 2.0
                      : r.center_y;
  const auto reference_markup = verticalReferenceMarkup();
  if (!reference_markup.empty() || fixed_) {
    // Center the reference once in font coordinates, then keep its baseline for
    // every reading. The digit mix must never move the line up or down.
    const auto reference = rasterize(reference_markup, reference_markup.empty());
    center = reference.center_y - reference.baseline + r.baseline;
  }
  double y = std::round(h * r.scale / 2.0 - center) / r.scale;
  cr->save();
  cr->translate(x, y);
  cr->scale(stretch / r.scale, 1.0 / r.scale);
  const double extra = content * r.scale - r.width();
  if (fixed_ && r.split >= r.left && r.split <= r.right && extra >= 0) {
    // Move the two halves apart without stretching a single glyph. Whitespace
    // (or the space after the clock colon) holds the extra width, so neighboring
    // icons retain their exact visible gaps at both ends of the readout.
    const double split = std::round(r.split - r.left);
    cr->save();
    cr->rectangle(0, 0, split, r.surface->get_height()); cr->clip();
    cr->set_source(r.surface, -r.left, 0); cr->paint();
    cr->restore();
    cr->save();
    cr->rectangle(split + extra, 0, r.width() - split, r.surface->get_height()); cr->clip();
    cr->set_source(r.surface, extra - r.left, 0); cr->paint();
    cr->restore();
  } else {
    cr->set_source(r.surface, -r.left, 0);
    cr->paint();
  }
  cr->restore();
  return true;
}
}
