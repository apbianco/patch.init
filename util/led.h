// Control of the onboard patch.Init() faceplate LED (CV_OUT_2 / C1).
//
// Uses a Transcaler to map an input range (default 0.0V to 5.0V) to the
// LED's active illumination range (1.50V to 2.83V) for perceptually linear
// brightness control.
//
// Provides state memorization (MemorizeVoltage / RestoreMemorizedVoltage)
// to allow sharing the LED between continuous monitoring and temporary
// blink/flash status indications, plus null-safe Maybe*Led(LED *led, ...)
// helpers so callers with optional LED pointers avoid repeating nullptr checks.

#ifndef LED_H
#define LED_H

#include "transcaler.h"

// The linearizer maps an input range to a voltage output range that
// make the light coming out of the LED visibly changing throughout
// the range. Otherwise, some values of the range don't really light
// up the LED.
class LED {
public:
  LED() : LED(0.0, 5.0) {}
  LED(float v_min, float v_max) :
    v_max_(v_max), current_voltage_(0.0f),
    memorized_current_voltage_(0.0f),
    last_transition_time_(System::GetNow()),
    debug_(false),
    l_(Transcaler(v_min, v_max, 1.50, 2.83)) {
    SetVoltage(current_voltage_);
  }
  
  ~LED() {
    RestoreMemorizedVoltage();
  }

  void SetDebug() { debug_ = true; }
  
  void SetVoltage(float v) {
    current_voltage_ = v;
    GetHardware()->WriteCvOut(CV_OUT_2, l_.Transcale(v));
    last_transition_time_ = System::GetNow();
    if (debug_) {
      Print();
    }
  }

  void On() {
    SetVoltage(v_max_);
  }

  void OnHalf() {
    SetVoltage(v_max_/2.0f);
  }

  void Off() {
    SetVoltage(0.0f);
  }

  void Alternate(float delay_ms = 500) {
    if (System::GetNow() - last_transition_time_ > delay_ms) {
      current_voltage_ == v_max_ ? Off() : On();
    }
  }

  float MemorizeVoltage() {
    memorized_current_voltage_ = current_voltage_;
    return current_voltage_;
  }

  float RestoreMemorizedVoltage() {
    SetVoltage(memorized_current_voltage_);
    return memorized_current_voltage_;
  }

  void BlockBlink(int n, float delay=250) {
    MemorizeVoltage();
    for (auto count = 0; count < n; count += 1) {
      SetVoltage(v_max_);
      System::Delay(delay);
      SetVoltage(0.0f);
      System::Delay(delay);
    }
    RestoreMemorizedVoltage();
  }

  void Print() {
    LOG_INFO("LED: current_voltage_: %s, memorized_current_voltage_: %s, "
	     "v_max_: %s, last_transition_time_: %d",
	     f2a(current_voltage_),
	     f2a(memorized_current_voltage_),
	     f2a(v_max_), last_transition_time_);
  }
  
 private:
  float v_max_;
  float current_voltage_;
  float memorized_current_voltage_;
  uint32_t last_transition_time_;
  bool debug_;
  Transcaler l_;
};

// Null-safe LED helpers for callers holding an optional LED pointer.
inline void MaybeOnOffLed(LED *led, bool on, bool half = false) {
  if (led == nullptr) {
    return;
  }
  if (on) {
    if (half) {
      led->OnHalf();
    } else {
      led->On();
    }
  } else {
    led->Off();
  }
}

inline void MaybeSetVoltageLed(LED *led, float v) {
  if (led != nullptr) {
    led->SetVoltage(v);
  }
}

inline void MaybeMemorizeLed(LED *led) {
  if (led != nullptr) {
    led->MemorizeVoltage();
  }
}

inline void MaybeRestoreLed(LED *led) {
  if (led != nullptr) {
    led->RestoreMemorizedVoltage();
  }
}

inline void MaybeAlternateLed(LED *led, float delay_ms = 500) {
  if (led != nullptr) {
    led->Alternate(delay_ms);
  }
}

inline void MaybeBlockBlinkLed(LED *led, int n, float delay = 250) {
  if (led != nullptr) {
    led->BlockBlink(n, delay);
  }
}

#endif  // LED_H
