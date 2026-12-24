#pragma once
#include "AModule.hpp"
#include "util/ink_label.hpp"
#include "util/stable_readout.hpp"
#include <gtkmm/box.h>
#include <memory>

namespace waybar::modules {
class MetricsService;
class Lexiaoyao : public AModule {
 public:
  Lexiaoyao(const std::string& metric, const std::string& id, const Json::Value& config);
  ~Lexiaoyao() override;
  void update() override;
 private:
  std::string metric_;
  Gtk::Box box_{Gtk::ORIENTATION_HORIZONTAL, 3};
  util::InkLabel icon_;
  util::StableReadout value_;
  std::shared_ptr<MetricsService> service_;
  sigc::connection update_connection_;
  std::string last_;
};
}
