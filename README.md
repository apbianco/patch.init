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

## CV/

Demo code emitting a square wave on the CV out whose frequency is
controlled by the first knob.

## Knobs/

Monitor the values of all four knobs and print when a change in value
occurs (when a knob was turned.)

## Switches/

Map the state of the faceplate LED to the push button

## GCCA/

Gate Controlled Chord Arpeggiator: advances one note per Gate In 1 (`B10`)
rising edge, outputting 1V/oct pitch CV on CV Out 1 with a 10ms trigger pulse
on Gate Out 1 (`B5`) on every note, plus a 10ms trigger pulse on Gate Out 2
(`B6`) and a faceplate LED flash at the start of each chord. Supports two chord
banks selected by the onboard Toggle Switch (`B8`): the built-in 24-chord
C-rooted table (UP, up to 5 notes) and the Roland J-6 alternate table of 24
Jazz, EDM, and Modern chord sets (DOWN, up to 4 notes). In normal mode,
potentiometers and CV inputs are read only right before the start of a chord
(`step 0`), so mid-chord adjustments never disrupt an active arpeggio.

- **Knob 1 (`CV_1`) & CV In 1 (`CV_5`)**:
  - **Normal mode**: Selects the active chord (built-in bank, 24 chords) or
    J-6 chord set (J-6 bank: 16 Jazz, 6 EDM, 2 Modern). Bipolar **CV In 1**
    (`-5V` to `+5V`) adds directly to Knob 1 (with Knob 1 at noon, `-5V`
    selects the first entry and `+5V` selects the last) through a
    midpoint-centered non-linear curve that moves slowly within `±1/8` of
    center and accelerates smoothly toward both ends.
  - **Tuning mode**: Adjusts **`±1` semitone** (`-100` to `+100` cents, `0c` at
    noon) for the selected note (`C0`–`B5`), remembered per semitone across all
    chords and transpositions (CV inputs are ignored in Tuning Mode).
- **Knob 2 (`CV_2`) & CV In 2 (`CV_6`)**: Base octave selection (`C0` at
  minimum to `C5` at maximum). In normal mode, bipolar **CV In 2** (`-5V` to
  `+5V`) adds directly to Knob 2.
- **Knob 3 (`CV_3`) & CV In 3 (`CV_7`)**: Number of notes to play (`0` =
  muted/no notes .. `5` in built-in bank, `0` .. `4` in J-6 bank; ignored in
  Tuning Mode). Bipolar **CV In 3** (`-5V` to `+5V`) adds directly to Knob 3.
- **Knob 4 (`CV_4`) & CV In 4 (`CV_8`)**:
  - **Normal mode**: Selects the root note (built-in bank) or the J-6 key
    button (J-6 bank) — either all **12 chromatic keys** (`C` through `B`) or
    the **7 natural keys** (`C, D, E, F, G, A, B`), toggled by a short
    push-button press. Bipolar **CV In 4** (`-5V` to `+5V`) adds directly to
    Knob 4.
  - **Tuning mode**: Selects the semitone to tune within the current octave
    (`C` fully CCW through `B` fully CW).
- **Toggle Switch (`B8`)**: Up = built-in 24-chord table (up to 5 notes);
  Down = 24-set J-6 chord table (up to 4 notes).
- **Gate In 1 (`B10`)**: External clock/trigger input; each rising edge
  advances to the next note in the chord.
- **Gate In 2 (`B9`) & Audio Out L/R (`OUT_L`, `OUT_R`)**: Rising-edge pulse on
  Gate In 2 triggers the built-in **5-voice stereo DaisySP `OscillatorBank`
  string-machine pad** (detuned 7-stop divide-down saw/square banks, stereo
  low-pass SVFs with shimmer LFO, 3.2s attack, 8.0s decay) playing
  all active notes of the current chord on `OUT_L` and `OUT_R` (stays silent
  unless triggered by `B9`, and fades out when muted or in Tuning Mode).
- **Gate Out 2 (`B6`) & Faceplate LED**: Emits a 10ms trigger pulse on Gate Out
  2 and flashes the LED once at the start of each chord (`step 0`) in normal
  mode (patch `B6 → B9` to trigger the stereo string pad automatically on every
  chord start).
- **Push Button**: Always starts running on power-up. **Short press** in normal
  mode toggles Knob 4 between 12 chromatic keys (**2 flashes**) and 7 natural
  keys (**1 flash**); in **Tuning Mode**, a short press resets the current
  note's trim to `0c`. **Long press (>1s)** toggles **Tuning Mode** (the LED
  flashes rapidly while holding, then shows the current note's bipolar trim
  brightness with half brightness = `0c` while the selected note pulses every
  `500ms`; long press again to exit).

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

My first patch.Init() application: a control voltage recorder. Record
a CV using knob #1 and then replay it, adjusting its amplitude with
knob #2 and speed/direction of the replay with knob #4.

It's been fully tested and works. As usualy, make sure to build with
`make LOG=0` otherwise you'll have to connect to the TTY for the
program to be able to print out and run (when `LOG=1`, the program
prints its current state and state transitions.)

- Turn it on, the faceplate LED will flash three times to indicate the
  system is ready.

- Long press the push button, the LED starts flashing at 1Hz. Turn
  knob #1 to adjust the CV to the level at which you want to start the
  recording. If you have CV1 out connected (to for instance a VCF) you
  will be able to hear where you want your CV recording to start from.

- Press the push button: the LED lights up at half intensity and you
  can start moving knob #1 to generate and record a 0V to 5V control
  voltage. That control voltage is mirrored on CV1 out. Press the push
  button when you want to stop the recording.

- The CV sequence you recorded will start to be played immediately on
  CV1 out. The LED will flash each time a sequence starts. Knob #2
  controls the amplitude of the replayed CV sequence. Knob #3 allows
  you to advance to start of the replay in the recorded sequence and
  knob #4 the speed (1x to 4x forward or backward) of the replay. Turn
  the knob #4 CC to play forward (noon position is 1x, the LED will
  flash briefly when you're at 1x) and CCW to play backward.

  The CV sequence can also be restarted by applying a positive gate
  signal to the input gate #1.

  **CV Input #1 Gain Control**:
  CV Input #1 controls the replay gain. When a voltage above a 50mV noise
  threshold (`kCvNoiseThreshold = 0.05f`) is detected on CV Input #1:
  - Knob #2 at `0.0`: CV Input #1 controls 100% of the gain.
  - Knob #2 at `1.0`: CV Input #1 controls nothing (knob holds full gain).
  - In between: smooth linear blend (`(1.0f - knob) * cv_norm + knob`).
  When no CV signal is present (unpatched or below noise threshold),
  Knob #2 operates normally as manual gain control.

![](cvrecorder.png)

Left TODO:

- Use CV 2..4 to supplement scrub and speed knobs
