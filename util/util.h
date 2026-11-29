// Core utilities for patch.Init():
//
// - Hardware initialization (InitHardware) and global accessor (GetHardware)
// - Hardware pin mapping constants (GATE_IN_1/2, GATE_OUT_1/2, PUSH_BUTTON, TOGGLE_SWITCH)
// - Hardware analog channel mapping constants (KNOB_1..4, CV_IN_1..4)
// - Floating point formatting ring buffer (f2a) for multi-value logging statements
// - Macro-free templated logging (LOG_INFO, LOG_WARN, LOG_ERROR, LOG_FATAL, LOG_INFO_EVERY_MS)
//   conditionally compiled via LOG_ON (or build option make LOG=0)

#ifndef UTIL_H
#define UTIL_H

#include <daisy_patch_sm.h>

using namespace daisy;
using namespace patch_sm;

// patch.Init() Hardware Pin Mappings
constexpr Pin GATE_IN_1  = DaisyPatchSM::B10;
constexpr Pin GATE_IN_2  = DaisyPatchSM::B9;
constexpr Pin GATE_OUT_1 = DaisyPatchSM::B5;
constexpr Pin GATE_OUT_2 = DaisyPatchSM::B6;

constexpr Pin PUSH_BUTTON   = DaisyPatchSM::B7;
constexpr Pin TOGGLE_SWITCH = DaisyPatchSM::B8;

// patch.Init() Hardware Analog Channel Mappings
// On the Daisy Patch SM, channels 0-3 correspond to the 4 potentiometers,
// and channels 4-7 correspond to the 4 front-panel CV input jacks.
constexpr int KNOB_1 = patch_sm::CV_1; // Index 0 (Pin C5)
constexpr int KNOB_2 = patch_sm::CV_2; // Index 1 (Pin C4)
constexpr int KNOB_3 = patch_sm::CV_3; // Index 2 (Pin C3)
constexpr int KNOB_4 = patch_sm::CV_4; // Index 3 (Pin C2)

constexpr int CV_IN_1 = patch_sm::CV_5; // Index 4 (CV In 1 Jack)
constexpr int CV_IN_2 = patch_sm::CV_6; // Index 5 (CV In 2 Jack)
constexpr int CV_IN_3 = patch_sm::CV_7; // Index 6 (CV In 3 Jack)
constexpr int CV_IN_4 = patch_sm::CV_8; // Index 7 (CV In 4 Jack)

// Precision used to print floats
#define FLOAT_PRECISION 5

// Hardware initialization with the choice of issuing debug
// statements. Once initialize, the hardware is accessible via
// the GetHardware() function.
void InitHardware(bool debug);
DaisyPatchSM *GetHardware();
uint32_t GetLogDeltaMs(uint32_t now);

// Format a float using an internal ring of 5 static buffers (128 bytes each).
// Up to 5 f2a() calls can be safely used in a single LOG_* / printf invocation
// without overwriting each other or needing explicit scratch buffers.
char *f2a(float f);
// Explicit buffer overload (kept for backward compatibility or when callers
// want dedicated long-lived buffers).
char *f2a(float f, char buffer[128]);
  
// Right now, this can't be moved into the C++ file, the template
// instanciation won't work.
#ifdef LOG_ON
template <typename... VA>
static void LOG_(const char *format, const char *what, VA... va) {
  char new_format[256];
  uint32_t now = System::GetNow();
  uint32_t delta = GetLogDeltaMs(now);
  snprintf(new_format, sizeof(new_format), "%s[%07lu+%04lu] %s", what,
           static_cast<unsigned long>(now),
           static_cast<unsigned long>(delta),
           format);
  GetHardware()->PrintLine(new_format, va...);
}
#else
template <typename... VA>
static void LOG_(const char* format, const char *what, VA... va) {}
#endif //  LOG_ON

// Log with //, !!, ** or +_O prefixes, an absolute timestamp in milliseconds
// since boot ([0000000]), and a relative delta (+0000) since the previous log.
// Logging a fatal error makes the program exit.
template <typename... VA>
void LOG_INFO(const char *format, VA... va) {
  LOG_(format, "// ", va...);
}

template <typename... VA>
void LOG_WARN(const char *format, VA... va) {
    LOG_(format, "!! ", va...);
}

template <typename... VA>
void LOG_ERROR(const char *format, VA... va) {
  LOG_(format, "** ", va...);
}

template <typename... VA>
void LOG_FATAL(const char *format, VA... va) {
  LOG_(format, "+_O ", va...);
  exit(1);
}

template <typename... VA>
bool LOG_INFO_EVERY_MS(size_t delay_ms, const char *format, VA... va) {
  static uint32_t last = System::GetNow();
  uint32_t now = System::GetNow();
  if (now - last > delay_ms) {
    last = now;
    LOG_INFO(format, va...);
    return true;
  }
  return false;
}

template <typename... VA>
void LOG_INFO_IF(bool condition, const char *format, VA... va) {
  if (condition) {
    LOG_INFO(format, va...);
  }
}

#endif
