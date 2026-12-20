#pragma once

#include <gdkmm/pixbuf.h>
#include <gdkmm/rgba.h>

#include <initializer_list>
#include <string_view>

namespace waybar::util {
Glib::RefPtr<Gdk::Pixbuf> nerdIcon(std::initializer_list<std::string_view> identifiers, int height,
                                   const Gdk::RGBA& color);
}
