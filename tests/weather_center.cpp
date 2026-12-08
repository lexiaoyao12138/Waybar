#include "util/ink_label.hpp"
#include <gtkmm.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

class TestLabel : public waybar::util::InkLabel {
protected:
  int rasterScale() const override {
    const char *value = std::getenv("GDK_SCALE");
    return value ? std::max(1, std::atoi(value)) : 1;
  }
};

int main(int argc, char **argv) {
  Gtk::Main app(argc, argv);
  const int scale = std::getenv("GDK_SCALE") ? std::max(1, std::atoi(std::getenv("GDK_SCALE"))) : 1;
  auto css = Gtk::CssProvider::create();
  css->load_from_data("* { background: transparent; color: white; border: none; padding: 0; margin: 0; min-width: 0; min-height: 0; font-family: 'JetBrainsMono Nerd Font Propo'; font-size: 18px; font-weight: normal; }");
  Gtk::StyleContext::add_provider_for_screen(Gdk::Screen::get_default(), css, GTK_STYLE_PROVIDER_PRIORITY_USER);
  const std::vector<std::string> icons = {"", "", "", "", "", "\ue313", "\ue346", "", "", "", ""};
  bool passed = true;
  for (bool bounds : {false, true}) {
    Gtk::OffscreenWindow window;
    Gtk::Box row(Gtk::ORIENTATION_HORIZONTAL, 8);
    std::vector<std::unique_ptr<TestLabel>> labels;
    for (const auto &icon : icons) {
      auto label = std::make_unique<TestLabel>();
      label->setOpticalAlign(true);
      if (bounds) g_object_set_data(G_OBJECT(label->gobj()), "waybar-optical-center-bounds", GINT_TO_POINTER(1));
      // Custom-module updates replace their CSS classes on every reading.
      // The alignment must survive that replacement.
      label->get_style_context()->add_class("old-weather-state");
      for (const auto &name : label->get_style_context()->list_classes())
        label->get_style_context()->remove_class(name);
      label->set_text(icon);
      row.pack_start(*label, false, false);
      labels.push_back(std::move(label));
    }
    window.add(row);
    window.set_default_size(-1, 32);
    window.show_all();
    while (Gtk::Main::events_pending()) Gtk::Main::iteration(false);
    for (size_t i = 0; i < labels.size(); ++i) {
      auto &label = *labels[i];
      const int width = label.get_allocated_width() * scale;
      const int height = label.get_allocated_height() * scale;
      auto surface = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, width, height);
      auto cr = Cairo::Context::create(surface);
      cr->scale(scale, scale);
      gtk_widget_draw(GTK_WIDGET(label.gobj()), cr->cobj());
      surface->flush();
      int top = height, bottom = -1;
      double sum = 0, moment = 0;
      for (int y = 0; y < height; ++y) {
        const auto *pixels = reinterpret_cast<const uint32_t *>(surface->get_data() + y * surface->get_stride());
        for (int x = 0; x < width; ++x) {
          const auto alpha = pixels[x] >> 24;
          if (alpha <= 8) continue;
          top = std::min(top, y); bottom = std::max(bottom, y);
          sum += alpha; moment += alpha * (y + 0.5);
        }
      }
      const double center = bounds ? (top + bottom + 1) / 2.0 : moment / sum;
      const double error = std::abs(center - height / 2.0);
      const bool ok = sum > 0 && error <= 0.6;
      std::printf("%dx %s %zu top=%d bottom=%d error=%.3f %s\n", scale, bounds ? "bounds" : "alpha", i, top, bottom, error, ok ? "PASS" : "FAIL");
      passed &= ok;
    }
  }
  return passed ? 0 : 1;
}
