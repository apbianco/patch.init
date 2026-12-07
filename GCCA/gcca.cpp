#include <daisy_patch_sm.h>
#include <daisy.h>

#include "gcca.h"

#include "led.h"
#include "push_button.h"
#include "util.h"

using namespace daisy;
using namespace patch_sm;

int main(void) {
  InitHardware(true);

  LED led;
  led.BlockBlink(3, 100);

  OnOffPushButton button;
  button.SetLED(&led);

  gcca::State state;
  gcca::GCCA app(gcca::kDefaultLoopIntervalMs,
                 gcca::kDefaultTrigLengthMs);
  app.SetLED(&led);

  if (!app.Init(&state)) {
    LOG_FATAL("Initialization failed.");
    return -1;
  }
  app.Print();

  while (true) {
    OnOffPushButton::State button_state;
    if (button.GetStateIfChanged(&button_state)) {
      if (button_state.long_press) {
        app.ToggleTuningMode(&state);
      } else if (app.IsTuningMode()) {
        app.ResetCurrentNoteTune();
      } else {
        app.ToggleRootScale();
      }
    }

    app.Process(&state);

    // Report mode transitions (only when they happen).
    state.Report();

    // Every second, indicate we're alive and the operating mode we're in.
    // LOG_INFO_EVERY_MS(1000, "Alive [%s]", state.GetStateAsString());

    // Keep this ~1ms pacing delay: daisy::Switch::Debounce() shifts its
    // debounce register on every call and expects ~1kHz polling; without it,
    // OnOffPushButton's press/hold detection breaks.
    System::Delay(0);
  }
}
