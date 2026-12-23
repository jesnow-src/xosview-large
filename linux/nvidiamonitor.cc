// Copyright (c) 2026 Jonathan Snow. Distributed under the GPL.
#include "nvidiamonitor.h"
#include <dlfcn.h>
#include <algorithm>
#include <limits>
#include <map>

NvidiaMonitor::NvidiaMonitor() : library_(dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL)),
  initialized_(false) {
  if (!library_)
    return;
#define LOAD(member, symbol) \
  member = reinterpret_cast<decltype(member)>(dlsym(library_, symbol)); \
  if (!member) return
  LOAD(init_, "nvmlInit_v2");
  LOAD(shutdown_, "nvmlShutdown");
  LOAD(count_, "nvmlDeviceGetCount_v2");
  LOAD(handle_, "nvmlDeviceGetHandleByIndex_v2");
  LOAD(uuid_, "nvmlDeviceGetUUID");
  LOAD(name_, "nvmlDeviceGetName");
  LOAD(utilization_, "nvmlDeviceGetUtilizationRates");
  LOAD(memory_, "nvmlDeviceGetMemoryInfo");
#undef LOAD
  compute_ = reinterpret_cast<ProcessQuery>(dlsym(library_, "nvmlDeviceGetComputeRunningProcesses_v3"));
  graphics_ = reinterpret_cast<ProcessQuery>(dlsym(library_, "nvmlDeviceGetGraphicsRunningProcesses_v3"));
  processName_ = reinterpret_cast<decltype(processName_)>(dlsym(library_, "nvmlSystemGetProcessName"));
  initialized_ = init_() == 0;
}

std::string NvidiaMonitor::processName(unsigned int pid) const {
  char name[256] = {};
  if (processName_ && processName_(pid, name, sizeof name) == 0) {
    std::string result(name);
    auto slash = result.find_last_of('/');
    if (slash != std::string::npos) result.erase(0, slash + 1);
    return result;
  }
  return std::to_string(pid);
}

bool NvidiaMonitor::processes(const Device &device,
                              std::vector<Process> &result) const {
  result.clear();
  if (!initialized_ || !compute_ || !graphics_) return false;
  std::map<unsigned int, unsigned long long> memory;
  for (ProcessQuery query : {compute_, graphics_}) {
    unsigned int count = 0;
    int status = query(device.handle, &count, nullptr);
    if (status == 0 && count == 0) continue;
    if (status != 0 && status != 7) return false; // INSUFFICIENT_SIZE
    bool complete = false;
    for (unsigned int attempt = 0; attempt < 3; ++attempt) {
      if (count > 65528) return false;
      count += 8; // Allow processes to appear between the two queries.
      std::vector<ProcessInfo> info(count);
      status = query(device.handle, &count, info.data());
      if (status == 7) continue;
      if (status != 0 || count > info.size()) return false;
      for (unsigned int i = 0; i < count; ++i) {
        if (info[i].usedGpuMemory == std::numeric_limits<unsigned long long>::max())
          continue; // NVML_VALUE_NOT_AVAILABLE
        // A process can have both graphics and compute contexts: do not sum.
        auto &bytes = memory[info[i].pid];
        bytes = std::max(bytes, info[i].usedGpuMemory);
      }
      complete = true;
      break;
    }
    if (!complete) return false;
  }
  for (const auto &entry : memory)
    result.push_back({entry.first, entry.second, std::string()});
  std::sort(result.begin(), result.end(), [](const Process &a, const Process &b) {
    return a.bytes != b.bytes ? a.bytes > b.bytes : a.pid < b.pid;
  });
  return true;
}

NvidiaMonitor::~NvidiaMonitor() {
  if (initialized_) shutdown_();
  if (library_) dlclose(library_);
}

std::vector<NvidiaMonitor::Device> NvidiaMonitor::devices() const {
  std::vector<Device> result;
  unsigned int count = 0;
  if (!initialized_ || count_(&count) != 0)
    return result;
  for (unsigned int i = 0; i < count; ++i) {
    Device device;
    char uuid[96] = {}, name[128] = {};
    device.index = i;
    if (handle_(i, &device.handle) != 0 ||
        uuid_(device.handle, uuid, sizeof uuid) != 0)
      continue;
    name_(device.handle, name, sizeof name);
    device.uuid = uuid;
    device.name = name;
    result.push_back(device);
  }
  return result;
}

bool NvidiaMonitor::sample(const Device &device, bool memory,
                           double &used, double &total) const {
  if (!initialized_) return false;
  if (memory) {
    Memory values = {};
    if (memory_(device.handle, &values) != 0 || values.total == 0 ||
        values.used > values.total)
      return false;
    used = static_cast<double>(values.used);
    total = static_cast<double>(values.total);
  } else {
    Utilization values = {};
    if (utilization_(device.handle, &values) != 0 || values.gpu > 100)
      return false;
    used = values.gpu;
    total = 100;
  }
  return true;
}
