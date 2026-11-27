// VSTrig: Converts Eurorack V-Trig (+5V active) to Moog-style S-Trig (0V active).
//
// Hardware mapping on patch.Init():
//   - Input:  Gate In 1 (DaisyPatchSM::B10 by default, configurable)
//   - Output: Gate Out 1 (DaisyPatchSM::B5 by default, configurable)
//
// Constructor parameters:
//   - in_pin: input pin (defaults to Gate In 1 / B10)
//   - out_pin: output pin (defaults to Gate Out 1 / B5)
//   - low_state_time_ms: pulse duration in ms (-1 for gate mode, default)
//
// Usage examples:
//   - Default (Gate In 1 -> Gate Out 1, gate mode):
//       VSTrig trig;
//   - Gate In 2 -> Gate Out 1:
//       VSTrig trig(DaisyPatchSM::B9);
//   - Gate In 2 -> Gate Out 2:
//       VSTrig trig(DaisyPatchSM::B9, DaisyPatchSM::B6);
//   - Gate In 1 -> Gate Out 1 with 10ms fixed pulse:
//       VSTrig trig(DaisyPatchSM::B10, DaisyPatchSM::B5, 10);
//
// Modes:
//   - Gate Mode (default, low_state_time_ms = -1):
//     Output stays active (LOW) for the full duration of the input gate (HIGH).
//   - Pulse Mode (low_state_time_ms > 0):
//     Output produces an active-low pulse of fixed duration (in ms), even if
//     the incoming V-Trig signal remains held high.

#ifndef VSTRIG_H
#define VSTRIG_H

#include <daisy_patch_sm.h>
#include <daisy.h>

#include "hid/gatein.h"

using namespace daisy;
using namespace patch_sm;

class VSTrig {
 public:
  VSTrig(Pin in_pin = DaisyPatchSM::B10,
         Pin out_pin = DaisyPatchSM::B5,
         int32_t low_state_time_ms = -1):
    in_pin_(in_pin),
    out_pin_(out_pin),
    low_state_time_ms_(low_state_time_ms),
    low_state_time_start_ms_(0.0f),
    v_trigger_state_(VD),
    s_trigger_state_(SU),
    debug_(false) {}

  void Init() {
    v_trigger_.Init(in_pin_, true);
    s_trigger_.Init(out_pin_, GPIO::Mode::OUTPUT, GPIO::Pull::NOPULL);
    s_trigger_.Write(s_trigger_state_ == SU);
  }

  void Print() {
    if (debug_) {
      LOG_INFO_EVERY_MS(20, "v_trigger: %s, s_trigger: %s",
			StateToString(v_trigger_state_),
			StateToString(s_trigger_state_));
    }
  }

  void Debug() {
    debug_ = true;
  }

  inline void UpdateState() {
    Print();
    switch (s_trigger_state_) {
    case VD:
      break;
    case SD:
      s_trigger_.Write(false);
      break;
    case VU:
      break;
    case SU:
      s_trigger_.Write(true);
      break;
    }
  }

  void Process() {
    // VD|SU + V up --> VU|SD
    if (v_trigger_state_ == VD && s_trigger_state_ == SU) {
      if (v_trigger_.State() == true) {
	v_trigger_state_ = VU;
	s_trigger_state_ = SD;
	low_state_time_start_ms_ = System::GetNow();
      }
      goto done;
    }
    // 1- VU|SD + V down     --> VD|SU
    // 2- VU|SD + Δt if ∃ Δt --> VU|SU
    if (v_trigger_state_ == VU && s_trigger_state_ == SD) {
      if (v_trigger_.State() == false) {
	v_trigger_state_ = VD;
	s_trigger_state_ = SU;
      }
      if (low_state_time_ms_ > 0 &&
	  System::GetNow() - low_state_time_start_ms_ > low_state_time_ms_) {	
	s_trigger_state_ = SU;
      }
      goto done;
    }
    // VU|SU + V down --> VD|SU
    if (v_trigger_state_ == VU && s_trigger_state_ == SU) {
      if (v_trigger_.State() == false) {
	v_trigger_state_ = VD;
      }
      goto done;
    }
    // VU|SU is not attainable.
    if (v_trigger_state_ == VU && s_trigger_state_ == SU) {
      LOG_ERROR("VU|SU can't exist");
      goto done;
    }
  done:
    UpdateState();	   
  }

 private:

  enum State {
    VD,			 // V-trigger down,
    SD,			 // S-trigger down,
    VU,			 // V-trigger up,
    SU,			 // S-trigger up
  };

  const char *StateToString(State s) {
    switch(s) {
    case VD: return "VD"; break;
    case SD: return "SD"; break;
    case VU: return "VU"; break;
    case SU: return "SU"; break;
    }
    return "???";
  }

  Pin in_pin_;
  Pin out_pin_;
  int32_t low_state_time_ms_;
  float low_state_time_start_ms_;
  
  State v_trigger_state_;
  State s_trigger_state_;

  GateIn v_trigger_;
  GPIO s_trigger_;
  bool debug_;
};

#endif //  VSTRIG_H
