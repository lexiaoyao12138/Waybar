#include "modules/lexiaoyao.hpp"
#include "util/coalescing_dispatcher.hpp"
#include "util/lexiaoyao_metrics.hpp"
#include <glibmm/main.h>
#include <sys/statvfs.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <map>
#include <mutex>
#include <thread>

namespace waybar::modules {
namespace m = util::lexiaoyao;
struct Reading { std::string text = "N/A", state = "unavailable"; };
class MetricsService {
 public:
  explicit MetricsService(std::string interface) : interface_(std::move(interface)), worker_([this]{ run(); }) {}
  ~MetricsService() { { std::lock_guard lock(mutex_); stop_ = true; } wake_.notify_all(); worker_.join(); }
  Reading get(const std::string& key) { std::lock_guard lock(mutex_); return readings_[key]; }
  util::CoalescingDispatcher network_updated;
 private:
  template<class F> void sample(const std::string& key, F f) {
    Reading reading;
    try { reading = f(); } catch (const std::exception&) {}
    std::lock_guard lock(mutex_); readings_[key] = std::move(reading);
  }
  Reading percentage(double v, bool cpu = false) {
    return {m::percent(v, cpu), v >= 90 ? "critical" : v >= 80 ? "warning" : "normal"};
  }
  uint64_t counter(const std::string& name) {
    std::ifstream f("/sys/class/net/" + interface_ + "/statistics/" + name);
    uint64_t v; if (!(f >> v)) throw std::runtime_error("Unreadable network counter"); return v;
  }
  m::Cpu cpu() { std::ifstream f("/proc/stat"); return m::readCpu(f); }
  void run() {
    m::Cpu previous{}; bool cpu_ready = false, net_ready = false;
    std::array<uint64_t,2> net_previous{};
    using Clock = std::chrono::steady_clock;
    auto previous_time = Clock::now();
    auto sampleNetwork = [&](Clock::time_point now) {
      try {
        std::ifstream f("/sys/class/net/" + interface_ + "/operstate");
        std::string state; f >> state;
        if (state != "up") throw std::runtime_error("Interface down");
        std::array<uint64_t,2> current{counter("tx_bytes"),counter("rx_bytes")};
        double elapsed = std::chrono::duration<double>(now-previous_time).count();
        for (int i=0;i<2;++i) {
          double rate = net_ready && elapsed > 0 && current[i]>=net_previous[i] ?
              double(current[i]-net_previous[i])/elapsed : 0;
          sample(i ? "net-down" : "net-up", [&]{ return Reading{m::rate(rate),"normal"}; });
        }
        net_previous=current; net_ready=true;
      } catch (const std::exception&) {
        net_ready=false;
        sample("net-up", []{ return Reading{}; }); sample("net-down", []{ return Reading{}; });
      }
      previous_time=now;
      network_updated.emit();
    };
    auto next_network = previous_time;
    auto next_system = previous_time;
    while (true) {
      const auto now = Clock::now();
      if (now >= next_network) {
        sampleNetwork(now);
        next_network = now + std::chrono::seconds(3);
      }
      if (now >= next_system) {
        sample("cpu", [&]{ auto current=cpu(); auto old=previous; bool ready=cpu_ready;
          previous=current;cpu_ready=true;
          return ready ? percentage(m::cpuUsage(old,current),true) : Reading{}; });
        sample("memory", [&]{ std::ifstream f("/proc/meminfo");return percentage(m::memoryUsage(f)); });
        sample("disk", [&]{ struct statvfs s{};
          if (statvfs("/", &s)) throw std::runtime_error("statvfs failed");
          return percentage(m::diskUsage(s.f_blocks,s.f_bfree,s.f_bavail)); });
        next_system = now + std::chrono::seconds(2);
      }
      std::unique_lock lock(mutex_);
      if (wake_.wait_until(lock, std::min(next_network, next_system), [&] { return stop_; })) break;
    }
  }
  std::string interface_;
  std::mutex mutex_;
  std::condition_variable wake_;
  bool stop_ = false;
  std::map<std::string,Reading> readings_;
  std::thread worker_;
};

static std::shared_ptr<MetricsService> acquire(const std::string& interface) {
  // Modules and outputs use the same sampling service for the same interface.
  static std::map<std::string,std::weak_ptr<MetricsService>> services;
  auto service=services[interface].lock();
  if (!service) services[interface]=service=std::make_shared<MetricsService>(interface);
  return service;
}
Lexiaoyao::Lexiaoyao(const std::string& metric,const std::string& id,const Json::Value& config)
    : AModule(config,"lexiaoyao-"+metric,id), metric_(metric) {
  static const std::map<std::string,std::string> icons{
    {"cpu","󰍛"},{"memory",""},{"disk","󰋊"},{"net-up",""},{"net-down",""}};
  if (!icons.contains(metric)) throw std::runtime_error("Unknown lexiaoyao metric: "+metric);
  box_.set_name("lexiaoyao-"+metric);
  box_.get_style_context()->add_class("module");
  icon_.setOpticalAlign(true);
  value_.setReference(metric.starts_with("net-") ? "88.8 KB/s" : "88%");
  if (metric.starts_with("net-"))
    value_.setFixedReadout({"88.8 KB/s", "88.8 MB/s", "88.8 GB/s", "88.8 TB/s"}, " ");
  else
    value_.setFixedReadout({"88%", "N/A"}, "%");
  icon_.get_style_context()->add_class("metrics-icon");
  value_.get_style_context()->add_class("metrics-value");
  std::string family = metric.starts_with("net-") ? "FontAwesome" : "JetBrainsMono Nerd Font Propo";
  icon_.set_markup("<span font_family=\""+family+"\" weight=\"normal\">"+icons.at(metric)+"</span>");
  value_.set_markup("<span font_features=\"tnum=1\">N/A</span>");
  box_.pack_start(icon_,false,false);
  box_.pack_start(value_,false,false);
  event_box_.add(box_);
  service_=acquire(config.get("interface","ens18").asString());
  if (metric.starts_with("net-")) {
    update_connection_ = service_->network_updated.connect([this] { update(); });
  } else {
    update_connection_ = Glib::signal_timeout().connect(
        [this] {
          update();
          return true;
        },
        1000);
  }
  update(); box_.show_all();
}
Lexiaoyao::~Lexiaoyao() { update_connection_.disconnect(); }
void Lexiaoyao::update() {
  const auto r=service_->get(metric_);
  if (last_!=r.text) {
    std::string text=r.text;
    if(metric_.starts_with("net-")) {
      auto space=text.find(' ');
      if(space!=std::string::npos) text.replace(space,1," ");
      else text="-.-- KB/s";
    }
    value_.set_markup("<span font_features=\"tnum=1\">"+text+"</span>");
    last_=r.text;
  }
  auto style=box_.get_style_context();
  for (auto s:{"normal","warning","critical","unavailable"}) {
    if (r.state==s) style->add_class(s);else style->remove_class(s);
  }
  AModule::update();
}
}
