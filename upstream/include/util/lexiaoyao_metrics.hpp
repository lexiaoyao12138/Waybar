#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <fmt/format.h>

namespace waybar::util::lexiaoyao {
struct Cpu { uint64_t total = 0, idle = 0; };
inline Cpu readCpu(std::istream& in) {
  std::string line, key;
  std::getline(in, line);
  std::istringstream row(line);
  row >> key;
  if (key != "cpu") throw std::runtime_error("Missing aggregate CPU counters");
  std::array<uint64_t,8> values{};
  Cpu c;
  for (auto& v : values) { if (!(row >> v)) throw std::runtime_error("Invalid CPU counters"); c.total += v; }
  c.idle = values[3] + values[4];
  return c;
}
inline double cpuUsage(Cpu before, Cpu after) {
  if (after.total <= before.total || after.idle < before.idle) throw std::runtime_error("CPU counters reset");
  auto total = after.total - before.total;
  return std::clamp(100.0 * (1.0 - double(after.idle-before.idle)/total), 0.0, 100.0);
}
inline double memoryUsage(std::istream& in) {
  std::string line;
  uint64_t total = 0, available = 0;
  bool found = false;
  while (std::getline(in, line)) {
    std::istringstream row(line); std::string key; uint64_t value;
    if (!(row >> key >> value)) continue;
    if (key == "MemTotal:") total = value;
    if (key == "MemAvailable:") { available = value; found = true; }
  }
  if (!total || !found || available > total) throw std::runtime_error("Invalid MemAvailable/MemTotal");
  return 100.0 * (total - available) / total;
}
inline double diskUsage(uint64_t blocks, uint64_t free, uint64_t available) {
  if (free > blocks || !(blocks-free+available)) throw std::runtime_error("Invalid disk counters");
  return 100.0 * (blocks-free) / (blocks-free+available);
}
// Python round() uses ties-to-even; retain that behavior for legacy readouts.
inline int rounded(double value) { return static_cast<int>(std::nearbyint(value)); }
inline std::string percent(double value, bool cpu = false) {
  int n = rounded(std::clamp(value, 0.0, 100.0));
  return cpu ? fmt::format("{:02d}%", n) : fmt::format("{}%", n);
}
inline std::string rate(double value) {
  const char* units[] = {"B/s", "KB/s", "MB/s", "GB/s", "TB/s"};
  int unit = 0;
  value = std::max(0.0, value);
  while (unit < 4 && std::nearbyint(value) >= 1000) { value /= 1000; ++unit; }
  if (std::nearbyint(value*100)/100 < 10) return fmt::format("{:.2f} {}", value, units[unit]);
  if (std::nearbyint(value*10)/10 < 100) return fmt::format("{:.1f} {}", value, units[unit]);
  return fmt::format("{} {}", std::min(999, rounded(value)), units[unit]);
}
}
