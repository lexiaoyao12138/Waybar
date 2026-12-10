#include "util/lexiaoyao_metrics.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace waybar::util::lexiaoyao;
static void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
int main() {
  std::istringstream stat("cpu 100 0 40 200 20 10 10 20 90 0\ncpu0 1 2 3 4\n");
  auto c=readCpu(stat);
  require(c.total==400 && c.idle==220,"guest CPU counters must not be counted twice");
  require(std::abs(cpuUsage(c,{600,320})-50)<1e-9,"CPU uses differences including iowait as idle");
  std::istringstream mem("MemTotal: 16384 kB\nMemFree: 1024 kB\nCached: 4096 kB\nMemAvailable: 8192 kB\n");
  require(memoryUsage(mem)==50,"memory must use available, not free");
  require(std::abs(diskUsage(1000,400,300)-100.0*600/900)<1e-9,"disk excludes reserved unavailable space from denominator");
  require(percent(2,true)=="02%" && percent(100,true)=="99%","CPU formatting at bounds");
  for (bool cpu : {false, true}) {
    require(percent(0,cpu)=="00%" && percent(1,cpu)=="01%" && percent(9,cpu)=="09%", "all metrics must zero-pad single-digit percentages");
    require(percent(10,cpu)=="10%" && percent(99,cpu)=="99%" && percent(99.9,cpu)=="99%" && percent(100,cpu)=="99%", "all percentages must display at most 99%");
    require(percent(-1,cpu)=="00%" && percent(101,cpu)=="99%", "percentages must stay clamped");
  }
  require(percent(60.5)=="60%" && percent(61.5)=="62%","ties-to-even rounding matches sampler");
  require(rate(999.6)=="1.00 KB/s" && rate(999499)=="1.00 MB/s" && rate(999500)=="1.00 MB/s" && rate(1000000)=="1.00 MB/s","decimal unit transitions");
  require(rate(9994)=="9.99 KB/s" && rate(9996)=="10.0 KB/s" && rate(12340)=="12.3 KB/s", "precision follows the rounded digit count");
  require(rate(99940)=="99.9 KB/s" && rate(99960)=="0.10 MB/s" && rate(100000)=="0.10 MB/s", "promote units before rounding creates a fifth character");
  require(rate(100000000)=="0.10 GB/s" && rate(100000000000.0)=="0.10 TB/s" && rate(100000000000000.0)=="0.10 PB/s", "four-character rule applies to every unit");
  for (double bytes = 1; bytes < 1e30; bytes *= 1.07) {
    auto text = rate(bytes);
    require(text.find(' ')==4 && text.find('.')<4, "rate must have exactly four numeric characters including a decimal point");
  }
  require(rate(-1)=="0.01 KB/s" && rate(0)=="0.01 KB/s" && rate(1)=="0.01 KB/s" && rate(10)=="0.01 KB/s","minimum displayed speed is 0.01 KB/s");
  require(rate(20)=="0.02 KB/s" && rate(100)=="0.10 KB/s" && rate(999)=="1.00 KB/s","sub-kilobyte rates stay in KB/s");
  bool failed=false;try{cpuUsage({100,50},{99,49});}catch(const std::exception&){failed=true;}
  require(failed,"counter reset must not underflow");
  failed=false;try{std::istringstream bad("MemTotal: 100 kB\n");memoryUsage(bad);}catch(const std::exception&){failed=true;}
  require(failed,"missing MemAvailable must be unavailable");
  std::cout<<"Metrics edge cases passed\n";
}
