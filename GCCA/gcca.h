// Gate Controlled Chord Arpeggiator (GCCA) for Electrosmith patch.Init().
//
// Hardware mapping:
//   - Knob 1 (KNOB_1): Active chord selection from kChordTable
//   - CV In 1 (CV_IN_1): Bipolar (-5V .. +5V) chord modulation added directly
//                      to Knob 1 (with Knob 1 at noon, -5V -> min, +5V -> max).
//                      Uses a midpoint-centered non-linear curve: slow inside
//                      midpoint +/- 1/8 ([0.375, 0.625]), accelerating outside.
//   - Knob 2 (KNOB_2 / CV_2): Base octave / root selection (C0 = 0V .. C5 = 5V)
//   - Knob 3 (KNOB_3 / CV_3): Number of notes to play in the chord sequence
//                      (0 = no notes played .. kMaxNotes = 5 notes)
//   - Knob 4 (KNOB_4 / CV_4): Tuning trim adding 0 .. +1 semitone (0 .. +1/12 V)
//                      starting on the 2nd note of a chord (steps 2..5)
//   - Toggle Switch:   UP   = Gate-controlled (advance on Gate In 1 rising edge)
//                      DOWN = Auto-loop at fixed loop_interval_ms (default 500ms)
//   - Push Button:     Start / Stop toggle (boots in STOPPED mode with the
//                      faceplate LED pulsing smoothly at 0.5 Hz)
//   - Gate In 1:       External clock/trigger input (active when running & toggle UP)
//   - Gate Out 1:      Emits a 10ms trigger pulse each time a note is played
//   - CV Out 1:        1V/oct pitch CV output (0.0V .. 5.0V)
//   - Faceplate LED:   Flashes on boot, breathes at 0.5 Hz when stopped, and
//                      pulses with each played note when running

#ifndef GCCA_H
#define GCCA_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "cv.h"
#include "gate.h"
#include "knobs.h"
#include "led.h"
#include "toggle_switch.h"
#include "transcaler.h"
#include "util.h"

namespace gcca {

// Maximum number of notes per chord sequence.
constexpr size_t kMaxNotes = 5;

// patch.Init() CV Out 1 physical voltage bounds (1V/oct).
constexpr float kMinCvOutVolts = 0.0f;
constexpr float kMaxCvOutVolts = 5.0f;

// Octave range controlled by Knob 2 (C0 = 0V .. C5 = 5V).
constexpr int kMinOctave = 0;
constexpr int kMaxOctave = 5;

// Default timing parameters (milliseconds).
constexpr uint32_t kDefaultLoopIntervalMs = 500;
constexpr uint32_t kDefaultTrigLengthMs   = 10;

// Stopped-mode LED breathing parameters (0.5 Hz = 2000ms full period).
constexpr uint32_t kStoppedBreathPeriodMs = 2000;
constexpr uint32_t kStoppedBreathUpdateMs = 10;
constexpr float    kLedMaxVolts           = 5.0f;
constexpr float    kTwoPi                 = 6.28318530717958647692f;

// Convert a semitone offset into a 1V/oct voltage offset.
constexpr float SemitonesToVolts(int semitones) {
  return static_cast<float>(semitones) / 12.0f;
}

// 1V/oct CV Out 1 pitch-tracking calibration constants.
// Pivots around kCalCenterVolts (C2 = 2.0V), which stays fixed and in tune.
//
// How to calibrate with a tuner:
//   1. Set Knob 2 to C2 (2.0V) and tune your synth so C2 is dead-on (0 cents).
//   2. Switch up to C3 (or C4) and measure the pitch error in cents per octave:
//      - If high octaves are FLAT by N cents/oct, set kCalHighCentsPerOctave = +N.
//      - If high octaves are SHARP by N cents/oct, set kCalHighCentsPerOctave = -N.
//   3. Switch down to C1 and measure the pitch error in cents:
//      - If C1 is SHARP by N cents, set kCalLowCentsPerOctave = +N.
//      - If C1 is FLAT by N cents, set kCalLowCentsPerOctave = -N.
//   (For a linear DAC gain error, low and high errors match in sign and
//    magnitude, so setting kCalCentsPerOctave alone corrects the full range.)
constexpr float kCalCenterVolts        = 2.0f; // C2 (mid octave center point)
constexpr float kCalCentsPerOctave     = 0.0f; // + widens octaves, - narrows octaves
constexpr float kCalLowCentsPerOctave  = kCalCentsPerOctave;
constexpr float kCalHighCentsPerOctave = kCalCentsPerOctave;

// Apply piecewise-linear 1V/oct tracking correction pivoted at kCalCenterVolts.
constexpr float CalibratePitchVolts(float nominal_v) {
  float delta = nominal_v - kCalCenterVolts;
  float cents_per_oct = (delta < 0.0f) ? kCalLowCentsPerOctave
                                       : kCalHighCentsPerOctave;
  float scale = 1.0f + (cents_per_oct / 1200.0f);
  return kCalCenterVolts + delta * scale;
}

// Knob 4 (CV_4) tuning offset applied starting on the 2nd note of a chord (steps 1..4).
constexpr size_t kTuneStartStep = 1;
constexpr float  kTuneMaxVolts  = SemitonesToVolts(1); // +1 semitone (+1/12 V)

// CV In 1 bipolar modulation parameters (-5V .. +5V added to Knob 1).
constexpr float kCvNoiseThresholdVolts = 0.05f;
constexpr float kCv1FullSpanVolts      = 10.0f;  // -5V..+5V maps to -0.5..+0.5
constexpr float kChordCurveKnee        = 0.125f; // 1/8 above/below midpoint (0.5)
constexpr float kChordCenterSlope      = 0.4f;   // Slower rate of change near center

// Clamp a float value to [lo, hi].
inline float Clamp(float v, float lo, float hi) {
  if (v < lo) {
    return lo;
  }
  if (v > hi) {
    return hi;
  }
  return v;
}

// Non-linear shaping curve for Knob 1 + CV1 in [0.0, 1.0]:
// - Symmetric around midpoint 0.5 (Knob 1 at noon, CV1 at 0V).
// - Inside [0.375, 0.625] (midpoint +/- 1/8): gentle linear slope (kChordCenterSlope).
// - Outside [0.375, 0.625]: C1-continuous quadratic acceleration to 0.0 and 1.0.
inline float ShapeChordControl(float u) {
  u = Clamp(u, 0.0f, 1.0f);
  float d = u - 0.5f;
  float a = std::fabs(d);
  float sign = (d < 0.0f) ? -1.0f : 1.0f;

  float y = 0.0f;
  if (a <= kChordCurveKnee) {
    y = kChordCenterSlope * a;
  } else {
    constexpr float kOuterSpan = 0.5f - kChordCurveKnee;          // 0.375
    constexpr float kKneeOut   = kChordCenterSlope * kChordCurveKnee;
    constexpr float kC1        = kChordCenterSlope * kOuterSpan;
    constexpr float kC2        = (0.5f - kKneeOut) - kC1;
    float t = (a - kChordCurveKnee) / kOuterSpan;                 // [0.0, 1.0]
    y = kKneeOut + kC1 * t + kC2 * t * t;
  }
  return Clamp(0.5f + sign * y, 0.0f, 1.0f);
}

// Format a 1V/oct voltage (relative to C0 = 0.0V) into a note name and octave,
// e.g. 0.0V -> "C0", 2.33333V -> "E2", 3.0V -> "C3".
inline void FormatNoteFromVolts(float volts, char *buf, size_t buf_size) {
  constexpr const char *kNoteNames[12] = {
    "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"
  };
  int total_semitones = static_cast<int>(volts * 12.0f + 0.5f);
  if (total_semitones < 0) {
    total_semitones = 0;
  }
  int note_idx = total_semitones % 12;
  int note_oct = total_semitones / 12;
  snprintf(buf, buf_size, "%s%d", kNoteNames[note_idx], note_oct);
}

// A single chord entry storing up to kMaxNotes 1V/oct pitch offsets
// relative to the base octave root (C).
struct Chord {
  const char *name;
  float notes_v[kMaxNotes];
};

// 1V/oct chord table (24 C-rooted chords, up to kMaxNotes = 5 notes per chord).
// Ordered for smooth voice-leading sweeps from darkest/tense (-5V) through
// open/neutral center (0V / noon) to brightest/ethereal (+5V).
// Note intervals are expressed in semitones above the root and converted
// at compile time to 1V/oct voltages.
constexpr Chord kChordTable[] = {
  // Phrygian dark b2 + b7: C,  Db,  G,   Bb,  C'
  //                        Do, Réb, Sol, Sib, Do'
  { "Phrygian",   { SemitonesToVolts(0), SemitonesToVolts(1), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(12) } },
  // Diminished 7th + octave: C,  Eb,  Gb,   A,  C'
  //                          Do, Mib, Solb, La, Do'
  { "Dim7",       { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(6),
                    SemitonesToVolts(9), SemitonesToVolts(12) } },
  // Half-diminished 9th / m9b5: C,  Eb,  Gb,   Bb,  D'
  //                             Do, Mib, Solb, Sib, Ré'
  { "HalfDim7",   { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(6),
                    SemitonesToVolts(10), SemitonesToVolts(14) } },
  // Minor 11th voicing: C,  Eb,  G,   Bb,  F'
  //                     Do, Mib, Sol, Sib, Fa'
  { "Min11",      { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(17) } },
  // Minor 9th / Min7 voicing: C,  Eb,  G,   Bb,  D'
  //                           Do, Mib, Sol, Sib, Ré'
  { "Min9",       { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(14) } },
  // Minor 6/9 Dorian voicing: C,  Eb,  G,   A,  D'
  //                           Do, Mib, Sol, La, Ré'
  { "Min6/9",     { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(9), SemitonesToVolts(14) } },
  // Minor Major 9th: C,  Eb,  G,   B,  D'
  //                  Do, Mib, Sol, Si, Ré'
  { "MinMaj9",    { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(11), SemitonesToVolts(14) } },
  // Minor add9 + minor 10th: C,  Eb,  G,   D',  Eb'
  //                          Do, Mib, Sol, Ré', Mib'
  { "MinAdd9",    { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(14), SemitonesToVolts(15) } },
  // Minor triad + octave + minor 10th: C,  Eb,  G,   C',  Eb'
  //                                    Do, Mib, Sol, Do', Mib'
  { "Minor",      { SemitonesToVolts(0), SemitonesToVolts(3), SemitonesToVolts(7),
                    SemitonesToVolts(12), SemitonesToVolts(15) } },
  // Quartal stacked fourths: C,  F,  Bb,  Eb',  G'
  //                          Do, Fa, Sib, Mib', Sol'
  { "Quartal",    { SemitonesToVolts(0), SemitonesToVolts(5), SemitonesToVolts(10),
                    SemitonesToVolts(15), SemitonesToVolts(19) } },
  // Dominant 9th suspended 4th: C,  F,  G,   Bb,  D'
  //                             Do, Fa, Sol, Sib, Ré'
  { "9sus4",      { SemitonesToVolts(0), SemitonesToVolts(5), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(14) } },
  // Fifths & octaves: C,  G,   C',  G',   C''
  //                   Do, Sol, Do', Sol', Do''
  { "Power",      { SemitonesToVolts(0), SemitonesToVolts(7), SemitonesToVolts(12),
                    SemitonesToVolts(19), SemitonesToVolts(24) } },
  // Suspended 2nd + octave + 9th: C,  D,  G,   C',  D'
  //                               Do, Ré, Sol, Do', Ré'
  { "Sus2",       { SemitonesToVolts(0), SemitonesToVolts(2), SemitonesToVolts(7),
                    SemitonesToVolts(12), SemitonesToVolts(14) } },
  // Suspended 4th + octave + 11th: C,  F,  G,   C',  F'
  //                                Do, Fa, Sol, Do', Fa'
  { "Sus4",       { SemitonesToVolts(0), SemitonesToVolts(5), SemitonesToVolts(7),
                    SemitonesToVolts(12), SemitonesToVolts(17) } },
  // Major triad + octave + 10th: C,  E,  G,   C',  E'
  //                              Do, Mi, Sol, Do', Mi'
  { "Major",      { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(12), SemitonesToVolts(16) } },
  // Major pentatonic: C,  D,  E,  G,   A
  //                   Do, Ré, Mi, Sol, La
  { "Pentatonic", { SemitonesToVolts(0), SemitonesToVolts(2), SemitonesToVolts(4),
                    SemitonesToVolts(7), SemitonesToVolts(9) } },
  // Major add9 + 10th: C,  E,  G,   D',  E'
  //                    Do, Mi, Sol, Ré', Mi'
  { "Add9",       { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(14), SemitonesToVolts(16) } },
  // Major 6/9 voicing: C,  E,  G,   A,  D'
  //                    Do, Mi, Sol, La, Ré'
  { "Maj6/9",     { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(9), SemitonesToVolts(14) } },
  // Major 9th / Maj7 voicing: C,  E,  G,   B,  D'
  //                           Do, Mi, Sol, Si, Ré'
  { "Maj9",       { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(11), SemitonesToVolts(14) } },
  // Lydian Maj7#11 voicing: C,  E,  G,   B,  F#'
  //                         Do, Mi, Sol, Si, Fa#'
  { "Lydian",     { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(11), SemitonesToVolts(18) } },
  // Dominant 9th / Dom7 voicing: C,  E,  G,   Bb,  D'
  //                              Do, Mi, Sol, Sib, Ré'
  { "Dom9",       { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(14) } },
  // Dominant 7#9 Hendrix voicing: C,  E,  G,   Bb,  D#'
  //                               Do, Mi, Sol, Sib, Ré#'
  { "Dom7#9",     { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(7),
                    SemitonesToVolts(10), SemitonesToVolts(15) } },
  // Augmented Major 9th: C,  E,  G#,   B,  D'
  //                      Do, Mi, Sol#, Si, Ré'
  { "AugMaj9",    { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(8),
                    SemitonesToVolts(11), SemitonesToVolts(14) } },
  // Augmented triad + octave + 10th: C,  E,  G#,   C',  E'
  //                                  Do, Mi, Sol#, Do', Mi'
  { "Aug",        { SemitonesToVolts(0), SemitonesToVolts(4), SemitonesToVolts(8),
                    SemitonesToVolts(12), SemitonesToVolts(16) } },
};

constexpr size_t kNumChords = sizeof(kChordTable) / sizeof(kChordTable[0]);

// Tracks the operating mode of the application and reports transitions
// cleanly via LOG_INFO (inspired by CVRecorder::State).
class State {
 public:
  enum StateValue {
    STOPPED,
    GATE_CONTROLLED,
    AUTO_LOOP,
  };

  State() :
    state_(STOPPED),
    prev_(STOPPED),
    reported_(false),
    last_transition_ms_(System::GetNow()),
    prev_duration_ms_(0) {}

  void AdvanceTo(StateValue v) {
    if (v == state_) {
      return;
    }
    uint32_t now = System::GetNow();
    prev_ = state_;
    prev_duration_ms_ = now - last_transition_ms_;
    last_transition_ms_ = now;
    state_ = v;
    reported_ = false;
  }

  StateValue GetState() const { return state_; }

  const char *GetStateAsString() const {
    return StateValueToString(state_);
  }

  void Report() {
    if (!reported_) {
      LOG_INFO("%s (%lu ms) --> %s",
               StateValueToString(prev_),
               static_cast<unsigned long>(prev_duration_ms_),
               StateValueToString(state_));
      reported_ = true;
    }
  }

 private:
  StateValue state_;
  StateValue prev_;
  bool reported_;
  uint32_t last_transition_ms_;
  uint32_t prev_duration_ms_;

  static const char *StateValueToString(StateValue v) {
    switch (v) {
    case STOPPED:
      return "STOPPED";
    case GATE_CONTROLLED:
      return "GATE_CONTROLLED";
    case AUTO_LOOP:
      return "AUTO_LOOP";
    }
    return "???";
  }
};

// Main Gate Controlled Chord Arpeggiator controller.
class GCCA {
 public:
  GCCA(uint32_t loop_interval_ms = kDefaultLoopIntervalMs,
       uint32_t trig_length_ms   = kDefaultTrigLengthMs) :
    loop_interval_ms_(loop_interval_ms),
    trig_length_ms_(trig_length_ms),
    running_(false),
    num_notes_(0),
    octave_(kMinOctave),
    chord_index_(0),
    current_step_(0),
    last_note_time_ms_(0),
    last_voltage_(0.0f),
    chord_knob_val_(0.0f),
    cv1_volts_(0.0f),
    tune_offset_v_(0.0f),
    breath_start_ms_(0),
    last_breath_update_ms_(0),
    chord_knob_(CreateKnob1()),
    cv_in1_(CreateCVIn1()),
    octave_knob_(CreateKnob2()),
    notes_knob_(CreateKnob3()),
    tune_knob_(CreateKnob4()),
    cv_out_(),
    gate_in_(CreateInGate1()),
    gate_out_(CreateOutGate1()),
    toggle_(),
    led_(nullptr),
    led_is_on_(false),
    debug_(false) {}

  // Post-hardware initialization. Must be called after InitHardware().
  // Boots in STOPPED mode until Start() / ToggleRunning() is invoked.
  bool Init(State *state = nullptr) {
    gate_in_.Init();
    gate_out_.Init();
    toggle_.Init();

    ReadKnobs(/* force_update= */true);
    uint32_t now = System::GetNow();
    running_ = false;
    last_note_time_ms_ = now;
    breath_start_ms_ = now;
    last_breath_update_ms_ = now - kStoppedBreathUpdateMs;
    float initial_v = Clamp(CalibratePitchVolts(static_cast<float>(octave_)),
                            kMinCvOutVolts, kMaxCvOutVolts);
    cv_out_.SetVoltage(initial_v);
    last_voltage_ = initial_v;

    if (state != nullptr) {
      state->AdvanceTo(State::STOPPED);
    }
    return true;
  }

  void SetLED(LED *led) {
    led_ = led;
    led_is_on_ = false;
  }

  void SetDebug(bool enable = true) {
    debug_ = enable;
    if (enable) {
      gate_in_.SetDebug();
      gate_out_.SetDebug();
      cv_out_.SetDebug();
      cv_in1_.SetDebug();
    }
  }

  // Start emitting notes (beginning from step 0).
  void Start(State *state = nullptr) {
    if (running_) {
      return;
    }
    running_ = true;
    current_step_ = 0;
    if (led_ != nullptr) {
      led_->Off();
      led_is_on_ = false;
    }
    State::StateValue target_mode =
      toggle_.IsUp() ? State::GATE_CONTROLLED : State::AUTO_LOOP;
    if (target_mode == State::AUTO_LOOP) {
      // Emit the first note immediately when starting in auto-loop mode.
      last_note_time_ms_ = System::GetNow() - loop_interval_ms_;
    }
    if (state != nullptr) {
      state->AdvanceTo(target_mode);
    }
    LOG_INFO("GCCA started");
    Print();
  }

  // Stop emitting notes and resume the 0.5 Hz stopped-mode LED pulse.
  void Stop(State *state = nullptr) {
    if (!running_) {
      return;
    }
    running_ = false;
    uint32_t now = System::GetNow();
    breath_start_ms_ = now;
    last_breath_update_ms_ = now - kStoppedBreathUpdateMs;
    if (state != nullptr) {
      state->AdvanceTo(State::STOPPED);
    }
    LOG_INFO("GCCA stopped");
  }

  // Toggle between STOPPED and running states.
  void ToggleRunning(State *state = nullptr) {
    if (running_) {
      Stop(state);
    } else {
      Start(state);
    }
  }

  bool IsRunning() const { return running_; }

  // Reset the arpeggiator step back to the first note of the current chord.
  void ResetSequence() {
    current_step_ = 0;
    LOG_INFO("Sequence reset to step 0");
  }

  // Main non-blocking processing step; invoke on every main loop iteration.
  void Process(State *state) {
    ReadKnobs(/* force_update= */false);

    // Always poll Gate In 1 so edge detection stays synchronized across
    // start/stop and mode switches.
    Gate_::State gate_state = Gate_::OFF;
    bool gate_changed = gate_in_.GetStateIfChange(&gate_state);

    // Always service Gate Out 1 so any active 10ms pulse finishes cleanly
    // even if stopped mid-pulse.
    gate_out_.UpdatePulse();

    if (!running_) {
      if (state != nullptr) {
        state->AdvanceTo(State::STOPPED);
      }
      UpdateStoppedLedBreath();
      return;
    }

    // Update operating mode from the 2-position toggle switch:
    //   UP   -> GATE_CONTROLLED (advance on Gate In 1 rising edge)
    //   DOWN -> AUTO_LOOP (loop automatically at fixed loop_interval_ms_)
    State::StateValue target_mode =
      toggle_.IsUp() ? State::GATE_CONTROLLED : State::AUTO_LOOP;
    bool mode_changed = (state != nullptr && state->GetState() != target_mode);
    if (mode_changed) {
      state->AdvanceTo(target_mode);
      if (target_mode == State::AUTO_LOOP) {
        // Trigger promptly when switching into auto-loop mode.
        last_note_time_ms_ = System::GetNow() - loop_interval_ms_;
      }
    }

    if (num_notes_ > 0) {
      if (target_mode == State::GATE_CONTROLLED) {
        if (gate_changed && gate_state == Gate_::ON) {
          PlayNextNote();
        }
      } else {
        uint32_t now = System::GetNow();
        if (now - last_note_time_ms_ >= loop_interval_ms_) {
          PlayNextNote();
        }
      }
    } else if (target_mode == State::GATE_CONTROLLED &&
               gate_changed && gate_state == Gate_::ON) {
      LOG_INFO("Gate In 1 received (muted: notes=0)");
    }

    // Service the 10ms trigger pulse on Gate Out 1 and mirror it to the LED.
    gate_out_.UpdatePulse();
    SyncLedToGateOut();
  }

  // Play the current note in the chord sequence, emit the 10ms trigger pulse
  // on Gate Out 1, and advance the step index.
  void PlayNextNote() {
    if (num_notes_ == 0) {
      return;
    }
    if (current_step_ >= num_notes_) {
      current_step_ = 0;
    }

    const Chord &chord = kChordTable[chord_index_];
    float raw_voltage = static_cast<float>(octave_) + chord.notes_v[current_step_];
    float tune_v = (current_step_ >= kTuneStartStep) ? tune_offset_v_ : 0.0f;
    float calibrated_voltage = CalibratePitchVolts(raw_voltage) + tune_v;
    float clamped_voltage = Clamp(calibrated_voltage, kMinCvOutVolts, kMaxCvOutVolts);

    // Output 1V/oct pitch CV first so it settles before the trigger pulse fires.
    cv_out_.SetVoltage(clamped_voltage);
    last_voltage_ = clamped_voltage;

    // Emit the 10ms trigger on Gate Out 1.
    gate_out_.ArmPulse(trig_length_ms_);
    gate_out_.UpdatePulse();
    SyncLedToGateOut();

    last_note_time_ms_ = System::GetNow();

#ifdef LOG_ON
    char note_name[16];
    FormatNoteFromVolts(raw_voltage, note_name, sizeof(note_name));
    if (calibrated_voltage < kMinCvOutVolts || calibrated_voltage > kMaxCvOutVolts) {
      LOG_INFO("Play: %s (base=C%d, chord=%s, step=%u/%u, cv=%sV [clamped from %sV], tune=+%sc)",
               note_name,
               octave_,
               chord.name,
               static_cast<unsigned int>(current_step_ + 1),
               static_cast<unsigned int>(num_notes_),
               f2a(clamped_voltage),
               f2a(calibrated_voltage),
               f2a(tune_v * 1200.0f));
    } else {
      LOG_INFO("Play: %s (base=C%d, chord=%s, step=%u/%u, cv=%sV, tune=+%sc)",
               note_name,
               octave_,
               chord.name,
               static_cast<unsigned int>(current_step_ + 1),
               static_cast<unsigned int>(num_notes_),
               f2a(clamped_voltage),
               f2a(tune_v * 1200.0f));
    }
#endif

    current_step_ = (current_step_ + 1) % num_notes_;
  }

  void Print() const {
    LOG_INFO("GCCA [%s]: chord=%s (%u/%u), notes=%u/%u, oct=C%d, "
             "interval=%lums, trig=%lums, step=%u, cv=%sV, cv1=%sV, "
             "tune=+%sc (+%sV)",
             running_ ? "RUNNING" : "STOPPED",
             kChordTable[chord_index_].name,
             static_cast<unsigned int>(chord_index_ + 1),
             static_cast<unsigned int>(kNumChords),
             static_cast<unsigned int>(num_notes_),
             static_cast<unsigned int>(kMaxNotes),
             octave_,
             static_cast<unsigned long>(loop_interval_ms_),
             static_cast<unsigned long>(trig_length_ms_),
             static_cast<unsigned int>(current_step_),
             f2a(last_voltage_),
             f2a(cv1_volts_),
             f2a(tune_offset_v_ * 1200.0f),
             f2a(tune_offset_v_));
  }

 private:
  void ReadKnobs(bool force_update) {
    bool changed = false;

    // Knob 1 + CV In 1: chord selection from kChordTable.
    // CV1 (-5V..+5V) is normalized to [-0.5, +0.5] and added directly to Knob 1
    // so that with Knob 1 at noon (0.5), -5V reaches 0.0 and +5V reaches 1.0.
    // The combined value is passed through ShapeChordControl() for slower
    // movement within midpoint +/- 1/8 and accelerating movement outside.
    bool chord_input_changed = force_update;
    float chord_val = 0.0f;
    if (chord_knob_.GetCalibratedValueAndIndicateChange(&chord_val) || force_update) {
      chord_knob_val_ = Clamp(chord_val, 0.0f, 1.0f);
      chord_input_changed = true;
    }
    float cv1_val = 0.0f;
    if (cv_in1_.GetCalibratedValueAndIndicateChange(&cv1_val) || force_update) {
      if (std::fabs(cv1_val) <= kCvNoiseThresholdVolts) {
        cv1_val = 0.0f;
      }
      cv1_volts_ = Clamp(cv1_val, -5.0f, 5.0f);
      chord_input_changed = true;
    }
    if (chord_input_changed) {
      float combined = Clamp(chord_knob_val_ + (cv1_volts_ / kCv1FullSpanVolts),
                             0.0f, 1.0f);
      float shaped = ShapeChordControl(combined);
      size_t new_chord = static_cast<size_t>(shaped * kNumChords);
      if (new_chord >= kNumChords) {
        new_chord = kNumChords - 1;
      }
      if (new_chord != chord_index_) {
        chord_index_ = new_chord;
        changed = true;
      }
    }

    // Knob 2 (CV_2): base octave / root selection (C0 .. C5).
    float octave_val = 0.0f;
    if (octave_knob_.GetCalibratedValueAndIndicateChange(&octave_val) || force_update) {
      octave_val = Clamp(octave_val, 0.0f, 1.0f);
      int num_octaves = (kMaxOctave - kMinOctave) + 1;
      int new_octave = kMinOctave + static_cast<int>(octave_val * num_octaves);
      if (new_octave > kMaxOctave) {
        new_octave = kMaxOctave;
      }
      if (new_octave != octave_) {
        octave_ = new_octave;
        changed = true;
      }
    }

    // Knob 3 (CV_3): number of notes to play (0 .. kMaxNotes).
    // Divided into (kMaxNotes + 1) equal bins so 0 and kMaxNotes are
    // reliably reachable at the potentiometer endpoints.
    float notes_val = 0.0f;
    if (notes_knob_.GetCalibratedValueAndIndicateChange(&notes_val) || force_update) {
      notes_val = Clamp(notes_val, 0.0f, 1.0f);
      size_t new_num_notes = static_cast<size_t>(notes_val * (kMaxNotes + 1));
      if (new_num_notes > kMaxNotes) {
        new_num_notes = kMaxNotes;
      }
      if (new_num_notes != num_notes_) {
        bool was_silent = (num_notes_ == 0);
        num_notes_ = new_num_notes;
        if (num_notes_ == 0 || current_step_ >= num_notes_) {
          current_step_ = 0;
        }
        if (was_silent && num_notes_ > 0) {
          last_note_time_ms_ = System::GetNow() - loop_interval_ms_;
        }
        changed = true;
      }
    }

    // Knob 4 (CV_4): tuning trim adding 0 .. +1 semitone (+1/12 V) over its
    // full travel starting on the 2nd note of a chord (0-indexed steps 1..4).
    float tune_val = 0.0f;
    if (tune_knob_.GetCalibratedValueAndIndicateChange(&tune_val) || force_update) {
      tune_val = Clamp(tune_val, 0.0f, 1.0f);
      tune_offset_v_ = tune_val * kTuneMaxVolts;
      changed = true;
    }

    if (changed && !force_update) {
      Print();
    }
  }

  void UpdateStoppedLedBreath() {
    if (led_ == nullptr) {
      return;
    }
    uint32_t now = System::GetNow();
    if (now - last_breath_update_ms_ < kStoppedBreathUpdateMs) {
      return;
    }
    last_breath_update_ms_ = now;
    uint32_t elapsed_ms = (now - breath_start_ms_) % kStoppedBreathPeriodMs;
    float phase = static_cast<float>(elapsed_ms) /
                  static_cast<float>(kStoppedBreathPeriodMs);
    // Smooth 0.5 Hz raised-cosine intensity sweep: 0.0 -> 1.0 -> 0.0.
    float intensity = 0.5f * (1.0f - std::cos(kTwoPi * phase));
    led_->SetVoltage(intensity * kLedMaxVolts);
  }

  void SyncLedToGateOut() {
    if (led_ == nullptr) {
      return;
    }
    bool gate_high = (gate_out_.GetState() == Gate_::ON);
    if (gate_high != led_is_on_) {
      led_is_on_ = gate_high;
      if (led_is_on_) {
        led_->On();
      } else {
        led_->Off();
      }
    }
  }

  const uint32_t loop_interval_ms_;
  const uint32_t trig_length_ms_;

  bool running_;
  size_t num_notes_;
  int octave_;
  size_t chord_index_;
  size_t current_step_;
  uint32_t last_note_time_ms_;
  float last_voltage_;
  float chord_knob_val_;
  float cv1_volts_;
  float tune_offset_v_;
  uint32_t breath_start_ms_;
  uint32_t last_breath_update_ms_;

  Knob chord_knob_;
  CVIn cv_in1_;
  Knob octave_knob_;
  Knob notes_knob_;
  Knob tune_knob_;

  CVOut cv_out_;
  InGate gate_in_;
  OutGate gate_out_;
  ToggleSwitch toggle_;

  LED *led_;
  bool led_is_on_;
  bool debug_;
};

}  // namespace gcca

#endif  // GCCA_H
