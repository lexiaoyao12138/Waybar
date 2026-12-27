#pragma once

#include <gdkmm/pixbuf.h>
#include <gdkmm/rgba.h>

#include <initializer_list>
#include <string_view>

namespace waybar::util {
enum class IconTarget { Window, Tray, Taskbar };

Glib::RefPtr<Gdk::Pixbuf> nerdIcon(std::initializer_list<std::string_view> identifiers, int height,
                                   const Gdk::RGBA& color, IconTarget target);
}  // namespace waybar::util
