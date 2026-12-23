// Fake stable NVML ABI for hardware-independent four-card collector checks.
#include <cstdlib>
#include <cstdio>
#include <cstdint>
#include <limits>
extern "C" {
int nvmlInit_v2() { return std::getenv("NVML_TEST_INIT_FAIL") ? 1 : 0; }
int nvmlShutdown() { return 0; }
int nvmlDeviceGetCount_v2(unsigned int *n) { *n = 4; return 0; }
int nvmlDeviceGetHandleByIndex_v2(unsigned int i, void **h) {
  *h = reinterpret_cast<void *>(static_cast<uintptr_t>(i + 1)); return 0;
}
int nvmlDeviceGetUUID(void *h, char *s, unsigned int n) {
  snprintf(s, n, "GPU-fake-%lu", (unsigned long)h); return 0;
}
int nvmlDeviceGetName(void *, char *s, unsigned int n) {
  snprintf(s, n, "Fake A100"); return 0;
}
struct Utilization { unsigned int gpu, memory; };
int nvmlDeviceGetUtilizationRates(void *h, Utilization *u) {
  if (std::getenv("NVML_TEST_UNSUPPORTED")) return 3;
  u->gpu = static_cast<unsigned int>(reinterpret_cast<uintptr_t>(h)) * 20;
  u->memory = 7; return 0;
}
struct Memory { unsigned long long total, free, used; };
int nvmlDeviceGetMemoryInfo(void *h, Memory *m) {
  m->total = 80ULL << 30;
  m->used = (30 + reinterpret_cast<uintptr_t>(h)) * (1ULL << 30);
  m->free = m->total - m->used; return 0;
}
struct ProcessInfo {
  unsigned int pid;
  unsigned long long usedGpuMemory;
  unsigned int gpuInstanceId, computeInstanceId;
};
int nvmlDeviceGetComputeRunningProcesses_v3(void *, unsigned int *n, ProcessInfo *p) {
  if (std::getenv("NVML_TEST_PROCESS_FAIL")) return 3;
  if (!p || *n < 6) { *n = 6; return 7; }
  for (unsigned int i = 0; i < 5; ++i)
    p[i] = {101 + i, (5 - i) * (1ULL << 30), 0, 0};
  p[5] = {999, std::numeric_limits<unsigned long long>::max(), 0, 0};
  *n = 6; return 0;
}
int nvmlDeviceGetGraphicsRunningProcesses_v3(void *, unsigned int *n, ProcessInfo *p) {
  if (!p || *n < 2) { *n = 2; return 7; }
  p[0] = {101, 5ULL << 30, 0, 0}; // Same PID must not be counted twice.
  p[1] = {201, 1ULL << 20, 0, 0}; // Below 1% cutoff.
  *n = 2; return 0;
}
int nvmlSystemGetProcessName(unsigned int pid, char *s, unsigned int n) {
  if (pid == 201) { snprintf(s, n, "/usr/lib/Xorg"); return 0; }
  if (pid == 105) { snprintf(s, n, "kwin_wayland"); return 0; }
  snprintf(s, n, "worker%u", pid); return 0;
}
}
