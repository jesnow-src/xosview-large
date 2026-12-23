// Copyright (c) 2026 Jonathan Snow. Distributed under the GPL.
#ifndef XOSVIEW_NVIDIAMETER_H
#define XOSVIEW_NVIDIAMETER_H
#include "fieldmetergraph.h"
#include "nvidiamonitor.h"

class NvidiaMeter : public FieldMeterGraph {
public:
  NvidiaMeter(XOSView *, std::shared_ptr<NvidiaMonitor>,
              const NvidiaMonitor::Device &, bool memory);
  const char *name() const override { return "NvidiaMeter"; }
  void checkResources() override;
  void checkevent() override;
private:
  std::shared_ptr<NvidiaMonitor> monitor_;
  NvidiaMonitor::Device device_;
  bool memory_, unavailable_;
  int showUsed_;
  std::string caption_;
  unsigned int slots_[4] = {};
  int processLimit_ = 4;
  double processCutoff_ = 1, warn_ = 30, critical_ = 70;
  bool displayGroup_ = true;
  std::string displayNames_;
  std::string memoryFields(double used, double total);
};
#endif
