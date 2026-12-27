#include "util/nerd_icon.hpp"

#include <gtkmm/main.h>

#include <cassert>
#include <cstring>

#include "util/optical_pixbuf.hpp"

static int ink(const Glib::RefPtr<Gdk::Pixbuf>& icon) {
  int alpha = 0;
  for (int y = 0; y < icon->get_height(); ++y) {
    const auto* row = icon->get_pixels() + y * icon->get_rowstride();
    for (int x = 0; x < icon->get_width(); ++x) alpha += row[x * 4 + 3];
  }
  return alpha;
}

int main(int argc, char** argv) {
  Gtk::Main gtk(argc, argv);
  using waybar::util::IconTarget;
  using waybar::util::nerdIcon;
  const Gdk::RGBA color("#126ab4");
  for (int scale : {1, 2}) {
    int height = 18 * scale;
    for (auto [id, name] : {std::pair{"org.mozilla.Firefox.desktop", "firefox"},
                            {"org.telegram.TelegramDesktop", "telegram"},
                            {"Discord_status_icon_1", "discord"},
                            {"/icons/google-chrome-symbolic.svg", "chrome"},
                            {"chatgpt", "openai"},
                            {"foot", "terminal"},
                            {"Code", "vscode"}}) {
      auto icon = nerdIcon({id}, height, color, IconTarget::Window);
      auto reference =
          nerdIcon({"unknown-application-123", name}, height, color, IconTarget::Window);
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
    const int trayHeight = 14 * scale;
    auto tray =
        nerdIcon({"chrome_status_icon_1", "", "", "ChatGPT"}, trayHeight, color, IconTarget::Tray);
    auto window = nerdIcon({"openai"}, trayHeight, color, IconTarget::Window);
    assert(tray && window && tray->get_width() == window->get_width());
    assert(tray->get_height() == trayHeight && ink(tray) > ink(window));
    const auto* middle = tray->get_pixels() + trayHeight / 2 * tray->get_rowstride();
    assert(middle[tray->get_width() / 2 * 4 + 3] == 0);
    auto wechat = nerdIcon({"wechat"}, trayHeight, color, IconTarget::Tray);
    auto original = nerdIcon({"wechat"}, trayHeight, color, IconTarget::Window);
    assert(wechat && original && ink(wechat) == ink(original));
    assert(!nerdIcon({"", "chrome_status_icon_1", "unknown-application-123"}, height, color,
                     IconTarget::Tray));
  }
}
