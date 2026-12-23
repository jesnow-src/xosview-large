//
//  CPU utilization history heat map.
//

#ifndef _CPUHEATMETER_H_
#define _CPUHEATMETER_H_

#include "fieldmeter.h"

#include <cstdint>
#include <vector>

class CPUHeatMeter : public FieldMeter {
public:
  explicit CPUHeatMeter(XOSView *parent);
  ~CPUHeatMeter(void) override;

  const char *name(void) const override { return "CPUHeatMeter"; }
  void checkevent(void) override;
  void checkResources(void) override;
  void draw(void) override;
  int preferredHeight(void) const override;

  static unsigned int countCPUs(void);

protected:
  // Platform backends fill one normalized utilization value per CPU and the
  // aggregate used/total values for the ordinary percentage label.
  bool collect(std::vector<double> &loads, double &used, double &total);

  unsigned int cpuCount_;
  unsigned int pixelsPerCPU_;
  unsigned int graphNumCols_;
  std::vector<std::vector<unsigned char> > history_;
  std::vector<unsigned long> palette_;
  std::vector<uint64_t> previous_;
  bool adaptivePixels_;
  bool initialized_;

private:
  void drawHistory(int mandatory);
  void resetHistory(void);
  unsigned char colorIndex(double value) const;
};

#endif
