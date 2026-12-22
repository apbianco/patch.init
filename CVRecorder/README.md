# CVRecorder

![](cvrecorder.png)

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

  **Persistent QSPI Storage**:
  When you stop recording, the captured CV sequence (up to `16,374`
  16-bit samples, ~16.4 seconds at 1 kHz) is automatically saved to the
  dedicated `[CVREC]` QSPI A/B storage slot (`0x016000`, 32 KB per copy)
  and restored on boot with header/CRC verification.

Left TODO:

- Use CV 2..4 to supplement scrub and speed knobs
