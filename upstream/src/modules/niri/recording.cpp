#include "modules/niri/recording.hpp"

#include <gtk-layer-shell.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <numbers>

namespace waybar::modules::niri {
namespace {
constexpr int width = 80, height = 24, hintWidth = 208, hintHeight = 32;
using Status = RecordingState::Status;
using Context = Cairo::RefPtr<Cairo::Context>;

void background(const Context& cr, int w, int h, int r, double red, double green, double blue) {
  cr->set_operator(Cairo::OPERATOR_CLEAR);
  cr->paint();
  cr->set_operator(Cairo::OPERATOR_OVER);
  cr->set_source_rgb(red, green, blue);
  constexpr double half = std::numbers::pi / 2;
  cr->arc(w - r, r, r, -half, 0);
  cr->arc(w - r, h - r, r, 0, half);
  cr->arc(r, h - r, r, half, 2 * half);
  cr->arc(r, r, r, 2 * half, 3 * half);
  cr->fill();
  cr->set_source_rgb(1, 1, 1);
}

void label(Gtk::Window& window, const Context& cr, const std::string& text) {
  auto layout = window.create_pango_layout(text);
  Pango::FontDescription font;
  font.set_family("SF Pro Display, Noto Sans CJK SC");
  font.set_absolute_size(15 * PANGO_SCALE);
  font.set_weight(Pango::WEIGHT_SEMIBOLD);
  Pango::AttrList attrs;
  auto digits = Pango::Attribute::create_attr_font_features("tnum=1");
  attrs.insert(digits);
  layout->set_attributes(attrs);
  layout->set_font_description(font);
  int w, h;
  layout->get_pixel_size(w, h);
  cr->move_to((window.get_allocated_width() - w) / 2, (window.get_allocated_height() - h) / 2);
  layout->show_in_cairo_context(cr);
}
}  // namespace

Recording::Recording(const std::string& id, const Bar& bar, const Json::Value& config)
    : AModule(config, "recording", id), bar_(bar) {
  if (!gIPC) gIPC = std::make_unique<IPC>();
  event_box_.set_no_show_all(true);
  event_box_.set_visible_window(false);
  event_box_.set_size_request(width, height);
  event_box_.set_valign(Gtk::ALIGN_CENTER);
  event_box_.signal_size_allocate().connect([this](Gtk::Allocation&) { position(); });
  event_box_.signal_map().connect([this] { position(); });
  event_box_.signal_unmap().connect([this] {
    hover(false);
    pill_.hide();
  });
  setup(pill_, "waybar-niri-recording", width, height);
  setup(hint_, "waybar-niri-recording-hint", hintWidth, hintHeight);
  pill_.signal_draw().connect(sigc::mem_fun(*this, &Recording::draw), false);
  hint_.signal_draw().connect(sigc::mem_fun(*this, &Recording::drawHint), false);
  pill_.add_events(Gdk::BUTTON_PRESS_MASK | Gdk::ENTER_NOTIFY_MASK | Gdk::LEAVE_NOTIFY_MASK);
  pill_.signal_button_press_event().connect(sigc::mem_fun(*this, &Recording::stop), false);
  pill_.signal_enter_notify_event().connect([this](GdkEventCrossing*) {
    hover(true);
    return false;
  });
  pill_.signal_leave_notify_event().connect([this](GdkEventCrossing*) {
    hover(false);
    return false;
  });
  gIPC->registerForIPC("RecordingChanged", this);
}

Recording::~Recording() {
  gIPC->unregisterForIPC(this);
  animation_.disconnect();
  event_box_.hide();
  clock_.disconnect();
}

void Recording::setup(Gtk::Window& win, const char* name, int w, int h) {
  win.set_decorated(false);
  win.set_resizable(false);
  win.set_app_paintable(true);
  win.set_size_request(w, h);
  auto* window = win.gobj();
  gtk_widget_set_visual(GTK_WIDGET(window),
                        gdk_screen_get_rgba_visual(gtk_widget_get_screen(GTK_WIDGET(window))));
  gtk_layer_init_for_window(window);
  gtk_layer_set_namespace(window, name);
  gtk_layer_set_monitor(window, bar_.output->monitor->gobj());
  gtk_layer_set_layer(window, GTK_LAYER_SHELL_LAYER_OVERLAY);
  gtk_layer_set_keyboard_mode(window, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
  gtk_layer_set_exclusive_zone(window, -1);
  gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_TOP, true);
  gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_LEFT, true);
}

void Recording::position() {
  if (!event_box_.get_mapped() || event_box_.get_allocated_width() < width ||
      state_.status == Status::Idle)
    return;
  int x, y;
  auto* bar = const_cast<GtkWindow*>(bar_.window.gobj());
  if (!gtk_widget_translate_coordinates(GTK_WIDGET(event_box_.gobj()), GTK_WIDGET(bar), 0, 0, &x,
                                        &y))
    return;
  x += gtk_layer_get_margin(bar, GTK_LAYER_SHELL_EDGE_LEFT);
  y += gtk_layer_get_margin(bar, GTK_LAYER_SHELL_EDGE_TOP);
  gtk_layer_set_margin(pill_.gobj(), GTK_LAYER_SHELL_EDGE_LEFT, x);
  gtk_layer_set_margin(pill_.gobj(), GTK_LAYER_SHELL_EDGE_TOP, y);
  const int limit = std::max(0, bar_.window.get_allocated_width() - hintWidth);
  gtk_layer_set_margin(hint_.gobj(), GTK_LAYER_SHELL_EDGE_LEFT,
                       std::clamp(x + (width - hintWidth) / 2, 0, limit));
  gtk_layer_set_margin(hint_.gobj(), GTK_LAYER_SHELL_EDGE_TOP, y + height + 4);
  pill_.show();
}

void Recording::onEvent(const Json::Value&) { dp.emit(); }

void Recording::update() {
  {
    auto lock = gIPC->lockData();
    state_ = gIPC->recording();
  }
  if (state_.status != Status::Recording) pending_ = false;
  if (state_.status == Status::Recording) {
#ifdef HAVE_MPRIS_SPECTRUM
    using Source = util::AudioSpectrum::Source;
    const auto source = config_["spectrum-source"] == "input" ? Source::Input : Source::Output;
    spectrum_ = util::AudioSpectrum::acquire(source);
    if (!animation_.connected())
      animation_ = Glib::signal_timeout().connect(sigc::mem_fun(*this, &Recording::animate), 33);
#endif
  } else {
    hover(false);
    animation_.disconnect();
    heights_.fill(0);
#ifdef HAVE_MPRIS_SPECTRUM
    spectrum_.reset();
#endif
  }
  event_box_.set_visible(state_.status != Status::Idle);
  position();
  pill_.queue_draw();
  AModule::update();
}

bool Recording::animate() {
#ifdef HAVE_MPRIS_SPECTRUM
  const auto& levels = spectrum_->levels();
  bool changed = false;
  for (size_t i = 0; i < heights_.size(); ++i) {
    const auto first = levels.begin() + i * levels.size() / heights_.size();
    const auto last = levels.begin() + (i + 1) * levels.size() / heights_.size();
    const float next = std::max(*std::max_element(first, last), heights_[i] - 0.09f);
    changed |= heights_[i] != next;
    heights_[i] = next;
  }
  if (changed) pill_.queue_draw();
#endif
  return true;
}

bool Recording::draw(const Context& cr) {
  background(cr, width, height, 12, 1, 149. / 255, 0);
  if (state_.status == Status::Stopping) {
    label(pill_, cr, "正在保存");
    return true;
  }
  cr->set_line_width(2);
  cr->arc(14, 12, 6, 0, 2 * std::numbers::pi);
  cr->stroke();
  cr->arc(14, 12, 3, 0, 2 * std::numbers::pi);
  cr->fill();
  cr->set_line_cap(Cairo::LINE_CAP_ROUND);
  for (size_t i = 0; i < heights_.size(); ++i) {
    double h = heights_[i] * 7;
    cr->move_to(28 + 4 * i, 12 - h);
    cr->line_to(28 + 4 * i, 12 + h);
  }
  cr->stroke();
  return true;
}

void Recording::hover(bool active) {
  clock_.disconnect();
  if (!active || !tooltipEnabled() || state_.status != Status::Recording) {
    hint_.hide();
    return;
  }
  hint_.show();
  hint_.queue_draw();
  clock_ = Glib::signal_timeout().connect(
      [this] {
        hint_.queue_draw();
        return true;
      },
      1000);
}

bool Recording::drawHint(const Context& cr) {
  auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() -
                                                                  state_.started)
                     .count();
  background(cr, hintWidth, hintHeight, 8, 0.15, 0.15, 0.15);
  label(hint_, cr,
        fmt::format("{:02}:{:02}:{:02} · 点击停止录屏", seconds / 3600, seconds / 60 % 60,
                    seconds % 60));
  return true;
}

bool Recording::stop(GdkEventButton* button) {
  if (button->button != 1 || state_.status != Status::Recording || pending_) return false;
  Json::Value request;
  request["Action"]["StopRecording"] = Json::Value(Json::objectValue);
  try {
    auto response = IPC::send(request);
    pending_ = response.isMember("Ok");
    if (!pending_) spdlog::warn("Niri stop recording: {}", response["Err"].asString());
  } catch (const std::exception& error) {
    spdlog::warn("Niri stop recording: {}", error.what());
  } catch (const Glib::Error& error) {
    spdlog::warn("Niri stop recording: {}", error.what().raw());
  }
  return true;
}
}  // namespace waybar::modules::niri
