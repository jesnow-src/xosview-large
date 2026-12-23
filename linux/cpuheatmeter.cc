//
//  Copyright (c) 2026 Jonathan Snow (Linux CPU heat map collector)
//

#include "../cpuheatmeter.h"

#include <array>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string>

namespace {
const char STATFILENAME[] = "/proc/stat";
const unsigned int kStatFields = 10;
}

unsigned int CPUHeatMeter::countCPUs(void) {
  std::ifstream stats(STATFILENAME);
  if (!stats)
    return 0;

  unsigned int count = 0;
  std::string line;
  while (std::getline(stats, line)) {
    if (line.size() > 3 && line.compare(0, 3, "cpu") == 0 &&
        std::isdigit(static_cast<unsigned char>(line[3])))
      ++count;
  }
  return count;
}

bool CPUHeatMeter::collect(std::vector<double> &loads, double &used,
                           double &total) {
  std::ifstream stats(STATFILENAME);
  if (!stats)
    return false;

  std::vector<std::array<uint64_t, kStatFields> > current;
  std::string line;
  while (std::getline(stats, line)) {
    std::istringstream input(line);
    std::string label;
    input >> label;
    if (label.size() <= 3 || label.compare(0, 3, "cpu") != 0 ||
        !std::isdigit(static_cast<unsigned char>(label[3])))
      continue;

    std::array<uint64_t, kStatFields> values{};
    bool complete = true;
    for (unsigned int field = 0; field < kStatFields; ++field) {
      if (!(input >> values[field])) {
        complete = false;
        break;
      }
    }
    if (!complete)
      continue;

    // Guest time is already included in user and nice time.
    values[0] = values[0] >= values[8] ? values[0] - values[8] : 0;
    values[1] = values[1] >= values[9] ? values[1] - values[9] : 0;
    current.push_back(values);
  }

  if (current.empty())
    return false;

  if (previous_.size() != current.size() * kStatFields) {
    previous_.clear();
    for (const auto &values : current)
      previous_.insert(previous_.end(), values.begin(), values.end());
    initialized_ = false;
  }
  if (!initialized_) {
    previous_.clear();
    for (const auto &values : current)
      previous_.insert(previous_.end(), values.begin(), values.end());
    initialized_ = true;
    return false;
  }

  loads.assign(current.size(), 0.0);
  used = 0.0;
  total = 0.0;
  for (unsigned int cpu = 0; cpu < current.size(); ++cpu) {
    uint64_t cpuTotal = 0;
    uint64_t cpuIdle = 0;
    for (unsigned int field = 0; field < kStatFields; ++field) {
      uint64_t previous = previous_[cpu * kStatFields + field];
      uint64_t now = current[cpu][field];
      uint64_t delta = now >= previous ? now - previous : 0;
      cpuTotal += delta;
      if (field == 3)
        cpuIdle = delta;
      previous_[cpu * kStatFields + field] = now;
    }
    if (cpuTotal > 0)
      loads[cpu] = static_cast<double>(cpuTotal - cpuIdle) /
                   static_cast<double>(cpuTotal);
    used += static_cast<double>(cpuTotal - cpuIdle);
    total += static_cast<double>(cpuTotal);
  }
  return total > 0.0;
}
