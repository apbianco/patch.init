// 5-voice polyphonic stereo OscillatorBank pad for GCCA (OUT_L / OUT_R).
//
// Built on DaisySP (OscillatorBank — Mutable Instruments Plaits divide-down
// 7-stop string-machine / organ bank — plus AdEnv and stereo Svf filters):
// - Up to 5 simultaneous chord voices, each using a gently detuned stereo pair
//   of 7-waveform divide-down OscillatorBanks (8' / 4' / 2' / 1' stops).
// - Long attack (3.2s) and looooong decay (8.0s) with quadratic S-like swell
//   (env^2) sweeping both amplitude and a warm stereo low-pass SVF pair with
//   slow shimmer LFO.
// - Lock-free main-loop -> audio-ISR chord handoff via sequence counter.

#ifndef PAD_SYNTH_H
#define PAD_SYNTH_H

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Control/adenv.h"
#include "Filters/svf.h"
#include "Synthesis/oscillatorbank.h"
#include "Utility/dsp.h"

namespace gcca {

constexpr size_t kPadMaxVoices = 5;

// Divide-down string-machine pad voicing & envelope tuning.
constexpr float kPadBaseMidiNote  = 24.0f;   // 0.0V (C0) -> MIDI 24 (C1); 2.0V -> C3
constexpr float kPadDetuneRatioLo = 0.9970f; // ~ -5 cents
constexpr float kPadDetuneRatioHi = 1.0030f; // ~ +5 cents
constexpr float kPadAttackSec     = 3.20f;   // Long 3.2s slow pad swell
constexpr float kPadDecaySec      = 8.00f;   // Looooong 8.0s lingering decay
constexpr float kPadEnvCurve      = 0.0f;    // Linear ramp squared below for true slow attack + smooth tail
constexpr float kPadFilterBaseHz  = 360.0f;  // Warm dark resting cutoff
constexpr float kPadFilterSweepHz = 1700.0f; // Filter envelope bloom
constexpr float kPadFilterRes     = 0.16f;   // Gentle analog warmth
constexpr float kPadFilterDrive   = 0.20f;   // Soft SVF saturation
constexpr float kPadLfoRateHz     = 0.18f;   // Slow stereo shimmer LFO
constexpr float kPadLfoDepthHz    = 180.0f;
constexpr float kPadVoiceGain     = 0.16f;   // Headroom-safe gain for 5 voices
constexpr float kPadGainSlewCoeff = 0.0008f; // ~26ms voice mute/unmute ramp at 48kHz

// 7-stop string-machine registration (sums to 1.0):
//   Saw 8', Square 8', Saw 4', Square 4', Saw 2', Square 2', Saw 1'
constexpr float kPadBankAmps[7] = { 0.34f, 0.16f, 0.24f, 0.10f, 0.10f, 0.04f, 0.02f };

// Subtle stereo spread across the 5 chord voices (root centered, upper voices wider).
constexpr float kPadVoicePan[kPadMaxVoices] = { 0.0f, -0.35f, 0.35f, -0.60f, 0.60f };

class AnalogPadSynth {
 public:
  AnalogPadSynth() :
    sample_rate_(48000.0f),
    lfo_phase_(0.0f),
    lfo_inc_(0.0f),
    pending_count_(0),
    pending_seq_(0),
    pending_silence_seq_(0),
    applied_seq_(0),
    applied_silence_seq_(0) {
    for (size_t i = 0; i < kPadMaxVoices; ++i) {
      pending_freqs_[i] = 130.81f;
      voice_gain_[i] = 0.0f;
      voice_target_gain_[i] = 0.0f;
    }
  }

  void Init(float sample_rate) {
    sample_rate_ = sample_rate;
    lfo_phase_ = 0.0f;
    lfo_inc_ = (kPadLfoRateHz * 6.2831853f) / sample_rate_;

    env_.Init(sample_rate_);
    env_.SetMin(0.0f);
    env_.SetMax(1.0f);
    env_.SetTime(daisysp::ADENV_SEG_ATTACK, kPadAttackSec);
    env_.SetTime(daisysp::ADENV_SEG_DECAY, kPadDecaySec);
    env_.SetCurve(kPadEnvCurve);

    filter_l_.Init(sample_rate_);
    filter_l_.SetFreq(kPadFilterBaseHz);
    filter_l_.SetRes(kPadFilterRes);
    filter_l_.SetDrive(kPadFilterDrive);

    filter_r_.Init(sample_rate_);
    filter_r_.SetFreq(kPadFilterBaseHz);
    filter_r_.SetRes(kPadFilterRes);
    filter_r_.SetDrive(kPadFilterDrive);

    for (size_t i = 0; i < kPadMaxVoices; ++i) {
      bank_a_[i].Init(sample_rate_);
      bank_a_[i].SetAmplitudes(kPadBankAmps);
      bank_a_[i].SetGain(1.0f);
      bank_a_[i].SetFreq(130.81f * kPadDetuneRatioLo);

      bank_b_[i].Init(sample_rate_);
      bank_b_[i].SetAmplitudes(kPadBankAmps);
      bank_b_[i].SetGain(1.0f);
      bank_b_[i].SetFreq(130.81f * kPadDetuneRatioHi);

      voice_gain_[i] = 0.0f;
      voice_target_gain_[i] = 0.0f;
    }
  }

  // Called from main loop on Gate In 2 (B9) rising edge: latches up to
  // kPadMaxVoices 1V/oct raw voltages and triggers the polyphonic pad envelope.
  void TriggerChord(const float *notes_v, size_t count) {
    if (count > kPadMaxVoices) {
      count = kPadMaxVoices;
    }
    for (size_t i = 0; i < count; ++i) {
      float midi = kPadBaseMidiNote + (notes_v[i] * 12.0f);
      if (midi < 12.0f) {
        midi = 12.0f;
      } else if (midi > 108.0f) {
        midi = 108.0f;
      }
      pending_freqs_[i] = daisysp::mtof(midi);
    }
    pending_count_ = count;
    __DMB();
    pending_seq_ = pending_seq_ + 1;
  }

  // Called from main loop (e.g. entering TUNING mode or muting): smoothly fades
  // all voices to silence.
  void Silence() {
    __DMB();
    pending_silence_seq_ = pending_silence_seq_ + 1;
  }

  // Called from the audio DMA callback to render a stereo block.
  void ProcessBlock(float *out_l, float *out_r, size_t size) {
    uint32_t silence_seq = pending_silence_seq_;
    if (silence_seq != applied_silence_seq_) {
      applied_silence_seq_ = silence_seq;
      for (size_t v = 0; v < kPadMaxVoices; ++v) {
        voice_target_gain_[v] = 0.0f;
      }
    }

    uint32_t seq = pending_seq_;
    if (seq != applied_seq_) {
      applied_seq_ = seq;
      size_t count = pending_count_;
      if (count > kPadMaxVoices) {
        count = kPadMaxVoices;
      }
      for (size_t v = 0; v < kPadMaxVoices; ++v) {
        if (v < count) {
          float f = pending_freqs_[v];
          // Force recalc_ cleanly in DaisySP OscillatorBank (avoids exact +3 oct edge case).
          bank_a_[v].SetFreq(0.0f);
          bank_a_[v].SetFreq(f * kPadDetuneRatioLo);
          bank_b_[v].SetFreq(0.0f);
          bank_b_[v].SetFreq(f * kPadDetuneRatioHi);
          voice_target_gain_[v] = 1.0f;
        } else {
          voice_target_gain_[v] = 0.0f;
        }
      }
      if (count > 0) {
        env_.Trigger();
      }
    }

    for (size_t i = 0; i < size; ++i) {
      float env = env_.Process();

      lfo_phase_ += lfo_inc_;
      if (lfo_phase_ >= 6.2831853f) {
        lfo_phase_ -= 6.2831853f;
      }
      float lfo = std::sin(lfo_phase_);

      float sum_l = 0.0f;
      float sum_r = 0.0f;
      for (size_t v = 0; v < kPadMaxVoices; ++v) {
        voice_gain_[v] += (voice_target_gain_[v] - voice_gain_[v]) * kPadGainSlewCoeff;
        if (voice_gain_[v] < 0.0001f) {
          continue;
        }
        float a = bank_a_[v].Process();
        float b = bank_b_[v].Process();
        float pan = kPadVoicePan[v];
        float gain_l = voice_gain_[v] * (0.5f - 0.35f * pan);
        float gain_r = voice_gain_[v] * (0.5f + 0.35f * pan);
        sum_l += (a * 0.65f + b * 0.35f) * gain_l;
        sum_r += (b * 0.65f + a * 0.35f) * gain_r;
      }

      float amp = (env * env) * kPadVoiceGain;
      float filter_env = env * env;
      float cutoff_l = kPadFilterBaseHz + filter_env * kPadFilterSweepHz + lfo * kPadLfoDepthHz;
      float cutoff_r = kPadFilterBaseHz + filter_env * kPadFilterSweepHz - lfo * kPadLfoDepthHz;
      if (cutoff_l < 80.0f) {
        cutoff_l = 80.0f;
      }
      if (cutoff_r < 80.0f) {
        cutoff_r = 80.0f;
      }

      filter_l_.SetFreq(cutoff_l);
      filter_r_.SetFreq(cutoff_r);
      filter_l_.Process(sum_l * amp);
      filter_r_.Process(sum_r * amp);

      out_l[i] = daisysp::fclamp(filter_l_.Low(), -0.95f, 0.95f);
      out_r[i] = daisysp::fclamp(filter_r_.Low(), -0.95f, 0.95f);
    }
  }

 private:
  float sample_rate_;
  float lfo_phase_;
  float lfo_inc_;

  daisysp::OscillatorBank bank_a_[kPadMaxVoices];
  daisysp::OscillatorBank bank_b_[kPadMaxVoices];
  daisysp::AdEnv          env_;
  daisysp::Svf            filter_l_;
  daisysp::Svf            filter_r_;

  float voice_gain_[kPadMaxVoices];
  float voice_target_gain_[kPadMaxVoices];

  // Lock-free handoff fields written by main loop, read by AudioCallback.
  volatile float    pending_freqs_[kPadMaxVoices];
  volatile size_t   pending_count_;
  volatile uint32_t pending_seq_;
  volatile uint32_t pending_silence_seq_;
  uint32_t          applied_seq_;
  uint32_t          applied_silence_seq_;
};

}  // namespace gcca

#endif  // PAD_SYNTH_H
