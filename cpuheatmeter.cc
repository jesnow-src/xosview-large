//
//  Copyright (c) 2026 Jonathan Snow (CPU utilization heat map)
//

#include "cpuheatmeter.h"
#include "xosview.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
const unsigned int kPaletteSize = 64;
const unsigned int kDefaultPixelsPerCPU = 2;
const unsigned int kCompactPixelsPerCPU = 1;
const unsigned int kCompactCPUThreshold = 40;

unsigned int automaticPixelsPerCPU(unsigned int cpuCount) {
  return cpuCount > kCompactCPUThreshold ? kCompactPixelsPerCPU
                                         : kDefaultPixelsPerCPU;
}
}

CPUHeatMeter::CPUHeatMeter(XOSView *parent)
  : FieldMeter(parent, 1, "CPU", "LOAD"),
    cpuCount_(countCPUs()), pixelsPerCPU_(automaticPixelsPerCPU(cpuCount_)),
    graphNumCols_(100), adaptivePixels_(true),
    initialized_(false) {
  if (cpuCount_ == 0)
    cpuCount_ = 1;
}

CPUHeatMeter::~CPUHeatMeter(void) {
}

void CPUHeatMeter::checkResources(void) {
  FieldMeter::checkResources();

  const char *pixelsResource = parent_->getResource("cpuHeatPixels");
  adaptivePixels_ = !pixelsResource || strncmp(pixelsResource, "auto", 4) == 0;
  if (adaptivePixels_) {
    pixelsPerCPU_ = automaticPixelsPerCPU(cpuCount_);
  } else {
    int pixels = pixelsResource ? atoi(pixelsResource) : 0;
    pixelsPerCPU_ = pixels > 0 ? static_cast<unsigned int>(pixels)
                               : automaticPixelsPerCPU(cpuCount_);
  }
  if (pixelsPerCPU_ > 8)
    pixelsPerCPU_ = 8;

  int columns = atoi(parent_->getResource("graphNumCols"));
  graphNumCols_ = columns > 0 ? static_cast<unsigned int>(columns) : 100;

  XColor low, middle, high;
  bool haveLow = parent_->queryColor(parent_->getResource("cpuHeatLowColor"),
                                     &low);
  bool haveMiddle = parent_->queryColor(
      parent_->getResource("cpuHeatMiddleColor"), &middle);
  bool haveHigh = parent_->queryColor(parent_->getResource("cpuHeatHighColor"),
                                      &high);
  if (!haveLow)
    low.red = low.green = low.blue = 0;
  if (!haveMiddle)
    middle = low;
  if (!haveHigh)
    high = middle;

  palette_.clear();
  palette_.reserve(kPaletteSize);
  for (unsigned int i = 0; i < kPaletteSize; ++i) {
    double position = static_cast<double>(i) / (kPaletteSize - 1);
    const XColor *from = position < 0.5 ? &low : &middle;
    const XColor *to = position < 0.5 ? &middle : &high;
    double local = position < 0.5 ? position * 2.0 : (position - 0.5) * 2.0;
    unsigned short red = static_cast<unsigned short>(
        from->red + (to->red - from->red) * local);
    unsigned short green = static_cast<unsigned short>(
        from->green + (to->green - from->green) * local);
    unsigned short blue = static_cast<unsigned short>(
        from->blue + (to->blue - from->blue) * local);
    palette_.push_back(parent_->allocColorRGB(red, green, blue));
  }
  setfieldcolor(0, palette_.back());
  resetHistory();
}

int CPUHeatMeter::preferredHeight(void) const {
  return static_cast<int>(cpuCount_ * pixelsPerCPU_);
}

void CPUHeatMeter::resetHistory(void) {
  history_.assign(graphNumCols_,
                  std::vector<unsigned char>(cpuCount_, 0));
}

unsigned char CPUHeatMeter::colorIndex(double value) const {
  if (value <= 0.0)
    return 0;
  if (value >= 1.0)
    return static_cast<unsigned char>(palette_.size() - 1);
  return static_cast<unsigned char>(
      value * static_cast<double>(palette_.size() - 1) + 0.5);
}

void CPUHeatMeter::checkevent(void) {
  std::vector<double> loads;
  double used = 0.0;
  double total = 0.0;
  if (!collect(loads, used, total))
    return;

  bool fullRedraw = false;
  if (loads.size() != cpuCount_) {
    cpuCount_ = static_cast<unsigned int>(loads.size());
    if (cpuCount_ == 0)
      return;
    resetHistory();
    if (adaptivePixels_)
      pixelsPerCPU_ = automaticPixelsPerCPU(cpuCount_);
    fullRedraw = true;
  }
  if (history_.size() != graphNumCols_) {
    resetHistory();
    fullRedraw = true;
  }

  for (unsigned int column = 1; column < graphNumCols_; ++column)
    history_[column - 1] = history_[column];
  for (unsigned int cpu = 0; cpu < cpuCount_; ++cpu)
    history_[graphNumCols_ - 1][cpu] = colorIndex(loads[cpu]);

  setUsed(used, total);
  drawHistory(fullRedraw ? 1 : 0);
  if (dousedlegends_)
    drawused(0);
}

void CPUHeatMeter::drawHistory(int mandatory) {
  if (history_.empty() || palette_.empty() || width_ <= 0 || height_ <= 0)
    return;

  if (mandatory)
    parent_->clear(x_, y_, width_, height_);

  int rowHeight = static_cast<int>(pixelsPerCPU_);
  if (cpuCount_ > 0 && rowHeight * static_cast<int>(cpuCount_) > height_)
    rowHeight = std::max(1, height_ / static_cast<int>(cpuCount_));

  for (unsigned int column = 0; column < graphNumCols_; ++column) {
    int x = x_ + column * width_ / static_cast<int>(graphNumCols_);
    int nextX = x_ + (column + 1) * width_ /
                         static_cast<int>(graphNumCols_);
    int barWidth = std::max(1, nextX - x);
    for (unsigned int cpu = 0; cpu < cpuCount_; ++cpu) {
      int y = y_ + height_ -
              static_cast<int>((cpu + 1) * rowHeight);
      if (y < y_ || y + rowHeight > y_ + height_)
        continue;
      parent_->setForeground(palette_[history_[column][cpu]]);
      // drawFilledRectangle adds one to each dimension. Extend the newest
      // column and bottom row into the one-pixel margin inside the meter
      // border so the data area does not appear to end with a blank strip.
      int drawWidth = barWidth - 1;
      int drawHeight = rowHeight - 1;
      if (column + 1 == graphNumCols_)
        drawWidth = barWidth;
      if (cpu == 0)
        drawHeight = rowHeight;
      parent_->drawFilledRectangle(x, y, drawWidth, drawHeight);
    }
  }
}

void CPUHeatMeter::draw(void) {
  parent_->setForeground(parent_->foreground());
  parent_->drawRectangle(x_ - 1, y_ - 1, width_ + 2, height_ + 2);
  if (dolegends_) {
    parent_->setForeground(textcolor_);
    int offset = dousedlegends_ ? parent_->textWidth("XXXXXXXXXX")
                               : parent_->textWidth("XXXXXX");
    parent_->drawString(x_ - offset + 1, y_ + height_, title_);
  }
  drawlegend();
  drawHistory(1);
  if (dousedlegends_)
    drawused(1);
}
