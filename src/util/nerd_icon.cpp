#include "util/nerd_icon.hpp"

#include <cairomm/context.h>
#include <gdk/gdk.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <unordered_map>

namespace waybar::util {
namespace {
std::string appName(std::string_view id) {
  if (id.empty() || id.size() > 256) return {};
  id.remove_prefix(id.find_last_of('/') + 1);
  std::string name(id);
  std::transform(name.begin(), name.end(), name.begin(), g_ascii_tolower);
  for (std::string_view suffix : {".desktop", ".svg", ".png", ".xpm", "-symbolic"}) {
    if (name.ends_with(suffix)) name.resize(name.size() - suffix.size());
  }
  if (name.starts_with("chrome_status_icon_")) return {};
  if (auto pos = name.find("_status_icon_"); pos != std::string::npos) name.resize(pos);
  if (name.find('.') != name.rfind('.')) name.erase(0, name.rfind('.') + 1);
  if (name == "telegramdesktop" || name == "telegram-desktop") return "telegram";
  if (name == "google-chrome" || name == "google-chrome-stable") return "chrome";
  if (name == "foot" || name == "footclient") return "terminal";
  if (name == "chatgpt") return "openai";
  if (name == "code" || name == "visual-studio-code") return "vscode";
  if (name == "firefox-esr") return "firefox";
  std::replace(name.begin(), name.end(), '-', '_');
  return name;
}

class IconFont {
 public:
  IconFont(const IconFont&) = delete;
  IconFont& operator=(const IconFont&) = delete;

  IconFont() {
    auto* context = pango_font_map_create_context(pango_cairo_font_map_get_default());
    auto* desc = pango_font_description_from_string(
        "Symbols Nerd Font,JetBrainsMono Nerd Font Propo,FiraCode Nerd Font 96");
    font_ = pango_context_load_font(context, desc);
    pango_font_description_free(desc);
    g_object_unref(context);
  }

  ~IconFont() { g_clear_object(&font_); }

  Glib::RefPtr<Gdk::Pixbuf> render(const std::string& name, int height, const Gdk::RGBA& color,
                                   IconTarget target) {
    if (!font_ || name.empty()) return {};
    if (glyphs_.size() >= 512) glyphs_.clear();
    auto [it, inserted] = glyphs_.try_emplace(name, 0);
    if (inserted) it->second = lookup(name);
    if (!it->second) return {};

    auto* font = pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font_));
    if (!font) return {};
    cairo_glyph_t glyph{it->second, 0, 0};
    cairo_text_extents_t bounds;
    cairo_scaled_font_glyph_extents(font, &glyph, 1, &bounds);
    if (bounds.height <= 0 || bounds.width <= 0 || bounds.width > 4 * bounds.height) return {};
    const bool square = target == IconTarget::Taskbar;
    const int width =
        square ? height
               : std::max(1, static_cast<int>(std::round(height * bounds.width / bounds.height)));
    auto surface = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, width, height);
    auto cr = Cairo::Context::create(surface);
    const double stroke = target == IconTarget::Tray && name == "openai" ? bounds.height / 32 : 0;
    if (square) {
      cairo_set_scaled_font(cr->cobj(), font);
      cairo_glyph_path(cr->cobj(), &glyph, 1);
      double left, top, right, bottom;
      cr->get_path_extents(left, top, right, bottom);
      if (right <= left || bottom <= top) return {};
      const std::unique_ptr<Cairo::Path> outline(cr->copy_path());
      cr->begin_new_path();
      const double scale = height / std::max(right - left, bottom - top);
      cr->translate(width / 2.0, height / 2.0);
      cr->scale(scale, scale);
      cr->translate(-(left + right) / 2, -(top + bottom) / 2);
      cr->append_path(*outline);
    } else {
      cr->scale(width / (bounds.width + stroke), height / (bounds.height + stroke));
      cr->translate(stroke / 2 - bounds.x_bearing, stroke / 2 - bounds.y_bearing);
      cairo_set_scaled_font(cr->cobj(), font);
      cairo_glyph_path(cr->cobj(), &glyph, 1);
    }
    if (stroke > 0) {
      cr->push_group();
      cr->set_source_rgb(color.get_red(), color.get_green(), color.get_blue());
      cr->set_line_width(stroke);
      cr->set_line_join(Cairo::LINE_JOIN_ROUND);
      cr->fill_preserve();
      cr->stroke();
      cr->pop_group_to_source();
      cr->paint_with_alpha(color.get_alpha());
    } else {
      cr->set_source_rgba(color.get_red(), color.get_green(), color.get_blue(), color.get_alpha());
      cr->fill();
    }
    return Glib::wrap(gdk_pixbuf_get_from_surface(surface->cobj(), 0, 0, width, height));
  }

 private:
  unsigned lookup(const std::string& name) const {
    auto* font = pango_font_get_hb_font(font_);
    for (auto prefix : {"fa-", "md-", "dev-", "cod-", "seti-", "linux-"}) {
      unsigned glyph = 0;
      if (hb_font_get_glyph_from_name(font, (prefix + name).c_str(), -1, &glyph) && glyph)
        return glyph;
    }
    return 0;
  }

  PangoFont* font_;
  std::unordered_map<std::string, unsigned> glyphs_;
};
}  // namespace

Glib::RefPtr<Gdk::Pixbuf> nerdIcon(std::initializer_list<std::string_view> identifiers, int height,
                                   const Gdk::RGBA& color, IconTarget target) {
  if (height <= 0 || height > 512) return {};
  static IconFont font;
  for (auto id : identifiers) {
    if (auto icon = font.render(appName(id), height, color, target)) return icon;
  }
  return {};
}
}  // namespace waybar::util
