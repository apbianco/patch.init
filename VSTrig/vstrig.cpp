#include <daisy_patch_sm.h>
#include <daisy.h>

#include "led.h"
#include "util.h"
#include "vstrig.h"

using namespace daisy;
using namespace patch_sm;

int main(void) {
  InitHardware(true);

  LED led;
  led.BlockBlink(2, 50);

  VSTrig t(GATE_IN_1, GATE_OUT_1, 50);
  t.Debug();
  t.SetLED(&led);
  t.Init();

  while(true) {
    t.Process();
    // LOG_INFO_EVERY_MS(1000, "Alive...");
  }
}
