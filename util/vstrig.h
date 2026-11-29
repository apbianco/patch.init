// VSTrig: Converts Eurorack V-Trig (+5V active) to Moog-style S-Trig (0V active).
//
// Hardware mapping on patch.Init():
//   - Input:  Gate In 1 (GATE_IN_1 / B10 by default, configurable)
//   - Output: Gate Out 1 (GATE_OUT_1 / B5 by default, configurable)
//   - Optional LED: illuminates the faceplate LED (CV_OUT_2) when trigger is active
//
// Constructor parameters:
//   - in_pin: input pin (defaults to GATE_IN_1)
//   - out_pin: output pin (defaults to GATE_OUT_1)
//   - low_state_time_ms: pulse duration in ms (-1 for gate mode, default)
//
// Usage examples:
//   - Default (Gate In 1 -> Gate Out 1, gate mode):
//       VSTrig trig;
//   - Gate In 2 -> Gate Out 1:
//       VSTrig trig(GATE_IN_2);
//   - Gate In 2 -> Gate Out 2:
//       VSTrig trig(GATE_IN_2, GATE_OUT_2);
//   - Gate In 1 -> Gate Out 1 with 10ms fixed pulse:
//       VSTrig trig(GATE_IN_1, GATE_OUT_1, 10);
//   - With LED indicator:
//       LED led;
//       VSTrig trig;
//       trig.SetLED(&led);
//
// Modes:
//   - Gate Mode (default, low_state_time_ms = -1):
//     Output stays active (LOW) for the full duration of the input gate (HIGH).
//   - Pulse Mode (low_state_time_ms > 0):
//     Output produces an active-low pulse of fixed duration (in ms), even if
//     the incoming V-Trig signal remains held high.
//
// The "Diode Trick" for S-Trig Hardware Interfacing:
//   Vintage Moog and clone modules (such as the 911 Envelope Generator) use
//   S-Trig (Switch Trigger) inputs that are pulled up internally to a positive
//   rail (+10V to +15V) and expect a passive switch-to-ground (open collector).
//   Because patch.Init() GATE_OUT_1 is an active push-pull op-amp buffer (0-5V),
//   driving +5V when inactive can fight the destination's higher pull-up rail,
//   preventing the target module from recognizing release or resetting cleanly.
//
//   To achieve true open-collector behavior without an active converter box,
//   use the "diode trick": place a diode in series with the Gate Out signal:
//
//       patch.Init()                                Destination S-Trig
//       GATE_OUT_1 (Tip) ----|<|------------------> S-Trig Input (Tip)
//                          (Cathode)
//                       (Stripe to Daisy)
//
//       GND (Sleeve)     -------------------------> GND (Sleeve)
//
//   - Cathode (striped end): connects to patch.Init() GATE_OUT_1.
//   - Anode: connects to the destination S-Trig input jack.
//   - Diode type: 1N4148 (standard switching) or Schottky BAT42/1N5819
//     (recommended for lower forward drop ~0.2-0.3V to ensure solid ground).
//   - When active (0V): Gate Out sinks current from the external pull-up through
//     the forward-biased diode to ground, pulling the S-Trig line low to trigger.
//   - When inactive (+5V): The diode blocks the op-amp from sourcing positive
//     voltage into the destination input, allowing it to float high cleanly.

#ifndef VSTRIG_H
#define VSTRIG_H

#include <daisy_patch_sm.h>
#include <daisy.h>

#include "hid/gatein.h"
#include "led.h"
#include "util.h"

using namespace daisy;
using namespace patch_sm;

class VSTrig {
 public:
  VSTrig(Pin in_pin = GATE_IN_1,
         Pin out_pin = GATE_OUT_1,
         int32_t low_state_time_ms = -1):
    in_pin_(in_pin),
    out_pin_(out_pin),
    low_state_time_ms_(low_state_time_ms),
    low_state_time_start_ms_(0.0f),
    v_trigger_state_(VD),
    s_trigger_state_(SU),
    prev_v_trigger_state_(VD),
    prev_s_trigger_state_(SU),
    led_(nullptr),
    debug_(false) {}

  void SetLED(LED *led) {
    led_ = led;
    MaybeSetLedOnOrOff(s_trigger_state_ == SD);
  }

  bool IsActive() const {
    return s_trigger_state_ == SD;
  }

  void SetPulseMode(int32_t duration_ms) {
    low_state_time_ms_ = duration_ms;
  }

  void SetGateMode() {
    low_state_time_ms_ = -1;
  }

  void Init() {
    v_trigger_.Init(in_pin_, true);
    s_trigger_.Init(out_pin_, GPIO::Mode::OUTPUT, GPIO::Pull::NOPULL);
    s_trigger_.Write(s_trigger_state_ == SU);
    MaybeSetLedOnOrOff(false);
    if (debug_) {
      LOG_INFO("System is ready");
    }
  }

  void Print() {
    if (debug_) {
      if (prev_v_trigger_state_ != v_trigger_state_) {
        LOG_INFO("Trig in: %s -> %s",
                 StateToString(prev_v_trigger_state_),
                 StateToString(v_trigger_state_));
        prev_v_trigger_state_ = v_trigger_state_;
      }
      if (prev_s_trigger_state_ != s_trigger_state_) {
        LOG_INFO("Trig out: %s -> %s",
                 StateToString(prev_s_trigger_state_),
                 StateToString(s_trigger_state_));
        prev_s_trigger_state_ = s_trigger_state_;
      }
    }
  }

  void Debug(bool enable = true) {
    debug_ = enable;
  }

  void SetDebug(bool enable = true) {
    debug_ = enable;
  }

  inline void UpdateState() {
    Print();
    switch (s_trigger_state_) {
    case VD:
      break;
    case SD:
      s_trigger_.Write(false);
      MaybeSetLedOnOrOff(true);
      break;
    case VU:
      break;
    case SU:
      s_trigger_.Write(true);
      MaybeSetLedOnOrOff(false);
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

  inline void MaybeSetLedOnOrOff(bool on) {
    if (led_ != nullptr) {
      if (on) {
        led_->On();
      } else {
        led_->Off();
      }
    }
  }

  Pin in_pin_;
  Pin out_pin_;
  int32_t low_state_time_ms_;
  float low_state_time_start_ms_;
  
  State v_trigger_state_;
  State s_trigger_state_;
  State prev_v_trigger_state_;
  State prev_s_trigger_state_;

  GateIn v_trigger_;
  GPIO s_trigger_;
  LED *led_;
  bool debug_;
};

#endif //  VSTRIG_H
