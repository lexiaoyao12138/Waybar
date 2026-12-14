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
inline std::string percent(double value, bool = false) {
  int n = rounded(std::clamp(value, 0.0, 99.0));
  return fmt::format("{:02d}%", n);
}
inline std::string rate(double value) {
  const char* units[] = {"KB/s", "MB/s", "GB/s", "TB/s", "PB/s", "EB/s", "ZB/s", "YB/s"};
  // Input is bytes/s; display at least 0.01 KB/s, including an idle link.
  size_t unit = 0;
  value = std::max(0.01, value / 1000.0);
  for (;;) {
    // Count the formatted characters so rounding across 10/100 also fits.
    auto number = fmt::format("{:.2f}", value);
    if (number.size() > 4) number = fmt::format("{:.1f}", value);
    if (number.size() <= 4) return number + " " + units[unit];
    if (unit == std::size(units) - 1) return "99.9 " + std::string(units[unit]);
    value /= 1000;
    ++unit;
  }
}
}
