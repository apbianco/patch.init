# GCCA

![](gcca.png)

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
- **Persistent QSPI Storage**: Automatically loads and saves per-semitone
  (`C0`–`B5`) tuning trims in the shared `[TUNE]` QSPI slot (shared with
  `GCCA-2`, saved on exiting Tuning Mode when changed) and the
  chromatic/natural root-scale preference in `[GCCA]`, logging slot header
  metadata on boot.
