// Copyright (c) 2026 Jonathan Snow. Distributed under the GPL.
// Build with linux/nvidiamonitor.cc and -ldl; no X server required.
#include "../linux/nvidiamonitor.h"
#include <iostream>
int main() {
  NvidiaMonitor monitor;
  auto devices = monitor.devices();
  for (const auto &device : devices) {
    std::cout << device.index << " " << device.uuid << " " << device.name;
    for (bool memory : {false, true}) {
      double used = 0, total = 0;
      std::cout << (memory ? " VRAM=" : " GPU=");
      if (monitor.sample(device, memory, used, total))
        std::cout << used << "/" << total;
      else
        std::cout << "unavailable";
    }
    std::vector<NvidiaMonitor::Process> processes;
    if (monitor.processes(device, processes)) {
      std::cout << " processes=" << processes.size();
      for (const auto &p : processes)
        std::cout << " " << p.pid << ":" << p.bytes;
    } else {
      std::cout << " processes=unavailable";
    }
    std::cout << "\n";
  }
  return 0;
}
