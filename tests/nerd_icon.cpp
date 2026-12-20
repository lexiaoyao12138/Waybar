#include "util/nerd_icon.hpp"

#include <gtkmm/main.h>

#include <cassert>
#include <cstring>

#include "util/optical_pixbuf.hpp"

int main(int argc, char** argv) {
  Gtk::Main gtk(argc, argv);
  using waybar::util::nerdIcon;
  const Gdk::RGBA color("#126ab4");
  for (int scale : {1, 2}) {
    int height = 18 * scale;
    for (auto [id, name] : {std::pair{"org.mozilla.Firefox.desktop", "firefox"},
                            {"org.telegram.TelegramDesktop", "telegram"},
                            {"Discord_status_icon_1", "discord"},
                            {"/icons/google-chrome-symbolic.svg", "chrome"},
                            {"chatgpt", "openai"},
                            {"Code", "vscode"}}) {
      auto icon = nerdIcon({id}, height, color);
      auto reference = nerdIcon({"unknown-application-123", name}, height, color);
      assert(icon && reference && icon->get_height() == height);
      assert(icon->get_byte_length() == reference->get_byte_length());
      assert(!std::memcmp(icon->get_pixels(), reference->get_pixels(), icon->get_byte_length()));
      int visible = 0;
      for (int y = 0; y < height; ++y) {
        auto row = icon->get_pixels() + y * icon->get_rowstride();
        for (int x = 0; x < icon->get_width(); ++x) {
          auto pixel = row + x * 4;
          if (pixel[3] < 128) continue;
          ++visible;
          assert(std::abs(pixel[0] - 0x12) <= 2);
          assert(std::abs(pixel[1] - 0x6a) <= 2);
          assert(std::abs(pixel[2] - 0xb4) <= 2);
        }
      }
      assert(visible > height);
      assert(waybar::util::opticalPixbuf(icon, scale)->get_width() % scale == 0);
    }
    assert(nerdIcon({"wechat"}, height, color));
    assert(!nerdIcon({"", "chrome_status_icon_1", "unknown-application-123"}, height, color));
  }
}
