// Potentiometer (knob) handling for the four patch.Init() knobs.
//
// Knob specializes CV_ with dual-segment piecewise linear calibration
// mapping physical rotation (CCW, center, CW) to normalized [0.0, 1.0] output.
//
// Factory helpers CreateKnob1() through CreateKnob4() provide pre-calibrated
// instances for the four onboard potentiometers.

#ifndef KNOBS_H
#define KNOBS_H

#include <daisy_patch_sm.h>
#include <daisysp.h>
#include <daisy.h>

#include "cv_.h"
#include "transcaler.h"

using namespace daisy;
using namespace patch_sm;

// The Knob class is a CV_ whose transcalers are initialized with
// three (start/mid/end) calibration values mapped to a 0.0 - 0.5 -
// 1.0 output.
class Knob : public CV_ {
public:
  Knob(int cv_index,
       LinearCalibrationValues kcv,
       int factor=1000, int sensitivity=100) :
    CV_(cv_index, factor, sensitivity) {
      l1_ = Transcaler(kcv.true_min, kcv.true_med, 0.0f, 0.5f);
      l2_ = Transcaler(kcv.true_med, kcv.true_max, 0.5f, 1.0f);
      true_med_ = kcv.true_med;
    }
};

// Direct constructor for the knobs 1 to 4, properly compensated

Knob CreateKnob1() {
  return Knob(KNOB_1, {-0.01260, 0.46364, 0.99676});
}

Knob CreateKnob2() {
  return Knob(KNOB_2, {-0.01940, 0.46142, 0.99630});
}

Knob CreateKnob3() {
  return Knob(KNOB_3, {-0.01379, 0.46813, 0.99758});
}

Knob CreateKnob4() {
  return Knob(KNOB_4, {-0.01611, 0.46630, 0.99911});
}

#endif  // KNOB_H
