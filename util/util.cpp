#include <daisy_patch_sm.h>
#include <daisysp.h>
#include <daisy.h>

#include "util.h"

using namespace daisy;
using namespace patch_sm;
using namespace daisysp;

static DaisyPatchSM hw_;
static bool debug_ = false;

static uint32_t log_prev_time_ = 0;
static bool log_has_prev_ = false;

uint32_t GetLogDeltaMs(uint32_t now) {
  uint32_t delta = log_has_prev_ ? (now - log_prev_time_) : 0;
  log_prev_time_ = now;
  log_has_prev_ = true;
  return delta;
}

void InitHardware(bool debug) {
  hw_.Init();
#ifdef LOG_ON
  // Wait for the terminal connection
  debug_ = debug;
  if (debug) {
    hw_.StartLog(true);
  }
  LOG_INFO("Hardware started...");
#else
  (void)debug;
  debug_ = false;
#endif
}

DaisyPatchSM *GetHardware() {
  return &hw_;
}

char *f2a(float f) {
  constexpr size_t kNumBuffers = 5;
  constexpr size_t kBufferSize = 128;
  static char buffers[kNumBuffers][kBufferSize];
  static size_t buf_idx = 0;

  char *buffer = buffers[buf_idx];
  buf_idx = (buf_idx + 1) % kNumBuffers;
  return f2a(f, buffer);
}

char *f2a(float f, char buffer[128]) {
  snprintf(buffer, 128, FLT_FMT(FLOAT_PRECISION), FLT_VAR(FLOAT_PRECISION, f));
  return buffer;
}
