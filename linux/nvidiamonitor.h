// Copyright (c) 2026 Jonathan Snow. Distributed under the GPL.
#ifndef XOSVIEW_NVIDIAMONITOR_H
#define XOSVIEW_NVIDIAMONITOR_H

#include <memory>
#include <string>
#include <vector>

// NVML is loaded at runtime; neither CUDA nor NVIDIA headers are required.
class NvidiaMonitor {
public:
  struct Device {
    unsigned int index;
    void *handle;
    std::string uuid;
    std::string name;
  };
  struct Process {
    unsigned int pid;
    unsigned long long bytes;
    std::string name;
  };
  NvidiaMonitor();
  ~NvidiaMonitor();
  NvidiaMonitor(const NvidiaMonitor &) = delete;
  NvidiaMonitor &operator=(const NvidiaMonitor &) = delete;
  std::vector<Device> devices() const;
  bool sample(const Device &, bool memory, double &used, double &total) const;
  bool processes(const Device &, std::vector<Process> &) const;
  std::string processName(unsigned int) const;
private:
  void *library_;
  bool initialized_;
  // These declarations mirror the stable, unversioned NVML v1 ABI.
  struct Utilization { unsigned int gpu, memory; };
  struct Memory { unsigned long long total, free, used; };
  int (*init_)();
  int (*shutdown_)();
  int (*count_)(unsigned int *);
  int (*handle_)(unsigned int, void **);
  int (*uuid_)(void *, char *, unsigned int);
  int (*name_)(void *, char *, unsigned int);
  int (*utilization_)(void *, Utilization *);
  int (*memory_)(void *, Memory *);
  // v3 process APIs use nvmlProcessInfo_t, including both MIG instance IDs.
  struct ProcessInfo {
    unsigned int pid;
    unsigned long long usedGpuMemory;
    unsigned int gpuInstanceId, computeInstanceId;
  };
  typedef int (*ProcessQuery)(void *, unsigned int *, ProcessInfo *);
  ProcessQuery compute_ = nullptr, graphics_ = nullptr;
  int (*processName_)(unsigned int, char *, unsigned int) = nullptr;
};
#endif
