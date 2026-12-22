// Gate Controlled Chord Arpeggiator (GCCA) for Electrosmith patch.Init().
//
// Hardware mapping:
//   - Knob 1 (KNOB_1 / CV_1) + CV In 1 (CV_IN_1 / CV_5):
//                      Normal mode: Selects the active chord from kChordTable
//                      (built-in bank, 24 chords) or the active J-6 chord set
//                      from kJ6ChordTable (J-6 bank, 24 Jazz/EDM/Modern sets).
//                      Bipolar CV In 1 (-5V .. +5V) adds directly to Knob 1
//                      (with Knob 1 at noon, -5V -> min, +5V -> max) through a
//                      midpoint-centered non-linear curve (slow inside
//                      [0.375, 0.625], accelerating outside).
//                      TUNING mode: Knob 1 adjusts +/- 1 semitone (-100c .. +100c,
//                      0c at noon) for the selected note (octave + semitone)
//                      and remembers the trim per semitone across C0..B5.
//   - Knob 2 (KNOB_2 / CV_2) + CV In 2 (CV_IN_2 / CV_6):
//                      Base octave selection (C0 = 0V .. C5 = 5V). In normal
//                      mode, bipolar CV In 2 (-5V .. +5V) adds directly to Knob 2.
//   - Knob 3 (KNOB_3 / CV_3) + CV In 3 (CV_IN_3 / CV_7):
//                      Number of notes to play in the chord sequence
//                      (0 = muted .. 5 in built-in bank, 0 .. 4 in J-6 bank;
//                      ignored in TUNING mode). Bipolar CV In 3 (-5V .. +5V)
//                      adds directly to Knob 3.
//   - Knob 4 (KNOB_4 / CV_4) + CV In 4 (CV_IN_4 / CV_8):
//                      Normal mode: Root note (built-in bank) or J-6 key button
//                      (J-6 bank) — either 12 chromatic keys (C..B) or 7 natural
//                      keys (C, D, E, F, G, A, B), toggled by short button press.
//                      Bipolar CV In 4 (-5V .. +5V) adds directly to Knob 4.
//                      TUNING mode: Knob 4 selects the semitone to tune within
//                      the current octave (C fully CCW .. B fully CW).
//   - Toggle Switch (B8):
//                      UP   = Built-in 24-chord bank (up to 5 notes)
//                      DOWN = Roland J-6 24-set bank (up to 4 notes)
//   - Push Button:     Short press in normal mode toggles Knob 4 root/key scale
//                      between 12 chromatic keys (2 flashes) and 7 natural keys
//                      (1 flash); short press in TUNING mode resets the current
//                      note's trim to 0c. Long press (>1s) toggles TUNING mode
//                      (selected note pulses automatically every loop_interval_ms).
//                      Always starts running on power-up.
//   - Gate In 1 (B10): External clock/trigger input (advances on rising edge)
//   - Gate In 2 (B9):  Rising-edge pulse triggers the polyphonic stereo
//                      OscillatorBank chord pad on OUT_L/OUT_R (otherwise silent)
//   - Gate Out 1 (B5): Emits a 10ms trigger pulse each time a note is played
//   - Gate Out 2 (B6): Emits a 10ms trigger pulse at the start of each chord
//   - CV Out 1:        1V/oct pitch CV output (0.0V .. 5.0V)
//   - Audio Out L/R:   5-voice stereo DaisySP OscillatorBank string-machine pad
//                      (3.2s attack, 8.0s decay) playing all active notes of
//                      the chord when triggered by Gate In 2 (B9); silent otherwise
//   - Faceplate LED:   Flashes on boot, flashes once at the start of each chord
//                      in normal mode, flashes 1x/2x on root scale switch,
//                      and illuminates proportionally to the selected note's
//                      trim in TUNING mode (flashes rapidly during >1s hold)

#ifndef GCCA_H
#define GCCA_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "cv.h"
#include "gate.h"
#include "j6_chords.h"
#include "knobs.h"
#include "led.h"
#include "pad_synth.h"
#include "storage.h"
#include "toggle_switch.h"
#include "transcaler.h"
#include "util.h"

namespace gcca {

// Active chord bank selected by the onboard toggle switch (B8).
enum class ChordBank {
  BUILTIN, // UP:   Built-in 24 C-rooted chords (up to kMaxNotes = 5 notes)
  J6,      // DOWN: Roland J-6 24 Jazz/EDM/Modern sets (up to kJ6MaxNotes = 4 notes)
};

// Maximum number of notes per chord sequence (built-in bank).
constexpr size_t kMaxNotes = 5;

// patch.Init() CV Out 1 physical voltage bounds (1V/oct).
constexpr float kMinCvOutVolts = 0.0f;
constexpr float kMaxCvOutVolts = 5.0f;

// Octave range controlled by Knob 2 (C0 = 0V .. C5 = 5V), and chromatic root
// semitone range controlled by Knob 4 in normal mode (0 = C .. 11 = B).
constexpr int    kMinOctave             = 0;
constexpr int    kMaxOctave             = 5;
constexpr int    kNumSemitonesPerOctave = 12;
constexpr size_t kNumTuneNotes          =
    static_cast<size_t>((kMaxOctave - kMinOctave + 1) * kNumSemitonesPerOctave);
static_assert(kNumTuneNotes == nvram::kSharedTuneNoteCount,
              "kNumTuneNotes must match nvram::kSharedTuneNoteCount");

constexpr uint16_t kGccaSettingsVersion = 1;

// GCCA-specific persistent settings stored in nvram::kSlotGcca ("GCCA").
struct GccaSettings {
  uint8_t root_scale; // 0 = CHROMATIC, 1 = NATURAL
  uint8_t reserved[3];
};

constexpr const char *kNoteNames[kNumSemitonesPerOctave] = {
  "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"
};

// Root-note scale modes for Knob 4 in normal playback mode.
enum class RootScale {
  CHROMATIC, // 12 semitones: C, C#, D, Eb, E, F, F#, G, G#, A, Bb, B
  NATURAL,   // 7 natural notes: C, D, E, F, G, A, B
};

constexpr int kNaturalRootSemitones[] = { 0, 2, 4, 5, 7, 9, 11 };
constexpr size_t kNumNaturalRoots =
    sizeof(kNaturalRootSemitones) / sizeof(kNaturalRootSemitones[0]);

// Default timing parameters (milliseconds).
constexpr uint32_t kDefaultLoopIntervalMs = 500;
constexpr uint32_t kDefaultTrigLengthMs   = 10;
constexpr uint32_t kModeFlashHalfPeriodMs = 80;

// Maximum LED control voltage (mapped to full brightness by util/led.h).
constexpr float kLedMaxVolts = 5.0f;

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

// Knob 1 (CV_1) bipolar tuning trim range in TUNING mode (+/- 1 semitone).
constexpr float kTuneMaxVolts = SemitonesToVolts(1);
constexpr float kTuneDeadzone = 0.02f; // Center deadband around noon for 0c

// Map normalized Knob 1 [0.0, 1.0] to [-kTuneMaxVolts, +kTuneMaxVolts]
// with a small center deadband around 0.5 for cleanly hitting 0 cents.
inline float MapKnobToTuneVolts(float knob_val) {
  if (knob_val < 0.0f) {
    knob_val = 0.0f;
  } else if (knob_val > 1.0f) {
    knob_val = 1.0f;
  }
  float centered = (knob_val - 0.5f) * 2.0f; // [-1.0, +1.0]
  float mag = std::fabs(centered);
  if (mag <= kTuneDeadzone) {
    return 0.0f;
  }
  float sign = (centered < 0.0f) ? -1.0f : 1.0f;
  float scaled = (mag - kTuneDeadzone) / (1.0f - kTuneDeadzone);
  return sign * scaled * kTuneMaxVolts;
}

// Bipolar CV modulation parameters (-5V .. +5V added to Knobs 1..4).
constexpr float kCvNoiseThresholdVolts = 0.05f;
constexpr float kCvFullSpanVolts       = 10.0f;  // -5V..+5V maps to -0.5..+0.5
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

// Discrete bin hysteresis (+/-10% of one bin width on each side = 20% total
// deadband around bin boundaries) to eliminate ADC/CV boundary chatter.
constexpr float kBinHysteresis = 0.10f;

// Quantize a normalized control [0.0, 1.0] into [0, count - 1] with
// Schmitt-trigger hysteresis around current_bin. Passing force_update = true
// bypasses hysteresis so boot, bank switches, and scale switches snap cleanly.
inline size_t QuantizeWithHysteresis(float val, size_t count,
                                     size_t current_bin, bool force_update) {
  float scaled = Clamp(val, 0.0f, 1.0f) * static_cast<float>(count);
  if (!force_update && current_bin < count) {
    float lo = static_cast<float>(current_bin) - kBinHysteresis;
    float hi = static_cast<float>(current_bin + 1) + kBinHysteresis;
    if (scaled >= lo && scaled <= hi) {
      return current_bin;
    }
  }
  size_t bin = static_cast<size_t>(scaled);
  return (bin >= count) ? (count - 1) : bin;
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
  int total_semitones = static_cast<int>(std::floor(volts * 12.0f + 0.5f));
  if (total_semitones < 0) {
    total_semitones = 0;
  }
  int note_idx = total_semitones % kNumSemitonesPerOctave;
  int note_oct = total_semitones / kNumSemitonesPerOctave;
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
    GATE_CONTROLLED,
    TUNING,
  };

  State() :
    state_(GATE_CONTROLLED),
    prev_(GATE_CONTROLLED),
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
    case GATE_CONTROLLED:
      return "GATE_CONTROLLED";
    case TUNING:
      return "TUNING";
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
    tuning_mode_(false),
    chord_bank_(ChordBank::BUILTIN),
    root_scale_(RootScale::CHROMATIC),
    num_notes_(0),
    octave_(kMinOctave),
    root_semitone_(0),
    root_bin_index_(0),
    tune_semitone_(0),
    chord_index_(0),
    current_step_(0),
    last_note_time_ms_(0),
    last_voltage_(0.0f),
    chord_knob_val_(0.0f),
    octave_knob_val_(0.0f),
    notes_knob_val_(0.0f),
    root_knob_val_(0.0f),
    cv1_volts_(0.0f),
    cv2_volts_(0.0f),
    cv3_volts_(0.0f),
    cv4_volts_(0.0f),
    semitone_tune_v_{},
    tune_storage_(nvram::kSlotTune, nvram::kTuneTableVersion),
    settings_storage_(nvram::kSlotGcca, kGccaSettingsVersion),
    chord_tune_knob_(CreateKnob1()),
    cv_in1_(CreateCVIn1()),
    octave_knob_(CreateKnob2()),
    cv_in2_(CreateCVIn2()),
    notes_knob_(CreateKnob3()),
    cv_in3_(CreateCVIn3()),
    root_note_knob_(CreateKnob4()),
    cv_in4_(CreateCVIn4()),
    cv_out_(),
    gate_in_(CreateInGate1()),
    pad_gate_in_(CreateInGate2()),
    gate_out_(CreateOutGate1()),
    chord_gate_out_(CreateOutGate2()),
    toggle_(),
    led_(nullptr),
    led_is_on_(false),
    led_flash_remaining_(0),
    led_flash_phase_on_(false),
    led_flash_last_ms_(0),
    pending_notes_update_(false),
    pending_root_update_(false),
    debug_(false) {}

  // Post-hardware initialization. Must be called after InitHardware().
  // Always starts running immediately on power-up.
  bool Init(State *state = nullptr) {
    gate_in_.Init();
    pad_gate_in_.Init();
    gate_out_.Init();
    chord_gate_out_.Init();
    toggle_.Init();

    LoadPersistentState();
    tuning_mode_ = false;
    chord_bank_ = toggle_.IsDown() ? ChordBank::J6 : ChordBank::BUILTIN;
    ReadKnobs(/* force_update= */true);

    last_note_time_ms_ = System::GetNow();

    int initial_note = octave_ * kNumSemitonesPerOctave + root_semitone_;
    float root_v = SemitonesToVolts(initial_note);
    float initial_v = Clamp(CalibratePitchVolts(root_v) + GetSemitoneTuneVolts(initial_note),
                            kMinCvOutVolts, kMaxCvOutVolts);
    cv_out_.SetVoltage(initial_v);
    last_voltage_ = initial_v;

    PadSynthRef().Init(GetHardware()->AudioSampleRate());
    GetHardware()->StartAudio(AudioCallback);

    if (state != nullptr) {
      state->AdvanceTo(State::GATE_CONTROLLED);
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
      pad_gate_in_.SetDebug();
      gate_out_.SetDebug();
      chord_gate_out_.SetDebug();
      cv_out_.SetDebug();
      cv_in1_.SetDebug();
      cv_in2_.SetDebug();
      cv_in3_.SetDebug();
      cv_in4_.SetDebug();
    }
  }

  // Enter TUNING mode: Knob 2 selects octave (C0..C5), Knob 4 selects semitone
  // (C fully CCW .. B fully CW), and Knob 1 trims +/- 1 semitone once moved.
  // The selected note pulses repeatedly at loop_interval_ms_.
  void EnterTuningMode(State *state = nullptr) {
    if (tuning_mode_) {
      return;
    }
    tuning_mode_ = true;
    pending_root_update_ = false;
    led_flash_remaining_ = 0;
    PadSynthRef().Silence();
    // Read Knob 4 immediately for the target semitone (C..B), and snapshot
    // Knob 1 so saved trims are preserved until Knob 1 physically moves.
    tune_semitone_ = static_cast<int>(
        QuantizeWithHysteresis(root_note_knob_.GetCalibratedValue(),
                               static_cast<size_t>(kNumSemitonesPerOctave),
                               static_cast<size_t>(tune_semitone_),
                               /* force_update= */true));
    chord_tune_knob_.GetCalibratedValueAndIndicateChange(nullptr);
    last_note_time_ms_ = System::GetNow() - loop_interval_ms_;
    UpdateTuningLed();
    if (state != nullptr) {
      state->AdvanceTo(State::TUNING);
    }
    float cur_cents = GetSemitoneTuneVolts(CurrentTuneNoteIndex()) * 1200.0f;
    LOG_INFO("Entered TUNING mode (note=%s%d, trim=%s%sc)",
             kNoteNames[tune_semitone_],
             octave_,
             (cur_cents >= 0.0f) ? "+" : "",
             f2a(cur_cents));
  }

  // Exit TUNING mode: preserve all per-semitone trims, snapshot Knob 1 & Knob 4
  // and CV inputs so normal-mode values don't jump until moved/modulated, sync
  // chord bank with toggle switch B8, and return LED to chord-start mirroring.
  void ExitTuningMode(State *state = nullptr) {
    if (!tuning_mode_) {
      return;
    }
    tuning_mode_ = false;
    chord_tune_knob_.GetCalibratedValueAndIndicateChange(nullptr);
    root_note_knob_.GetCalibratedValueAndIndicateChange(nullptr);
    cv_in1_.GetCalibratedValueAndIndicateChange(nullptr);
    cv_in2_.GetCalibratedValueAndIndicateChange(nullptr);
    cv_in3_.GetCalibratedValueAndIndicateChange(nullptr);
    cv_in4_.GetCalibratedValueAndIndicateChange(nullptr);
    SetChordBank(toggle_.IsDown() ? ChordBank::J6 : ChordBank::BUILTIN);
    MaybeOnOffLed(led_, false);
    MaybeMemorizeLed(led_);
    led_is_on_ = false;
    if (state != nullptr) {
      state->AdvanceTo(State::GATE_CONTROLLED);
    }
    LOG_INFO("Exited TUNING mode");
    SaveTuningTable();
    PrintTuningTable();
  }

  // Toggle between normal playback and TUNING mode (triggered by long press).
  void ToggleTuningMode(State *state = nullptr) {
    if (tuning_mode_) {
      ExitTuningMode(state);
    } else {
      EnterTuningMode(state);
    }
  }

  bool IsTuningMode() const { return tuning_mode_; }

  // Reset the currently selected tuning note's trim back to 0 cents.
  void ResetCurrentNoteTune() {
    if (!tuning_mode_) {
      return;
    }
    int idx = CurrentTuneNoteIndex();
    semitone_tune_v_[idx] = 0.0f;
    chord_tune_knob_.GetCalibratedValueAndIndicateChange(nullptr);
    ApplyTuningCvOut();
    UpdateTuningLed();
    LOG_INFO("Tune %s%d reset to 0c", kNoteNames[tune_semitone_], octave_);
  }

  // Toggle Knob 4 root-note scale between 12 chromatic semitones (C..B,
  // 2 LED flashes) and 7 natural notes (C, D, E, F, G, A, B, 1 LED flash).
  // Deferred until the next chord start so potentiometers are never read mid-chord.
  void ToggleRootScale() {
    root_scale_ = (root_scale_ == RootScale::CHROMATIC)
                    ? RootScale::NATURAL
                    : RootScale::CHROMATIC;
    pending_root_update_ = true;
    bool is_chromatic = (root_scale_ == RootScale::CHROMATIC);
    size_t note_count = is_chromatic
                          ? static_cast<size_t>(kNumSemitonesPerOctave)
                          : kNumNaturalRoots;
    size_t flash_count = is_chromatic ? 2 : 1;
    StartLedFlash(flash_count);
    LOG_INFO("Root scale -> %s (%u notes, applies at next chord)",
             is_chromatic ? "CHROMATIC" : "NATURAL",
             static_cast<unsigned int>(note_count));
    SaveSettings();
  }

  // Handle a short push-button press: resets the active note's trim in TUNING
  // mode, or toggles Knob 4 between 12 chromatic keys and 7 natural keys in
  // normal mode.
  void HandleShortPress() {
    if (tuning_mode_) {
      ResetCurrentNoteTune();
    } else {
      ToggleRootScale();
    }
  }

  // Trigger the polyphonic stereo OscillatorBank chord pad on OUT_L/OUT_R with
  // all active notes of the current chord (invoked on Gate In 2 / B9 rising edge).
  void TriggerChordPad() {
    if (tuning_mode_ || num_notes_ == 0) {
      return;
    }
    size_t active_notes = num_notes_;
    size_t chord_note_count = ActiveChordNoteCount();
    if (active_notes > chord_note_count) {
      active_notes = chord_note_count;
    }
    if (active_notes == 0) {
      return;
    }
    float pad_notes_v[kMaxNotes];
    for (size_t i = 0; i < active_notes; ++i) {
      pad_notes_v[i] = GetChordStepRawVolts(i);
    }
    PadSynthRef().TriggerChord(pad_notes_v, active_notes);
  }

  // Switch between built-in chord table (UP, up to 5 notes) and
  // Roland J-6 chord table (DOWN, up to 4 notes) via Toggle Switch B8.
  void SetChordBank(ChordBank bank) {
    if (bank == chord_bank_) {
      return;
    }
    chord_bank_ = bank;
    current_step_ = 0;
    size_t chord_count = ActiveChordCount();
    if (chord_index_ >= chord_count) {
      chord_index_ = chord_count - 1;
    }
    size_t max_notes = ActiveMaxNotes();
    if (num_notes_ > max_notes) {
      num_notes_ = max_notes;
    }
    pending_notes_update_ = true;
    LOG_INFO("Chord bank -> %s (max_notes=%u)",
             (chord_bank_ == ChordBank::J6) ? "J-6" : "BUILT-IN",
             static_cast<unsigned int>(max_notes));
    Print();
  }

  // Reset the arpeggiator step back to the first note of the current chord.
  void ResetSequence() {
    current_step_ = 0;
    LOG_INFO("Sequence reset to step 0");
  }

  // Main non-blocking processing step; invoke on every main loop iteration.
  void Process(State *state) {
    // Always poll Gate In 1 and Gate In 2 so edge detection stays synchronized
    // across mode switches.
    Gate_::State gate_state = Gate_::OFF;
    bool gate_changed = gate_in_.GetStateIfChange(&gate_state);
    bool gate_rising = gate_changed && (gate_state == Gate_::ON);

    Gate_::State pad_gate_state = Gate_::OFF;
    bool pad_gate_changed = pad_gate_in_.GetStateIfChange(&pad_gate_state);
    bool pad_gate_rising = pad_gate_changed && (pad_gate_state == Gate_::ON);

    // Poll Toggle Switch B8: UP = Built-in chord bank, DOWN = J-6 chord bank.
    ChordBank desired_bank = toggle_.IsDown() ? ChordBank::J6 : ChordBank::BUILTIN;
    if (!tuning_mode_ && desired_bank != chord_bank_) {
      SetChordBank(desired_bank);
    }

    if (state != nullptr) {
      state->AdvanceTo(tuning_mode_ ? State::TUNING : State::GATE_CONTROLLED);
    }

    if (tuning_mode_) {
      // In TUNING mode, read knobs continuously for live tuning feedback and
      // emit the single selected note repeatedly at loop_interval_ms_.
      ReadKnobs(/* force_update= */false);
      uint32_t now = System::GetNow();
      if (now - last_note_time_ms_ >= loop_interval_ms_) {
        PlayTuningNote();
      }
    } else {
      if (gate_rising) {
        // Read potentiometers and CV inputs only right before the start of a
        // chord (step 0) so mid-chord changes never disrupt an active arpeggio.
        if (current_step_ == 0) {
          ReadKnobs(/* force_update= */false);
        }
        if (num_notes_ > 0) {
          PlayNextNote();
        } else {
          LOG_INFO("Gate In 1 received (muted: notes=0)");
        }
      }

      if (pad_gate_rising) {
        // If Gate In 2 (B9) triggers standalone at chord start (without a
        // simultaneous or just-fired Gate In 1 chord start), latch the controls
        // before voicing the pad. Mid-chord triggers keep the latched chord.
        if (!gate_rising &&
            current_step_ == 0 &&
            chord_gate_out_.GetState() == Gate_::OFF) {
          ReadKnobs(/* force_update= */false);
        }
        TriggerChordPad();
      }
    }

    // Service the 10ms trigger pulses on Gate Out 1 (note) and Gate Out 2
    // (chord start) and update the LED (scale confirmation flashes take
    // priority over chord-start mirroring).
    gate_out_.UpdatePulse();
    chord_gate_out_.UpdatePulse();
    if (!UpdateLedFlash()) {
      SyncLedToChordGateOut();
    }
  }

  // Emit the single note selected in TUNING mode (Knob 2 octave + Knob 4 note)
  // with its Knob 1 +/- 1 semitone trim, firing a 10ms trigger on Gate Out 1.
  void PlayTuningNote() {
    int note_idx = CurrentTuneNoteIndex();
    float raw_voltage = SemitonesToVolts(note_idx);
    float tune_v = GetSemitoneTuneVolts(note_idx);
    float calibrated_voltage = CalibratePitchVolts(raw_voltage) + tune_v;
    float clamped_voltage = Clamp(calibrated_voltage, kMinCvOutVolts, kMaxCvOutVolts);

    cv_out_.SetVoltage(clamped_voltage);
    last_voltage_ = clamped_voltage;

    gate_out_.ArmPulse(trig_length_ms_);
    gate_out_.UpdatePulse();

    last_note_time_ms_ = System::GetNow();

#ifdef LOG_ON
    float tune_cents = tune_v * 1200.0f;
    if (calibrated_voltage < kMinCvOutVolts || calibrated_voltage > kMaxCvOutVolts) {
      LOG_INFO("Tune play: %s%d (cv=%sV [clamped from %sV], trim=%s%sc)",
               kNoteNames[tune_semitone_],
               octave_,
               f2a(clamped_voltage),
               f2a(calibrated_voltage),
               (tune_cents >= 0.0f) ? "+" : "",
               f2a(tune_cents));
    } else {
      LOG_INFO("Tune play: %s%d (cv=%sV, trim=%s%sc)",
               kNoteNames[tune_semitone_],
               octave_,
               f2a(clamped_voltage),
               (tune_cents >= 0.0f) ? "+" : "",
               f2a(tune_cents));
    }
#endif
  }

  // Play the current note in the chord sequence, emit the 10ms trigger pulse
  // on Gate Out 1 (and Gate Out 2 + LED flash on step 0), and advance the step.
  void PlayNextNote() {
    if (num_notes_ == 0) {
      return;
    }

    bool is_j6 = (chord_bank_ == ChordBank::J6);
    size_t active_notes = num_notes_;
    if (is_j6) {
      size_t chord_note_count =
          J6ChordNoteCount(kJ6ChordTable[chord_index_].chords[root_semitone_]);
      if (active_notes > chord_note_count) {
        active_notes = chord_note_count;
      }
    }
    if (active_notes == 0) {
      return;
    }
    if (current_step_ >= active_notes) {
      current_step_ = 0;
    }

    bool chord_start = (current_step_ == 0);
    float raw_voltage = GetChordStepRawVolts(current_step_);

    int note_semitone = static_cast<int>(std::floor(raw_voltage * 12.0f + 0.5f));
    float tune_v = GetSemitoneTuneVolts(note_semitone);
    float calibrated_voltage = CalibratePitchVolts(raw_voltage) + tune_v;
    float clamped_voltage = Clamp(calibrated_voltage, kMinCvOutVolts, kMaxCvOutVolts);

    // Output 1V/oct pitch CV first so it settles before the trigger pulses fire.
    cv_out_.SetVoltage(clamped_voltage);
    last_voltage_ = clamped_voltage;

    // Emit the 10ms trigger on Gate Out 1 (every note).
    gate_out_.ArmPulse(trig_length_ms_);
    gate_out_.UpdatePulse();

    // Emit the 10ms trigger on Gate Out 2 and flash the LED at chord start.
    if (chord_start) {
      chord_gate_out_.ArmPulse(trig_length_ms_);
      chord_gate_out_.UpdatePulse();
    }
    SyncLedToChordGateOut();

    last_note_time_ms_ = System::GetNow();

#ifdef LOG_ON
    char note_name[16];
    FormatNoteFromVolts(raw_voltage, note_name, sizeof(note_name));
    float tune_cents = tune_v * 1200.0f;
    bool clamped = (calibrated_voltage < kMinCvOutVolts ||
                    calibrated_voltage > kMaxCvOutVolts);
    if (is_j6) {
      const J6ChordSet &j6_set = kJ6ChordTable[chord_index_];
      if (clamped) {
        LOG_INFO("Play: %s (set=%s, key=%s, oct=%d, step=%u/%u, cv=%sV [clamped from %sV], tune=%s%sc)",
                 note_name,
                 j6_set.name,
                 kNoteNames[root_semitone_],
                 octave_,
                 static_cast<unsigned int>(current_step_ + 1),
                 static_cast<unsigned int>(active_notes),
                 f2a(clamped_voltage),
                 f2a(calibrated_voltage),
                 (tune_cents >= 0.0f) ? "+" : "",
                 f2a(tune_cents));
      } else {
        LOG_INFO("Play: %s (set=%s, key=%s, oct=%d, step=%u/%u, cv=%sV, tune=%s%sc)",
                 note_name,
                 j6_set.name,
                 kNoteNames[root_semitone_],
                 octave_,
                 static_cast<unsigned int>(current_step_ + 1),
                 static_cast<unsigned int>(active_notes),
                 f2a(clamped_voltage),
                 (tune_cents >= 0.0f) ? "+" : "",
                 f2a(tune_cents));
      }
    } else {
      const Chord &chord = kChordTable[chord_index_];
      if (clamped) {
        LOG_INFO("Play: %s (root=%s%d, chord=%s, step=%u/%u, cv=%sV [clamped from %sV], tune=%s%sc)",
                 note_name,
                 kNoteNames[root_semitone_],
                 octave_,
                 chord.name,
                 static_cast<unsigned int>(current_step_ + 1),
                 static_cast<unsigned int>(active_notes),
                 f2a(clamped_voltage),
                 f2a(calibrated_voltage),
                 (tune_cents >= 0.0f) ? "+" : "",
                 f2a(tune_cents));
      } else {
        LOG_INFO("Play: %s (root=%s%d, chord=%s, step=%u/%u, cv=%sV, tune=%s%sc)",
                 note_name,
                 kNoteNames[root_semitone_],
                 octave_,
                 chord.name,
                 static_cast<unsigned int>(current_step_ + 1),
                 static_cast<unsigned int>(active_notes),
                 f2a(clamped_voltage),
                 (tune_cents >= 0.0f) ? "+" : "",
                 f2a(tune_cents));
      }
    }
#endif

    current_step_ = (current_step_ + 1) % active_notes;
  }

  void PrintTuningTable() const {
#ifdef LOG_ON
    bool any_tuned = false;
    for (size_t i = 0; i < kNumTuneNotes; ++i) {
      if (semitone_tune_v_[i] != 0.0f) {
        any_tuned = true;
        int oct = static_cast<int>(i) / kNumSemitonesPerOctave + kMinOctave;
        int semi = static_cast<int>(i) % kNumSemitonesPerOctave;
        float cents = semitone_tune_v_[i] * 1200.0f;
        LOG_INFO("Tune table: %s%d = %s%sc (%s%sV)",
                 kNoteNames[semi],
                 oct,
                 (cents >= 0.0f) ? "+" : "",
                 f2a(cents),
                 (semitone_tune_v_[i] >= 0.0f) ? "+" : "",
                 f2a(semitone_tune_v_[i]));
      }
    }
    if (!any_tuned) {
      LOG_INFO("Tune table: all 0c");
    }
#endif
  }

  void Print() const {
#ifdef LOG_ON
    unsigned int scale_notes = static_cast<unsigned int>(
        (root_scale_ == RootScale::CHROMATIC)
          ? static_cast<size_t>(kNumSemitonesPerOctave)
          : kNumNaturalRoots);
    if (chord_bank_ == ChordBank::J6) {
      const J6ChordSet &j6_set = kJ6ChordTable[chord_index_];
      LOG_INFO("GCCA [%s/J-6]: set=%s (%u/%u), key=%s, oct=%d, notes=%u/%u, "
               "scale=%u-note, step=%u, cv=%sV, cv_in=[%s,%s,%s,%s]V",
               tuning_mode_ ? "TUNING" : "PLAY",
               j6_set.name,
               static_cast<unsigned int>(chord_index_ + 1),
               static_cast<unsigned int>(kNumJ6Sets),
               kNoteNames[root_semitone_],
               octave_,
               static_cast<unsigned int>(num_notes_),
               static_cast<unsigned int>(kJ6MaxNotes),
               scale_notes,
               static_cast<unsigned int>(current_step_),
               f2a(last_voltage_),
               f2a(cv1_volts_),
               f2a(cv2_volts_),
               f2a(cv3_volts_),
               f2a(cv4_volts_));
    } else {
      LOG_INFO("GCCA [%s/BUILT-IN]: chord=%s (%u/%u), notes=%u/%u, root=%s%d (%u-note), "
               "step=%u, cv=%sV, cv_in=[%s,%s,%s,%s]V",
               tuning_mode_ ? "TUNING" : "PLAY",
               kChordTable[chord_index_].name,
               static_cast<unsigned int>(chord_index_ + 1),
               static_cast<unsigned int>(kNumChords),
               static_cast<unsigned int>(num_notes_),
               static_cast<unsigned int>(kMaxNotes),
               kNoteNames[root_semitone_],
               octave_,
               scale_notes,
               static_cast<unsigned int>(current_step_),
               f2a(last_voltage_),
               f2a(cv1_volts_),
               f2a(cv2_volts_),
               f2a(cv3_volts_),
               f2a(cv4_volts_));
    }
#endif
  }

 private:
  static float CombineKnobAndCv(float knob_val, float cv_volts) {
    return Clamp(knob_val + (cv_volts / kCvFullSpanVolts), 0.0f, 1.0f);
  }

  static bool ReadKnobAndCv(Knob &knob, CVIn &cv_in,
                            float *knob_val, float *cv_volts,
                            bool force_update) {
    bool input_changed = force_update;
    float k_val = 0.0f;
    if (knob.GetCalibratedValueAndIndicateChange(&k_val) || force_update) {
      *knob_val = Clamp(k_val, 0.0f, 1.0f);
      input_changed = true;
    }
    float c_val = 0.0f;
    if (cv_in.GetCalibratedValueAndIndicateChange(&c_val) || force_update) {
      if (std::fabs(c_val) <= kCvNoiseThresholdVolts) {
        c_val = 0.0f;
      }
      *cv_volts = Clamp(c_val, -5.0f, 5.0f);
      input_changed = true;
    }
    return input_changed;
  }

  size_t ActiveMaxNotes() const {
    return (chord_bank_ == ChordBank::J6) ? kJ6MaxNotes : kMaxNotes;
  }

  size_t ActiveChordCount() const {
    return (chord_bank_ == ChordBank::J6) ? kNumJ6Sets : kNumChords;
  }

  size_t ActiveChordNoteCount() const {
    if (chord_bank_ == ChordBank::J6) {
      return J6ChordNoteCount(
          kJ6ChordTable[chord_index_].chords[root_semitone_]);
    }
    return kMaxNotes;
  }

  float GetChordStepRawVolts(size_t step_idx) const {
    if (chord_bank_ == ChordBank::J6) {
      const J6Chord &j6_chord =
          kJ6ChordTable[chord_index_].chords[root_semitone_];
      return static_cast<float>(octave_) +
             SemitonesToVolts(j6_chord.notes[step_idx]);
    }
    const Chord &chord = kChordTable[chord_index_];
    return static_cast<float>(octave_) +
           SemitonesToVolts(root_semitone_) +
           chord.notes_v[step_idx];
  }

  bool UpdateNumNotesFromControl(float notes_val, bool force_update) {
    size_t max_notes = ActiveMaxNotes();
    size_t new_num_notes = QuantizeWithHysteresis(notes_val, max_notes + 1,
                                                  num_notes_, force_update);
    if (new_num_notes != num_notes_) {
      num_notes_ = new_num_notes;
      if (num_notes_ == 0 || current_step_ >= num_notes_) {
        current_step_ = 0;
      }
      if (num_notes_ == 0) {
        PadSynthRef().Silence();
      }
      return true;
    }
    return false;
  }

  bool UpdateOctaveFromControl(float control_val, bool force_update) {
    size_t num_octaves = static_cast<size_t>((kMaxOctave - kMinOctave) + 1);
    size_t cur_bin = static_cast<size_t>(octave_ - kMinOctave);
    size_t new_bin = QuantizeWithHysteresis(control_val, num_octaves,
                                            cur_bin, force_update);
    int new_octave = kMinOctave + static_cast<int>(new_bin);
    if (new_octave != octave_) {
      octave_ = new_octave;
      return true;
    }
    return false;
  }

  bool UpdateRootFromControl(float control_val, bool force_update) {
    size_t count = (root_scale_ == RootScale::CHROMATIC)
                     ? static_cast<size_t>(kNumSemitonesPerOctave)
                     : kNumNaturalRoots;
    size_t new_bin = QuantizeWithHysteresis(control_val, count,
                                            root_bin_index_, force_update);
    root_bin_index_ = new_bin;
    int new_root = (root_scale_ == RootScale::CHROMATIC)
                     ? static_cast<int>(new_bin)
                     : kNaturalRootSemitones[new_bin];
    if (new_root != root_semitone_) {
      root_semitone_ = new_root;
      return true;
    }
    return false;
  }

  void ReadKnobs(bool force_update) {
    bool changed = false;

    // Knob 1 (CV_1) + CV In 1 (CV_5):
    //   - TUNING mode: Knob 1 adjusts +/- 1 semitone (-1/12 V .. +1/12 V,
    //     0 at noon) for the selected note once turned; CV In 1 ignored.
    //   - Normal mode: combined with bipolar CV In 1 (-5V..+5V) to select the
    //     active chord (built-in bank) or J-6 set (J-6 bank) via ShapeChordControl().
    if (tuning_mode_) {
      if (!force_update) {
        float tune_val = 0.0f;
        if (chord_tune_knob_.GetCalibratedValueAndIndicateChange(&tune_val)) {
          int idx = CurrentTuneNoteIndex();
          float new_tune_v = MapKnobToTuneVolts(tune_val);
          semitone_tune_v_[idx] = new_tune_v;
          ApplyTuningCvOut();
          UpdateTuningLed();
          float cents = new_tune_v * 1200.0f;
          LOG_INFO("Tune %s%d: %s%sc (%s%sV)",
                   kNoteNames[tune_semitone_],
                   octave_,
                   (cents >= 0.0f) ? "+" : "",
                   f2a(cents),
                   (new_tune_v >= 0.0f) ? "+" : "",
                   f2a(new_tune_v));
        }
      }
    } else if (ReadKnobAndCv(chord_tune_knob_, cv_in1_,
                             &chord_knob_val_, &cv1_volts_, force_update)) {
      float combined = CombineKnobAndCv(chord_knob_val_, cv1_volts_);
      float shaped = ShapeChordControl(combined);
      size_t new_chord = QuantizeWithHysteresis(shaped, ActiveChordCount(),
                                                chord_index_, force_update);
      if (new_chord != chord_index_) {
        chord_index_ = new_chord;
        changed = true;
      }
    }

    // Knob 2 (CV_2) + CV In 2 (CV_6): base octave selection (C0 .. C5).
    // In TUNING mode, CV In 2 is ignored so external modulation cannot disturb tuning.
    if (tuning_mode_) {
      float octave_val = 0.0f;
      if (octave_knob_.GetCalibratedValueAndIndicateChange(&octave_val) || force_update) {
        if (UpdateOctaveFromControl(octave_val, force_update)) {
          // Immediately read and apply Knob 1's current tuning value when
          // jumping to a new octave in TUNING mode.
          ApplyKnob1TuneToCurrentNote();
        }
      }
    } else if (ReadKnobAndCv(octave_knob_, cv_in2_,
                             &octave_knob_val_, &cv2_volts_, force_update)) {
      float combined = CombineKnobAndCv(octave_knob_val_, cv2_volts_);
      if (UpdateOctaveFromControl(combined, force_update)) {
        changed = true;
      }
    }

    // Knob 3 (CV_3) + CV In 3 (CV_7): number of notes to play (0 .. ActiveMaxNotes())
    // in normal mode.
    if (!tuning_mode_) {
      bool force_notes = force_update || pending_notes_update_;
      pending_notes_update_ = false;
      if (ReadKnobAndCv(notes_knob_, cv_in3_,
                        &notes_knob_val_, &cv3_volts_, force_notes)) {
        float combined = CombineKnobAndCv(notes_knob_val_, cv3_volts_);
        if (UpdateNumNotesFromControl(combined, force_notes)) {
          changed = true;
        }
      }
    }

    // Knob 4 (CV_4) + CV In 4 (CV_8):
    //   - TUNING mode: Knob 4 picks the semitone within the octave (C..B); CV In 4 ignored.
    //   - Normal mode: combined with bipolar CV In 4 (-5V..+5V) to select the
    //     root note / J-6 key (12 chromatic or 7 natural).
    if (tuning_mode_) {
      float note_val = 0.0f;
      if (root_note_knob_.GetCalibratedValueAndIndicateChange(&note_val)) {
        int new_semi = static_cast<int>(
            QuantizeWithHysteresis(note_val,
                                   static_cast<size_t>(kNumSemitonesPerOctave),
                                   static_cast<size_t>(tune_semitone_),
                                   /* force_update= */false));
        if (new_semi != tune_semitone_) {
          tune_semitone_ = new_semi;
          // Immediately read and apply Knob 1's current tuning value when
          // jumping to a new note in TUNING mode.
          ApplyKnob1TuneToCurrentNote();
        }
      }
    } else {
      bool force_root = force_update || pending_root_update_;
      pending_root_update_ = false;
      if (ReadKnobAndCv(root_note_knob_, cv_in4_,
                        &root_knob_val_, &cv4_volts_, force_root)) {
        float combined = CombineKnobAndCv(root_knob_val_, cv4_volts_);
        if (UpdateRootFromControl(combined, force_root)) {
          changed = true;
        }
      }
    }

    if (changed && !force_update) {
      Print();
    }
  }

  // Read Knob 1 immediately, apply its +/- 1 semitone trim to the currently
  // selected tuning note, update CV Out 1 & LED, and log the new target.
  void ApplyKnob1TuneToCurrentNote() {
    float tune_val = 0.0f;
    chord_tune_knob_.GetCalibratedValueAndIndicateChange(&tune_val);
    int idx = CurrentTuneNoteIndex();
    float new_tune_v = MapKnobToTuneVolts(tune_val);
    semitone_tune_v_[idx] = new_tune_v;
    ApplyTuningCvOut();
    UpdateTuningLed();
    float cents = new_tune_v * 1200.0f;
    LOG_INFO("Tune target -> %s%d (trim=%s%sc, %s%sV)",
             kNoteNames[tune_semitone_],
             octave_,
             (cents >= 0.0f) ? "+" : "",
             f2a(cents),
             (new_tune_v >= 0.0f) ? "+" : "",
             f2a(new_tune_v));
  }

  // Immediately update CV Out 1 with the active tuning note + trim so turning
  // Knob 1 / Knob 2 / Knob 4 in TUNING mode responds smoothly in real time.
  void ApplyTuningCvOut() {
    int note_idx = CurrentTuneNoteIndex();
    float raw_voltage = SemitonesToVolts(note_idx);
    float calibrated_voltage = CalibratePitchVolts(raw_voltage) +
                               GetSemitoneTuneVolts(note_idx);
    float clamped_voltage = Clamp(calibrated_voltage, kMinCvOutVolts, kMaxCvOutVolts);
    cv_out_.SetVoltage(clamped_voltage);
    last_voltage_ = clamped_voltage;
  }

  int CurrentTuneNoteIndex() const {
    int idx = (octave_ - kMinOctave) * kNumSemitonesPerOctave + tune_semitone_;
    if (idx < 0) {
      return 0;
    }
    if (static_cast<size_t>(idx) >= kNumTuneNotes) {
      return static_cast<int>(kNumTuneNotes - 1);
    }
    return idx;
  }

  float GetSemitoneTuneVolts(int note_semitone) const {
    int idx = note_semitone - (kMinOctave * kNumSemitonesPerOctave);
    if (idx < 0 || static_cast<size_t>(idx) >= kNumTuneNotes) {
      return 0.0f;
    }
    return semitone_tune_v_[idx];
  }

  void StartLedFlash(size_t count) {
    if (count == 0) {
      return;
    }
    led_flash_remaining_ = count;
    led_flash_phase_on_ = true;
    led_flash_last_ms_ = System::GetNow();
    MaybeOnOffLed(led_, true);
  }

  // Non-blocking rapid LED flasher; returns true while a flash sequence is active.
  bool UpdateLedFlash() {
    if (led_flash_remaining_ == 0) {
      return false;
    }
    uint32_t now = System::GetNow();
    if (now - led_flash_last_ms_ >= kModeFlashHalfPeriodMs) {
      led_flash_last_ms_ = now;
      if (led_flash_phase_on_) {
        led_flash_phase_on_ = false;
        MaybeOnOffLed(led_, false);
        led_flash_remaining_--;
        if (led_flash_remaining_ == 0) {
          led_is_on_ = false;
        }
      } else {
        led_flash_phase_on_ = true;
        MaybeOnOffLed(led_, true);
      }
    }
    return true;
  }

  void UpdateTuningLed() {
    float tune_v = GetSemitoneTuneVolts(CurrentTuneNoteIndex());
    // Map [-kTuneMaxVolts, +kTuneMaxVolts] to [0.0, 1.0] (0.5 = 0c center).
    float norm = Clamp(0.5f + 0.5f * (tune_v / kTuneMaxVolts), 0.0f, 1.0f);
    MaybeSetVoltageLed(led_, norm * kLedMaxVolts);
    // Memorize so OnOffPushButton restores this brightness after button release.
    MaybeMemorizeLed(led_);
  }

  static AnalogPadSynth &PadSynthRef() {
    static AnalogPadSynth synth;
    return synth;
  }

  static void AudioCallback(AudioHandle::InputBuffer in,
                            AudioHandle::OutputBuffer out,
                            size_t size) {
    (void)in;
    PadSynthRef().ProcessBlock(out[0], out[1], size);
  }

  void SyncLedToChordGateOut() {
    if (tuning_mode_ || led_flash_remaining_ > 0) {
      return;
    }
    bool gate_high = (chord_gate_out_.GetState() == Gate_::ON);
    if (gate_high != led_is_on_) {
      led_is_on_ = gate_high;
      MaybeOnOffLed(led_, led_is_on_);
    }
  }

  // Load shared [TUNE] table and GCCA-specific [GCCA] settings from QSPI flash.
  void LoadPersistentState() {
    nvram::TuneTableData tune_defaults = {};
    nvram::TuneTableData loaded_tune = {};
    tune_storage_.Load(&loaded_tune, tune_defaults);
    for (size_t i = 0; i < kNumTuneNotes; ++i) {
      float v = loaded_tune.semitone_tune_v[i];
      if (!std::isfinite(v)) {
        v = 0.0f;
      }
      semitone_tune_v_[i] = Clamp(v, -kTuneMaxVolts, kTuneMaxVolts);
    }
    tune_storage_.LogStatus("GCCA");
    if (tune_storage_.IsLoaded()) {
      PrintTuningTable();
    }

    GccaSettings settings_defaults = {
      static_cast<uint8_t>(RootScale::CHROMATIC), { 0, 0, 0 }
    };
    GccaSettings loaded_settings = settings_defaults;
    settings_storage_.Load(&loaded_settings, settings_defaults);
    root_scale_ = (loaded_settings.root_scale ==
                   static_cast<uint8_t>(RootScale::NATURAL))
                    ? RootScale::NATURAL
                    : RootScale::CHROMATIC;
    settings_storage_.LogStatus("GCCA");
  }

  void SaveTuningTable() {
    nvram::TuneTableData payload = {};
    for (size_t i = 0; i < kNumTuneNotes; ++i) {
      payload.semitone_tune_v[i] = semitone_tune_v_[i];
    }
    nvram::SaveStatus status = tune_storage_.Save(payload);
    if (status == nvram::SaveStatus::SAVED) {
      const nvram::RecordHeader &hdr = tune_storage_.GetHeader();
      LOG_INFO("GCCA: saved storage [%s] v%u seq=%lu bank=%c @0x%06lX (%uB, crc=0x%08lX)",
               hdr.GetTag(),
               static_cast<unsigned int>(hdr.GetVersion()),
               static_cast<unsigned long>(hdr.GetSequence()),
               tune_storage_.GetActiveBankChar(),
               static_cast<unsigned long>(tune_storage_.GetActiveOffset()),
               static_cast<unsigned int>(hdr.GetPayloadSize()),
               static_cast<unsigned long>(hdr.GetCrc32()));
    } else if (status == nvram::SaveStatus::UNCHANGED) {
      LOG_INFO("GCCA: storage [%s] unchanged", tune_storage_.GetSlotConfig().tag);
    } else {
      LOG_ERROR("GCCA: failed to save storage [%s]",
                tune_storage_.GetSlotConfig().tag);
    }
  }

  void SaveSettings() {
    GccaSettings payload = {
      static_cast<uint8_t>(root_scale_), { 0, 0, 0 }
    };
    nvram::SaveStatus status = settings_storage_.Save(payload);
    if (status == nvram::SaveStatus::SAVED) {
      const nvram::RecordHeader &hdr = settings_storage_.GetHeader();
      LOG_INFO("GCCA: saved storage [%s] v%u seq=%lu bank=%c @0x%06lX (%uB, crc=0x%08lX)",
               hdr.GetTag(),
               static_cast<unsigned int>(hdr.GetVersion()),
               static_cast<unsigned long>(hdr.GetSequence()),
               settings_storage_.GetActiveBankChar(),
               static_cast<unsigned long>(settings_storage_.GetActiveOffset()),
               static_cast<unsigned int>(hdr.GetPayloadSize()),
               static_cast<unsigned long>(hdr.GetCrc32()));
    } else if (status == nvram::SaveStatus::ERROR) {
      LOG_ERROR("GCCA: failed to save storage [%s]",
                settings_storage_.GetSlotConfig().tag);
    }
  }

  const uint32_t loop_interval_ms_;
  const uint32_t trig_length_ms_;

  bool tuning_mode_;
  ChordBank chord_bank_;
  RootScale root_scale_;
  size_t num_notes_;
  int octave_;
  int root_semitone_;
  size_t root_bin_index_;
  int tune_semitone_;
  size_t chord_index_;
  size_t current_step_;
  uint32_t last_note_time_ms_;
  float last_voltage_;
  float chord_knob_val_;
  float octave_knob_val_;
  float notes_knob_val_;
  float root_knob_val_;
  float cv1_volts_;
  float cv2_volts_;
  float cv3_volts_;
  float cv4_volts_;
  float semitone_tune_v_[kNumTuneNotes];
  nvram::StorageSlot<nvram::TuneTableData> tune_storage_;
  nvram::StorageSlot<GccaSettings> settings_storage_;

  Knob chord_tune_knob_;
  CVIn cv_in1_;
  Knob octave_knob_;
  CVIn cv_in2_;
  Knob notes_knob_;
  CVIn cv_in3_;
  Knob root_note_knob_;
  CVIn cv_in4_;

  CVOut cv_out_;
  InGate gate_in_;
  InGate pad_gate_in_;
  OutGate gate_out_;
  OutGate chord_gate_out_;
  ToggleSwitch toggle_;

  LED *led_;
  bool led_is_on_;
  size_t led_flash_remaining_;
  bool led_flash_phase_on_;
  uint32_t led_flash_last_ms_;
  bool pending_notes_update_;
  bool pending_root_update_;
  bool debug_;
};

}  // namespace gcca

#endif  // GCCA_H
