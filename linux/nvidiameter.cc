// Copyright (c) 2026 Jonathan Snow. Distributed under the GPL.
#include "nvidiameter.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>

NvidiaMeter::NvidiaMeter(XOSView *parent, std::shared_ptr<NvidiaMonitor> monitor,
    const NvidiaMonitor::Device &device, bool memory)
  : FieldMeterGraph(parent, memory ? 8 : 5), monitor_(monitor), device_(device),
    memory_(memory), unavailable_(false), showUsed_(0) {
  title(((memory ? "VRAM" : "GPU") + std::to_string(device.index)).c_str());
  caption_ = device.name + (memory ? " USED/FREE" : " BUSY/IDLE");
  legend(caption_.c_str());
}

void NvidiaMeter::checkResources() {
  FieldMeterGraph::checkResources();
  if (memory_) {
    setfieldcolor(0, parent_->getResource("gpuMemDisplayColor"));
    for (int i = 0; i < 4; ++i)
      setfieldcolor(i + 1, parent_->getResource(("gpuMemProcessColor" + std::to_string(i + 1)).c_str()));
    setfieldcolor(5, parent_->getResource("gpuMemUsedColor"));
    setfieldcolor(6, "gray");
    setfieldcolor(7, parent_->getResource("gpuFreeColor"));
    displayGroup_ = parent_->isResourceTrue("gpuMemDisplay");
    displayNames_ = std::string(",") + parent_->getResource("gpuMemDisplayNames") + ",";
    processLimit_ = std::max(0, std::min(4, atoi(parent_->getResource("gpuMemProcesses"))));
    processCutoff_ = std::max(0.0, std::min(100.0, atof(parent_->getResource("gpuMemProcessMin"))));
  } else {
    setfieldcolor(0, parent_->getResource("gpuBusyColor"));
    setfieldcolor(1, parent_->getResource("gpuWarnColor"));
    setfieldcolor(2, parent_->getResource("gpuCriticalColor"));
    setfieldcolor(3, "gray");
    setfieldcolor(4, parent_->getResource("gpuFreeColor"));
    warn_ = std::max(0.0, std::min(100.0, atof(parent_->getResource("gpuWarnThreshold"))));
    critical_ = std::max(warn_, std::min(100.0, atof(parent_->getResource("gpuCriticalThreshold"))));
  }
  priority_ = std::max(1, atoi(parent_->getResource("gpuPriority")));
  dodecay_ = parent_->isResourceTrue("gpuDecay");
  useGraph_ = parent_->isResourceTrue(memory_ ? "gpuMemGraph" : "gpuGraph");
  SetUsedFormat(memory_ ? "autoscale" : "percent");
  showUsed_ = dousedlegends_;
}

std::string NvidiaMeter::memoryFields(double used, double total) {
  std::vector<NvidiaMonitor::Process> processes;
  double remaining = used;
  if ((processLimit_ > 0 || displayGroup_) && monitor_->processes(device_, processes)) {
    for (auto &process : processes) {
      process.name = monitor_->processName(process.pid);
      if (displayGroup_ && displayNames_.find("," + process.name + ",") != std::string::npos) {
        double bytes = std::min(remaining, static_cast<double>(process.bytes));
        fields_[0] += bytes;
        remaining -= bytes;
        process.bytes = 0; // Exclude display processes from the application slots.
      }
    }
    processes.erase(std::remove_if(processes.begin(), processes.end(),
      [&](const NvidiaMonitor::Process &p) {
        return p.bytes == 0 || static_cast<double>(p.bytes) / total * 100 < processCutoff_;
      }), processes.end());
    if (processes.size() > static_cast<unsigned int>(processLimit_))
      processes.resize(processLimit_);
  }
  // Retain color slots while a PID remains selected, even if its rank changes.
  for (auto &pid : slots_)
    if (std::none_of(processes.begin(), processes.end(),
        [&](const NvidiaMonitor::Process &p) { return p.pid == pid; }))
      pid = 0;
  for (const auto &p : processes) {
    if (std::find(slots_, slots_ + 4, p.pid) == slots_ + 4) {
      auto empty = std::find(slots_, slots_ + 4, 0U);
      if (empty != slots_ + 4) *empty = p.pid;
    }
  }
  std::string caption = fields_[0] > 0 ? "DISPLAY" : "";
  for (int i = 0; i < 4; ++i) {
    auto process = std::find_if(processes.begin(), processes.end(),
      [&](const NvidiaMonitor::Process &p) { return p.pid == slots_[i]; });
    if (process == processes.end()) continue;
    // NVML memory/process snapshots are not atomic. Never exceed total used.
    fields_[i + 1] = std::min(remaining, static_cast<double>(process->bytes));
    remaining -= fields_[i + 1];
    if (!caption.empty()) caption += "/";
    caption += process->name.substr(0, 16) + ":" + std::to_string(process->pid);
  }
  fields_[5] = remaining;
  // FieldMeter assigns any rounding remainder to its last field. Keep free
  // last so an empty unavailable field cannot acquire a gray rounding strip.
  fields_[7] = total - used;
  return caption.empty() ? "OTHER/FREE" : caption + "/OTHER/FREE";
}

void NvidiaMeter::checkevent() {
  double used = 0, total = 0;
  bool available = monitor_->sample(device_, memory_, used, total);
  std::fill(fields_, fields_ + numfields_, 0.0);
  std::string caption = caption_;
  if (available) {
    total_ = total;
    if (memory_)
      caption = memoryFields(used, total);
    else {
      const double percent = used / total * 100;
      fields_[percent < warn_ ? 0 : (percent <= critical_ ? 1 : 2)] = used;
      fields_[4] = total - used;
    }
    setUsed(used, total);
  } else {
    total_ = fields_[numfields_ - 2] = 1;
  }
  if (!available) caption = "UNAVAILABLE";
  bool changed = caption != legend();
  if (changed) legend(caption.c_str());
  if (unavailable_ == available) {
    if (!available && showUsed_)
      parent_->clear(x_ - parent_->textWidth("XXXXX"),
                     y_ + height_ - parent_->textHeight(),
                     parent_->textWidth("XXXXX"), parent_->textHeight() + 1);
    dousedlegends_ = available ? showUsed_ : 0;
    if (!available)
      std::cerr << "xosview: " << title() << " (" << device_.uuid
                << ") reading unavailable\n";
    // Redraw the caption and clear a stale numeric label on state transitions.
    parent_->clear(x_, y_, width_, height_);
    unavailable_ = !available;
    changed = true;
  }
  if (changed) draw();
  else drawfields();
}
