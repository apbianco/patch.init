# patch.init
Electrosmith's patch.Init() projects.

Builds against **`libDaisy` v9.0.0** and **`DaisySP`**.

### Building

A root `Makefile` orchestrates building all subprojects:
```bash
make all        # Build all projects
make clean      # Clean all projects
make LOG=0      # Build with USB logging disabled (omits boot delay on
                # standalone Eurorack power)
```

## util/

- `util.h`: `LOG_{INFO,WARN,ERROR,FATAL}` helper functions,
  hardware pin constants (`GATE_IN_1`/`2`, `GATE_OUT_1`/`2`,
  `PUSH_BUTTON`, `TOGGLE_SWITCH`), and hardware analog channel mapping
  constants (`KNOB_1`..`4`, `CV_IN_1`..`4`) mapping Daisy Patch
  SM channels (0-3 for potentiometers, 4-7 for front-panel CV input
  jacks). Logging is enabled by default and can be disabled at build
  time with `make LOG=0` (which omits `LOG_ON` and removes the USB
  terminal boot delay). Log output includes an absolute timestamp in
  milliseconds since boot and a relative delta in milliseconds since
  the previous log operation (`[0000000+0000]`). `f2a` methods help
  convert a float to a string for logging, with `FLOAT_PRECISION` digits.
  Really useful: `LOG_INFO_EVERY_MS` which allows you to print something
  at an interval in milli-seconds.

  Offers some simplified printing of floating point values (an internal
  ring of static buffers allows multiple `f2a` calls in one statement):

  ```
  float f1 = 1.2;
  float f2 = 1.3;
  LOG_INFO("f1=%s, f2=%s", f2a(f1), f2a(f2));
  ```

- `gate.h`: `InGate` and `OutGate` classes wrapping `daisy::GPIO` and
  `daisy::Pin` for Gate In 1/2 and Gate Out 1/2. Supports state
  detection, configurable pulse generation (`ArmPulse`,
  `UpdatePulse`), and square wave toggling.

- `vstrig.h`: Converts Eurorack V-Trig (+5V active) to Moog-style
  S-Trig (0V active) with gate pass-through and fixed-pulse duration
  modes.  Constructor pins default to `GATE_IN_1` and `GATE_OUT_1`,
  fully configurable. An optional `LED` instance can be attached via
  `SetLED()` to illuminate the faceplate LED while the trigger is active.
  Documents the inline "diode trick" to safely interface patch.Init()'s
  active push-pull gate output with vintage pull-up inputs (such as Moog
  or Behringer 911 modules).

- `knobs.h`: Create individual `Knob` class instances with range
   compentation. `PrintIfChange` and methods allow you to obtain a
   reading of the knobs and can be used to adjust compensation values
   to your own device (use the raw values for the knob fully CCW, at
   mid course and fully CW.) Then you can read fully compensated and
   scalled output and get an indication that the value has changed
   according to a chosen precision.

- `led.h`: Use to control the visible LED
  (`CV_OUT_2`/`C1`). `MemorizeVoltage()` and
  `RestoreMemorizedVoltage()` methods can be used to share the LED
  between implemented functionalities. The LED can for instance be
  used to meter a value (via the emitted light intensitty) then
  temporarily made to flash to indicate that a button is pressed and
  restored to its previous light intensity value.

  The input range (which can be choosen at instanciation time) is
  translated to a voltage that actually lights to LED from dimmest to
  brighest. Compensation values for your device can vary but are easy
  to measure.

- `transcaler.h`: Used to translate a scale a value from [v1, v2] to
  [V1, V2] in a linear fashion. Extremely handy to rectify the
  pentiometer values that are never exactly at 0.0 CCW, 1.0 CW and 0.5
  at their middile position or to properly drive the `LED` device
  described above.

- `cv.h`: Define the `CVIn` and `CVOut` classes. `CVIn` reads and
  linearizes the 4 external Eurorack CV inputs (-5.0V to +5.0V) using
  dual-segment calibration with factory helpers `CreateCVIn1()` through
  `CreateCVIn4()` mapped to `CV_IN_1`..`4` (`patch_sm::CV_5`..`CV_8`).
  `CVOut` instances drive the CV Out 1 DAC channel with offset and scale
  compensation.

- `push_button.h`: An instance of the `OnOffPushButton` class will
  tell you whether the patch.Init() push button is in the `OFF` or
  `ON` state and whether the last press was a long (>1 sec) press. a
  `LED` instance can be attached and the faceplate LED will rapidely
  flash when the button has been pressed for more than 1 second.

- `storage.h`: Non-volatile QSPI flash storage layer (`nvram::RecordHeader`,
  `nvram::StorageSlot<T>`, `nvram::VariableStorageSlot`) with a centralized
  4 KB-aligned partition table inside the bootloader-safe `0x010000`–`0x03FFFF`
  QSPI region (`TUNE` shared by GCCA/GCCA-2, `GCCA`, `GCCA-2`, and `CVREC`).
  Uses 8-byte ASCII tags, schema versioning, IEEE CRC32 integrity checks,
  unchanged-write skipping, and A/B sector ping-pong for power-loss safety.

## CV/

Demo code emitting a square wave on the CV out whose frequency is
controlled by the first knob.

## Knobs/

Monitor the values of all four knobs and print when a change in value
occurs (when a knob was turned.)

## Switches/

Map the state of the faceplate LED to the push button

## Gate/

Demonstrate `InGate` and `OutGate` usage by arming a 20ms pulse on
Gate Out 1 whenever a gate signal is detected on Gate In 1.

## ToggleSwitch/

Monitor and log the position (UP/DOWN) of the onboard 2-position
toggle switch.

## TuringMachine/

Shift-register based semi-random looping CV generator. (WIP - not
working)

## VSTrig/

Real-time Eurorack V-Trig (+5V) to Moog-style S-Trig (0V active) converter
with configurable gate pass-through or fixed-pulse duration modes (default:
50ms pulse). Illuminates the faceplate LED when the trigger is active and
outputs structured timing logs via USB serial (`[0000000+0000]`).

### The "Diode Trick" for S-Trig Interfacing

Vintage Moog hardware and clones (such as the 911 Envelope Generator) use
S-Trig (Switch Trigger) inputs that are internally pulled up to a positive
supply rail (+10V to +15V) and expect a short-to-ground (open collector) to
trigger.

Because `patch.Init()` drives its gate output via an active rail-to-rail
op-amp (0V to +5V), driving +5V when inactive can fight the external
pull-up and prevent the destination module from releasing or resetting.

To emulate a true open-collector output without extra active circuitry,
use the **diode trick**: wire a diode in series with the gate output:

```
patch.Init()                                Destination S-Trig
GATE_OUT_1 (Tip) ----|<|------------------> S-Trig Input (Tip)
                   (Cathode)
                (Stripe to Daisy)

GND (Sleeve)     -------------------------> GND (Sleeve)
```

- **Cathode (stripe)**: Connects to `GATE_OUT_1` on `patch.Init()`.
- **Anode**: Connects to the destination S-Trig input jack.
- **Recommended Diodes**: 1N4148 (standard switching diode) or a Schottky diode
  like BAT42, BAT43, or 1N5819 (recommended for lower forward voltage drop
  ~0.2–0.3V).
- **Operation**:
  - **Active (0V)**: Gate Out sinks current from the external pull-up through
    the forward-biased diode to ground, pulling the S-Trig line low to trigger.
  - **Inactive (+5V)**: The diode prevents `patch.Init()` from sourcing voltage
    into the destination input, allowing it to float high cleanly to its pull-up rail.

## CVRecorder/

Control voltage recorder and looper — see [CVRecorder/README.md](CVRecorder/README.md).

## GCCA/

Gate Controlled Chord Arpeggiator with V/Oct output and chord playing
drone — see [GCCA/README.md](GCCA/README.md).
