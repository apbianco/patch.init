// Roland AIRA Compact J-6 alternate 4-note chord sets for GCCA.
//
// Contains all 24 Jazz (16), EDM (6), and Modern (2) chord sets from the
// J-6 Owner's Manual (Version 1.02, Chord Set List, pp. 25-33).
//
// Each set holds 12 harmonized voicings indexed by Knob 4 (keys C..B), with
// up to 4 notes per chord stored as signed int8_t semitone offsets relative
// to C3 = 0 (ordered lowest to highest). Unused slots hold kJ6NoNote.

#ifndef J6_CHORDS_H
#define J6_CHORDS_H

#include <cstddef>
#include <cstdint>

namespace gcca {

constexpr size_t kJ6MaxNotes   = 4;
constexpr size_t kJ6KeysPerSet = 12;
constexpr int8_t kJ6NoNote     = -128;

struct J6Chord {
#ifdef LOG_ON
  const char *name;
#endif
  int8_t notes[kJ6MaxNotes];
};

struct J6ChordSet {
  uint8_t set_number;
  const char *name;
  J6Chord chords[kJ6KeysPerSet];
};

#ifdef LOG_ON
#define GCCA_J6_CHORD(sym, n0, n1, n2, n3) { sym, { n0, n1, n2, n3 } }
#else
#define GCCA_J6_CHORD(sym, n0, n1, n2, n3) { { n0, n1, n2, n3 } }
#endif

constexpr J6ChordSet kJ6ChordTable[] = {
  // #3 Jazz
  { 3, "J6 #3 Jazz", {
    /* C  */ GCCA_J6_CHORD("D7sus2/C",     0,   4,   9,        14), // C3, E3, A3, D4
    /* C# */ GCCA_J6_CHORD("C#7#9",        1,   5,  11,        16), // C#3, F3, B3, E4
    /* D  */ GCCA_J6_CHORD("Dm9",          2,   5,  12,        16), // D3, F3, C4, E4
    /* D# */ GCCA_J6_CHORD("D7#9",         3,   7,  13,        18), // D#3, G3, C#4, F#4
    /* E  */ GCCA_J6_CHORD("E7#9",         4,   8,  14,        19), // E3, G#3, D4, G4
    /* F  */ GCCA_J6_CHORD("FM9",          5,   9,  16,        19), // F3, A3, E4, G4
    /* F# */ GCCA_J6_CHORD("F#7#9",        6,  10,  16,        21), // F#3, A#3, E4, A4
    /* G  */ GCCA_J6_CHORD("G7(13)",      -5,   5,  11,        16), // G2, F3, B3, E4
    /* G# */ GCCA_J6_CHORD("G#7(13)",     -4,   6,  12,        17), // G#2, F#3, C4, F4
    /* A  */ GCCA_J6_CHORD("Am7(11)",     -3,   7,  12,        14), // A2, G3, C4, D4
    /* A# */ GCCA_J6_CHORD("A#9",         -2,   8,  12,        14), // A#2, G#3, C4, D4
    /* B  */ GCCA_J6_CHORD("Bm7(11)",     -1,   9,  14,        16), // B2, A3, D4, E4
  } },
  // #4 Jazz
  { 4, "J6 #4 Jazz", {
    /* C  */ GCCA_J6_CHORD("Dsus2/C",      0,   4,   9,        14), // C3, E3, A3, D4
    /* C# */ GCCA_J6_CHORD("C#7#9",        1,   5,  11,        15), // C#3, F3, B3, D#4
    /* D  */ GCCA_J6_CHORD("Dm9",          2,   5,  12,        16), // D3, F3, C4, E4
    /* D# */ GCCA_J6_CHORD("D#9",          3,   7,  13,        17), // D#3, G3, C#4, F4
    /* E  */ GCCA_J6_CHORD("Em9",          4,   7,  14,        18), // E3, G3, D4, F#4
    /* F  */ GCCA_J6_CHORD("Fm9",         -7,   8,  15,        19), // F2, G#3, D#4, G4
    /* F# */ GCCA_J6_CHORD("F#m7b5",      -6,   9,  12,        16), // F#2, A3, C4, E4
    /* G  */ GCCA_J6_CHORD("Gaug7",       -5,   5,  11,        15), // G2, F3, B3, D#4
    /* G# */ GCCA_J6_CHORD("G#7(13)",     -4,   6,  12,        17), // G#2, F#3, C4, F4
    /* A  */ GCCA_J6_CHORD("Aaug7",       -3,   7,  13,        17), // A2, G3, C#4, F4
    /* A# */ GCCA_J6_CHORD("A#7(13)",     -2,   8,  14,        19), // A#2, G#3, D4, G4
    /* B  */ GCCA_J6_CHORD("Bm7(11)",     -1,   9,  14,        16), // B2, A3, D4, E4
  } },
  // #5 Jazz
  { 5, "J6 #5 Jazz", {
    /* C  */ GCCA_J6_CHORD("CM9",          0,   4,  11,        14), // C3, E3, B3, D4
    /* C# */ GCCA_J6_CHORD("C#M7",         1,   5,  12,        15), // C#3, F3, C4, D#4
    /* D  */ GCCA_J6_CHORD("DM9",          2,   6,  13,        16), // D3, F#3, C#4, E4
    /* D# */ GCCA_J6_CHORD("D#M9",         3,   7,  14,        17), // D#3, G3, D4, F4
    /* E  */ GCCA_J6_CHORD("EM9",          4,   8,  15,        18), // E3, G#3, D#4, F#4
    /* F  */ GCCA_J6_CHORD("FM9",          5,   9,  16,        19), // F3, A3, E4, G4
    /* F# */ GCCA_J6_CHORD("F#M9",         6,  10,  17,        20), // F#3, A#3, F4, G#4
    /* G  */ GCCA_J6_CHORD("GM9",          7,  11,  18,        21), // G3, B3, F#4, A4
    /* G# */ GCCA_J6_CHORD("G#M9",         8,  12,  19,        22), // G#3, C4, G4, A#4
    /* A  */ GCCA_J6_CHORD("AM9",          9,  13,  20,        23), // A3, C#4, G#4, B4
    /* A# */ GCCA_J6_CHORD("A#M9",        10,  14,  21,        24), // A#3, D4, A4, C5
    /* B  */ GCCA_J6_CHORD("BM9",         11,  15,  22,        25), // B3, D#4, A#4, C#5
  } },
  // #12 Jazz Min
  { 12, "J6 #12 Jazz Min", {
    /* C  */ GCCA_J6_CHORD("Cm7(11)",      0,  10,  15,        17), // C3, A#3, D#4, F4
    /* C# */ GCCA_J6_CHORD("C#7#9",        1,   5,  11,        16), // C#3, F3, B3, E4
    /* D  */ GCCA_J6_CHORD("Dm7b5",        2,  12,  17,        20), // D3, C4, F4, G#4
    /* D# */ GCCA_J6_CHORD("D#M7#5",       3,  11,  14,        19), // D#3, B3, D4, G4
    /* E  */ GCCA_J6_CHORD("E9",          -8,   8,  14,        18), // E2, G#3, D4, F#4
    /* F  */ GCCA_J6_CHORD("F9",          -7,   9,  15,        19), // F2, A3, D#4, G4
    /* F# */ GCCA_J6_CHORD("F#dim7",      -6,   9,  12,        15), // F#2, A3, C4, D#4
    /* G  */ GCCA_J6_CHORD("G7#9",        -5,  11,  17,        22), // G2, B3, F4, A#4
    /* G# */ GCCA_J6_CHORD("G#M7b5",      -4,  12,  14,        19), // G#2, C4, D4, G4
    /* A  */ GCCA_J6_CHORD("Am7b5",       -3,  12,  15,        19), // A2, C4, D#4, G4
    /* A# */ GCCA_J6_CHORD("A#m7",        -2,   8,  13,        17), // A#2, G#3, C#4, F4
    /* B  */ GCCA_J6_CHORD("Bdim7",       -1,   8,  14,        17), // B2, G#3, D4, F4
  } },
  // #13 Jazz Min
  { 13, "J6 #13 Jazz Min", {
    /* C  */ GCCA_J6_CHORD("Cm9",          0,   3,  10,        14), // C3, D#3, A#3, D4
    /* C# */ GCCA_J6_CHORD("C#9",          1,   5,  11,        15), // C#3, F3, B3, D#4
    /* D  */ GCCA_J6_CHORD("Dm9",          2,   5,  12,        16), // D3, F3, C4, E4
    /* D# */ GCCA_J6_CHORD("D#9",          3,   7,  13,        17), // D#3, G3, C#4, F4
    /* E  */ GCCA_J6_CHORD("EM9",         -8,   8,  15,        18), // E2, G#3, D#4, F#4
    /* F  */ GCCA_J6_CHORD("Fm9",         -7,   8,  15,        19), // F2, G#3, D#4, G4
    /* F# */ GCCA_J6_CHORD("F#dim7",      -6,   9,  12,        15), // F#2, A3, C4, D#4
    /* G  */ GCCA_J6_CHORD("G7(13)",      -5,   5,  11,        16), // G2, F3, B3, E4
    /* G# */ GCCA_J6_CHORD("G#m6",        -4,  11,  15,        17), // G#2, B3, D#4, F4
    /* A  */ GCCA_J6_CHORD("Am7b5",       -3,  12,  15,        19), // A2, C4, D#4, G4
    /* A# */ GCCA_J6_CHORD("A#m7",        -2,   8,  13,        17), // A#2, G#3, C#4, F4
    /* B  */ GCCA_J6_CHORD("Bm7b5",       -1,   9,  14,        17), // B2, A3, D4, F4
  } },
  // #82 Jazz/Bossa
  { 82, "J6 #82 Jazz/Bossa", {
    /* C  */ GCCA_J6_CHORD("Gm7",         -5,   5,  10,        14), // G2, F3, Bb3, D4
    /* C# */ GCCA_J6_CHORD("Bb/Ab",       -4,   5,  10,        14), // Ab2, F3, Bb3, D4
    /* D  */ GCCA_J6_CHORD("Am7",         -3,   7,  12,        16), // A2, G3, C4, E4
    /* D# */ GCCA_J6_CHORD("C/Bb",        -2,   7,  12,        16), // Bb2, G3, C4, E4
    /* E  */ GCCA_J6_CHORD("Bm7",         -1,   9,  14,        18), // B2, A3, D4, F#4
    /* F  */ GCCA_J6_CHORD("D/C",          0,   9,  14,        18), // C3, A3, D4, F#4
    /* F# */ GCCA_J6_CHORD("C#m7",         1,  11,  16,        20), // C#3, B3, E4, G#4
    /* G  */ GCCA_J6_CHORD("E/D",          2,  11,  16,        20), // D3, B3, E4, G#4
    /* G# */ GCCA_J6_CHORD("D#m7",         3,  13,  18,        22), // D#3, C#4, F#4, A#4
    /* A  */ GCCA_J6_CHORD("F#/E",         4,  13,  18,        22), // E3, C#4, F#4, A#4
    /* A# */ GCCA_J6_CHORD("Fm7",          5,  15,  20,        24), // F3, Eb4, Ab4, C5
    /* B  */ GCCA_J6_CHORD("Ab/Gb",        6,  15,  20,        24), // Gb3, Eb4, Ab4, C5
  } },
  // #85 Jazz
  { 85, "J6 #85 Jazz", {
    /* C  */ GCCA_J6_CHORD("CM7#11",       0,  16,  18,        23), // C3, E4, F#4, B4
    /* C# */ GCCA_J6_CHORD("DbM7#11",      1,  17,  19,        24), // Db3, F4, G4, C5
    /* D  */ GCCA_J6_CHORD("Dm9",          2,  17,  19,        28), // D3, F4, G4, E5
    /* D# */ GCCA_J6_CHORD("EbM7#11",      3,  19,  21,        26), // Eb3, G4, A4, D5
    /* E  */ GCCA_J6_CHORD("Em9",          4,  19,  21,        30), // E3, G4, A4, F#5
    /* F  */ GCCA_J6_CHORD("FM7#11",       5,  21,  23,        28), // F3, A4, B4, E5
    /* F# */ GCCA_J6_CHORD("F#m11",        6,  21,  23,        28), // F#3, A4, B4, E5
    /* G  */ GCCA_J6_CHORD("G6/9",         7,  23,  28,        33), // G3, B4, E5, A5
    /* G# */ GCCA_J6_CHORD("AbM7#11",      8,  24,  26,        31), // Ab3, C5, D5, G5
    /* A  */ GCCA_J6_CHORD("Am9",          9,  24,  26,        35), // A3, C5, D5, B5
    /* A# */ GCCA_J6_CHORD("BbM13",       10,  21,  26,        31), // Bb3, A4, D5, G5
    /* B  */ GCCA_J6_CHORD("Bm11b5",      11,  17,  21,        28), // B3, F4, A4, E5
  } },
  // #86 Jazz
  { 86, "J6 #86 Jazz", {
    /* C  */ GCCA_J6_CHORD("CM9",          0,  14,  16,        23), // C3, D4, E4, B4
    /* C# */ GCCA_J6_CHORD("Db9#11",       1,  11,  17,        22), // Db3, B3, F4, Bb4
    /* D  */ GCCA_J6_CHORD("Dm9",          2,  16,  17,        24), // D3, E4, F4, C5
    /* D# */ GCCA_J6_CHORD("D13b9/Eb",     3,  12,  18,        23), // Eb3, C4, Gb4, B4
    /* E  */ GCCA_J6_CHORD("Em11",         4,  14,  19,        21), // E3, D4, G4, A4
    /* F  */ GCCA_J6_CHORD("FM13",         5,  14,  16,        21), // F3, D4, E4, A4
    /* F# */ GCCA_J6_CHORD("E/F",          5,  16,  20,        23), // F3, E4, G#4, B4
    /* G  */ GCCA_J6_CHORD("FM7/G",        7,  17,  21,        28), // G3, F4, A4, E5
    /* G# */ GCCA_J6_CHORD("Ab7#9#5",      8,  24,  28,        35), // Ab3, C5, E5, B5
    /* A  */ GCCA_J6_CHORD("Am9/11",       9,  24,  26,        35), // A3, C5, D5, B5
    /* A# */ GCCA_J6_CHORD("BbM9",        10,  24,  26,        33), // Bb3, C5, D5, A5
    /* B  */ GCCA_J6_CHORD("Bdim7",       11,  20,  26,        31), // B3, Ab4, D5, G5
  } },
  // #87 Jazz
  { 87, "J6 #87 Jazz", {
    /* C  */ GCCA_J6_CHORD("Cmaj7",        0,   7,  11,        16), // C3, G3, B3, E4
    /* C# */ GCCA_J6_CHORD("Aadd9/C#",     1,   9,  11,        16), // C#3, A3, B3, E4
    /* D  */ GCCA_J6_CHORD("Dm6",          2,   9,  11,        17), // D3, A3, B3, F4
    /* D# */ GCCA_J6_CHORD("B7/D#",        3,   9,  11,        18), // D#3, A3, B3, F#4
    /* E  */ GCCA_J6_CHORD("Em7",          4,  11,  14,        19), // E3, B3, D4, G4
    /* F  */ GCCA_J6_CHORD("Fmaj9",        5,   9,  16,        19), // F3, A3, E4, G4
    /* F# */ GCCA_J6_CHORD("Dadd9/F#",     6,  14,  16,        21), // F#3, D4, E4, A4
    /* G  */ GCCA_J6_CHORD("Gm7/9",        7,  10,  17,        21), // G3, Bb3, F4, A4
    /* G# */ GCCA_J6_CHORD("Abmaj9",       8,  12,  19,        22), // Ab3, C4, G4, Bb4
    /* A  */ GCCA_J6_CHORD("Cadd9/G",      7,  12,  16,        23), // G3, C4, E4, B4
    /* A# */ GCCA_J6_CHORD("Eadd9/G#",     8,  16,  18,        23), // G#3, E4, F#4, B4
    /* B  */ GCCA_J6_CHORD("Asus7",        9,  19,  23,        26), // A3, G4, B4, D5
  } },
  // #88 Jazz
  { 88, "J6 #88 Jazz", {
    /* C  */ GCCA_J6_CHORD("Fmaj7/9",      4,   7,   9,        12), // E3, G3, A3, C4
    /* C# */ GCCA_J6_CHORD("Gm7/b5",       5,   7,  10,        13), // F3, G3, Bb3, Db4
    /* D  */ GCCA_J6_CHORD("Abmaj7/9",     7,  10,  12,        15), // G3, Bb3, C4, Eb4
    /* D# */ GCCA_J6_CHORD("Bbm7/b5",      8,  10,  13,        16), // Ab3, Bb3, Db4, E4
    /* E  */ GCCA_J6_CHORD("Bmaj7/9",     10,  13,  15,        18), // A#3, C#4, D#4, F#4
    /* F  */ GCCA_J6_CHORD("C#m7/b5",     11,  13,  16,        19), // B3, C#4, E4, G4
    /* F# */ GCCA_J6_CHORD("DM7/9",       13,  16,  18,        21), // C#4, E4, F#4, A4
    /* G  */ GCCA_J6_CHORD("Em7/b5",      14,  16,  19,        22), // D4, E4, G4, A#4
    /* G# */ GCCA_J6_CHORD("CM7/9",       14,  16,  19,        23), // D4, E4, G4, B4
    /* A  */ GCCA_J6_CHORD("Dm7b5/9",     16,  17,  20,        24), // E4, F4, Ab4, C5
    /* A# */ GCCA_J6_CHORD("GbM7/9",      17,  20,  22,        25), // F4, Ab4, Bb4, Db5
    /* B  */ GCCA_J6_CHORD("Abm7/b5",     18,  20,  23,        26), // Gb4, Ab4, B4, D5
  } },
  // #89 Jazz
  { 89, "J6 #89 Jazz", {
    /* C  */ GCCA_J6_CHORD("Cadd9",       12,  14,  16,        19), // C4, D4, E4, G4
    /* C# */ GCCA_J6_CHORD("C#dim7",      13,  16,  19,        22), // C#4, E4, G4, A#4
    /* D  */ GCCA_J6_CHORD("Gadd13/B",    11,  14,  16,        19), // B3, D4, E4, G4
    /* D# */ GCCA_J6_CHORD("D#dim#5",     15,  18,  21,        23), // D#4, F#4, A4, B4
    /* E  */ GCCA_J6_CHORD("FM7/E",       16,  17,  21,        24), // E4, F4, A4, C5
    /* F  */ GCCA_J6_CHORD("G7sus2/F",    17,  19,  21,        26), // F4, G4, A4, D5
    /* F# */ GCCA_J6_CHORD("D#dim7",      15,  18,  21,        24), // D#4, F#4, A4, C5
    /* G  */ GCCA_J6_CHORD("C6",          12,  16,  19,        21), // C4, E4, G4, A4
    /* G# */ GCCA_J6_CHORD("Ddim7",       14,  17,  20,        23), // D4, F4, G#4, B4
    /* A  */ GCCA_J6_CHORD("Am/C",        12,  16,  21,        24), // C4, E4, A4, C5
    /* A# */ GCCA_J6_CHORD("Dm7b5",       14,  17,  20,        24), // D4, F4, G#4, C5
    /* B  */ GCCA_J6_CHORD("G7/D",        14,  17,  19,        23), // D4, F4, G4, B4
  } },
  // #90 Jazz
  { 90, "J6 #90 Jazz", {
    /* C  */ GCCA_J6_CHORD("Em7",          4,   7,  11,        14), // E3, G3, B3, D4
    /* C# */ GCCA_J6_CHORD("Edim7",        4,   7,  10,        13), // E3, G3, A#3, C#4
    /* D  */ GCCA_J6_CHORD("FM7",          5,   9,  12,        16), // F3, A3, C4, E4
    /* D# */ GCCA_J6_CHORD("F#dim7",       6,   9,  12,        15), // F#3, A3, C4, D#4
    /* E  */ GCCA_J6_CHORD("Em7",          4,   7,  11,        14), // E3, G3, B3, D4
    /* F  */ GCCA_J6_CHORD("C6/E",         4,   7,   9,        12), // E3, G3, A3, C4
    /* F# */ GCCA_J6_CHORD("F#dim7",       6,   9,  12,        15), // F#3, A3, C4, D#4
    /* G  */ GCCA_J6_CHORD("FM7b5",        5,   9,  11,        16), // F3, A3, B3, E4
    /* G# */ GCCA_J6_CHORD("Eb7/F",        5,   8,  11,        16), // F3, G#3, B3, E4
    /* A  */ GCCA_J6_CHORD("Gadd9",        7,   9,  11,        14), // G3, A3, B3, D4
    /* A# */ GCCA_J6_CHORD("A#11/F",       5,  10,  14,        16), // F3, A#3, D4, E4
    /* B  */ GCCA_J6_CHORD("F#dim7",       6,   9,  12,        15), // F#3, A3, C4, D#4
  } },
  // #91 Jazz
  { 91, "J6 #91 Jazz", {
    /* C  */ GCCA_J6_CHORD("Gm7",         -5,   5,  10,        14), // G2, F3, A#3, D4
    /* C# */ GCCA_J6_CHORD("G#M7",        -4,   7,  12,        15), // G#2, G3, C4, D#4
    /* D  */ GCCA_J6_CHORD("Am7",         -3,   7,  12,        16), // A2, G3, C4, E4
    /* D# */ GCCA_J6_CHORD("A#M7",        -2,   9,  14,        17), // A#2, A3, D4, F4
    /* E  */ GCCA_J6_CHORD("G/B",         -1,   7,  14, kJ6NoNote), // B2, G3, D4
    /* F  */ GCCA_J6_CHORD("D#M7",         3,   7,  10,        14), // D#3, G3, A#3, D4
    /* F# */ GCCA_J6_CHORD("A#/D",         3,   7,  10,        14), // D#3, G3, A#3, D4
    /* G  */ GCCA_J6_CHORD("D",            2,   6,   9,        14), // D3, F#3, A3, D4
    /* G# */ GCCA_J6_CHORD("CM7sus2",      0,   7,  11,        14), // C3, G3, B3, D4
    /* A  */ GCCA_J6_CHORD("Em7",          4,   7,  11,        14), // E3, G3, B3, D4
    /* A# */ GCCA_J6_CHORD("F6",           5,   9,  12,        14), // F3, A3, C4, D4
    /* B  */ GCCA_J6_CHORD("C6sus2b5",     0,   6,   9,        14), // C3, F#3, A3, D4
  } },
  // #92 Jazz
  { 92, "J6 #92 Jazz", {
    /* C  */ GCCA_J6_CHORD("A#M7",        -2,   2,   5,         9), // A#2, D3, F3, A3
    /* C# */ GCCA_J6_CHORD("BM7",         -1,   3,   6,        10), // B2, D#3, F#3, A#3
    /* D  */ GCCA_J6_CHORD("Cm7b5",        0,   3,   6,        10), // C3, D#3, F#3, A#3
    /* D# */ GCCA_J6_CHORD("C#dim7",       1,   4,   7,        10), // C#3, E3, G3, A#3
    /* E  */ GCCA_J6_CHORD("Em7b5/D",      2,   4,   7,        10), // D3, E3, G3, A#3
    /* F  */ GCCA_J6_CHORD("Fm7/D#",       3,   5,   8,        12), // D#3, F3, G#3, C4
    /* F# */ GCCA_J6_CHORD("Edim7",        4,   7,  10,        13), // E3, G3, A#3, C#4
    /* G  */ GCCA_J6_CHORD("F7/D#",        3,   5,   9,        12), // D#3, F3, A3, C4
    /* G# */ GCCA_J6_CHORD("F#dim7",       6,   9,  12,        15), // F#3, A3, C4, D#4
    /* A  */ GCCA_J6_CHORD("Gm7/F",        5,   7,  10,        14), // F3, G3, A#3, D4
    /* A# */ GCCA_J6_CHORD("G#M7/D#",      3,   7,   8,        12), // D#3, G3, G#3, C4
    /* B  */ GCCA_J6_CHORD("F7/D#",        3,   5,   9,        12), // D#3, F3, A3, C4
  } },
  // #93 Jazz
  { 93, "J6 #93 Jazz", {
    /* C  */ GCCA_J6_CHORD("A#M7/A",      -3,  -2,   2,         5), // A2, A#2, D3, F3
    /* C# */ GCCA_J6_CHORD("G#6",         -4,   0,   3,         5), // G#2, C3, D#3, F3
    /* D  */ GCCA_J6_CHORD("Am7",         -3,   0,   4,         7), // A2, C3, E3, G3
    /* D# */ GCCA_J6_CHORD("A#M7",        -2,   2,   5,         9), // A#2, D3, F3, A3
    /* E  */ GCCA_J6_CHORD("Gadd11/B",    -1,   0,   2,         7), // B2, C3, D3, G3
    /* F  */ GCCA_J6_CHORD("FM7/C",        0,   4,   5,         9), // C3, E3, F3, A3
    /* F# */ GCCA_J6_CHORD("A7/C",         1,   4,   7,         9), // C#3, E3, G3, A3
    /* G  */ GCCA_J6_CHORD("D7/C",         0,   2,   6,         9), // C3, D3, F#3, A3
    /* G# */ GCCA_J6_CHORD("D#M7b5/D",     2,   3,   7,         9), // D3, D#3, G3, A3
    /* A  */ GCCA_J6_CHORD("Cadd9/D",      2,   4,   7,        12), // D3, E3, G3, C4
    /* A# */ GCCA_J6_CHORD("Fadd9",        5,   7,   9,        12), // F3, G3, A3, C4
    /* B  */ GCCA_J6_CHORD("Cdim7",        0,   3,   6,         9), // C3, D#3, F#3, A3
  } },
  // #94 Jazz
  { 94, "J6 #94 Jazz", {
    /* C  */ GCCA_J6_CHORD("CM7",          0,   7,  16,        23), // C3, G3, E4, B4
    /* C# */ GCCA_J6_CHORD("DbM7",         1,   8,  17,        24), // C#3, G#3, F4, C5
    /* D  */ GCCA_J6_CHORD("Dm7",          2,   9,  17,        24), // D3, A3, F4, C5
    /* D# */ GCCA_J6_CHORD("Ebm7add13",    3,  13,  18,        24), // D#3, C#4, F#4, C5
    /* E  */ GCCA_J6_CHORD("Em7/b13",      4,  14,  19,        24), // E3, D4, G4, C5
    /* F  */ GCCA_J6_CHORD("Fm7",          5,  15,  20,        24), // F3, D#4, G#4, C5
    /* F# */ GCCA_J6_CHORD("F#m7/b5",      6,  16,  21,        24), // F#3, E4, A4, C5
    /* G  */ GCCA_J6_CHORD("G9sus",        7,  12,  17,        21), // G3, C4, F4, A4
    /* G# */ GCCA_J6_CHORD("G#dim7",       8,  14,  17,        23), // G#3, D4, F4, B4
    /* A  */ GCCA_J6_CHORD("Am6",          9,  16,  18,        24), // A3, E4, F#4, C5
    /* A# */ GCCA_J6_CHORD("F/Bb",        -2,  12,  17,        21), // A#2, C4, F4, A4
    /* B  */ GCCA_J6_CHORD("Bdim7",       -1,   5,  14,        20), // B2, F3, D4, G#4
  } },
  // #59 EDM
  { 59, "J6 #59 EDM", {
    /* C  */ GCCA_J6_CHORD("CM9",          0,   2,   9,        11), // C3, D3, A3, B3
    /* C# */ GCCA_J6_CHORD("C6",           3,   4,   6,        11), // D#3, E3, F#3, B3
    /* D  */ GCCA_J6_CHORD("Dm9",          2,   4,  11,        13), // D3, E3, B3, C#4
    /* D# */ GCCA_J6_CHORD("Dm6",          5,   6,  13,        20), // F3, F#3, C#4, G#4
    /* E  */ GCCA_J6_CHORD("EM9",          4,   6,  13,        15), // E3, F#3, C#4, D#4
    /* F  */ GCCA_J6_CHORD("FM9",          5,   7,  14,        16), // F3, G3, D4, E4
    /* F# */ GCCA_J6_CHORD("F6",           8,   9,  16,        23), // G#3, A3, E4, B4
    /* G  */ GCCA_J6_CHORD("GM9",          7,   9,  16,        18), // G3, A3, E4, F#4
    /* G# */ GCCA_J6_CHORD("G6",          10,  11,  13,        18), // A#3, B3, C#4, F#4
    /* A  */ GCCA_J6_CHORD("Am9",          9,  11,  18,        32), // A3, B3, F#4, G#5
    /* A# */ GCCA_J6_CHORD("Am6",         12,  13,  20,        27), // C4, C#4, G#4, D#5
    /* B  */ GCCA_J6_CHORD("Bm9",         11,  13,  20,        34), // B3, C#4, G#4, A#5
  } },
  // #60 EDM
  { 60, "J6 #60 EDM", {
    /* C  */ GCCA_J6_CHORD("CM13(no3)",    0,   2,   9,        11), // C3, D3, A3, B3
    /* C# */ GCCA_J6_CHORD("EM9(no3)",     3,   4,  11,        18), // D#3, E3, B3, F#4
    /* D  */ GCCA_J6_CHORD("DM13(no3)",    2,   4,  11,        13), // D3, E3, B3, C#4
    /* D# */ GCCA_J6_CHORD("F#M9(no3)",    5,   6,  13,        20), // F3, F#3, C#4, G#4
    /* E  */ GCCA_J6_CHORD("EM13(no3)",    4,   6,  13,        15), // E3, F#3, C#4, D#4
    /* F  */ GCCA_J6_CHORD("FM13(no3)",    5,   7,  14,        16), // F3, G3, D4, E4
    /* F# */ GCCA_J6_CHORD("AM9(no3)",     8,   9,  16,        23), // G#3, A3, E4, B4
    /* G  */ GCCA_J6_CHORD("GM13(no3)",    7,   9,  16,        18), // G3, A3, E4, F#4
    /* G# */ GCCA_J6_CHORD("BM9(no3)",    10,  11,  18,        25), // A#3, B3, F#4, C#5
    /* A  */ GCCA_J6_CHORD("AM13(no3)",    9,  11,  18,        20), // A3, B3, F#4, G#4
    /* A# */ GCCA_J6_CHORD("C#M9(no3)",   12,  13,  20,        27), // C4, C#4, G#4, D#5
    /* B  */ GCCA_J6_CHORD("BM13(no3)",   11,  13,  20,        22), // B3, C#4, G#4, A#4
  } },
  // #61 EDM
  { 61, "J6 #61 EDM", {
    /* C  */ GCCA_J6_CHORD("Csus9/13",     0,   7,  14,        21), // C3, G3, D4, A4
    /* C# */ GCCA_J6_CHORD("C6",           0,   7,  21,        28), // C3, G3, A4, E5
    /* D  */ GCCA_J6_CHORD("Dsus9/13",     2,   9,  16,        23), // D3, A3, E4, B4
    /* D# */ GCCA_J6_CHORD("D6",           2,   9,  23,        30), // D3, A3, B4, F#5
    /* E  */ GCCA_J6_CHORD("Esus9/13",     4,  11,  18,        25), // E3, B3, F#4, C#5
    /* F  */ GCCA_J6_CHORD("Fsus9/13",     5,  12,  19,        26), // F3, C4, G4, D5
    /* F# */ GCCA_J6_CHORD("F6",           5,  12,  21,        26), // F3, C4, A4, D5
    /* G  */ GCCA_J6_CHORD("Gsus9/13",     7,  14,  21,        28), // G3, D4, A4, E5
    /* G# */ GCCA_J6_CHORD("G6",           7,  14,  16,        23), // G3, D4, E4, B4
    /* A  */ GCCA_J6_CHORD("Asus9/13",     9,  16,  23,        30), // A3, E4, B4, F#5
    /* A# */ GCCA_J6_CHORD("A6",           9,  16,  18,        25), // A3, E4, F#4, C#5
    /* B  */ GCCA_J6_CHORD("Bsus9/13",    11,  18,  25,        32), // B3, F#4, C#5, G#5
  } },
  // #62 EDM
  { 62, "J6 #62 EDM", {
    /* C  */ GCCA_J6_CHORD("CM13",         0,   9,  11,        16), // C3, A3, B3, E4
    /* C# */ GCCA_J6_CHORD("C#sus9",       1,   6,  10,        15), // C#3, F#3, A#3, D#4
    /* D  */ GCCA_J6_CHORD("DM13",         2,  11,  13,        18), // D3, B3, C#4, F#4
    /* D# */ GCCA_J6_CHORD("D#sus9",       3,   8,  10,        17), // D#3, G#3, A#3, F4
    /* E  */ GCCA_J6_CHORD("EM13",         4,  13,  15,        20), // E3, C#4, D#4, G#4
    /* F  */ GCCA_J6_CHORD("FM13",         5,  14,  16,        21), // F3, D4, E4, A4
    /* F# */ GCCA_J6_CHORD("F#sus9",       6,  11,  13,        20), // F#3, B3, C#4, G#4
    /* G  */ GCCA_J6_CHORD("GMaj13",       7,  16,  18,        23), // G3, E4, F#4, B4
    /* G# */ GCCA_J6_CHORD("Absus9",       8,  13,  15,        22), // G#3, C#4, D#4, A#4
    /* A  */ GCCA_J6_CHORD("AM13",         9,  18,  20,        25), // A3, F#4, G#4, C#5
    /* A# */ GCCA_J6_CHORD("Bbsus9",      10,  15,  17,        24), // A#3, D#4, F4, C5
    /* B  */ GCCA_J6_CHORD("BM13",        11,  20,  22,        27), // B3, G#4, A#4, D#5
  } },
  // #63 EDM
  { 63, "J6 #63 EDM", {
    /* C  */ GCCA_J6_CHORD("CM7",         -5,   0,  11,        16), // G2, C3, B3, E4
    /* C# */ GCCA_J6_CHORD("Dbm7",        -4,   1,  11,        16), // G#2, C#3, B3, E4
    /* D  */ GCCA_J6_CHORD("Dm7",         -3,   2,  12,        17), // A2, D3, C4, F4
    /* D# */ GCCA_J6_CHORD("Eb6",         -2,   3,  12,        19), // A#2, D#3, C4, G4
    /* E  */ GCCA_J6_CHORD("Em7",         -1,   4,  14,        19), // B2, E3, D4, G4
    /* F  */ GCCA_J6_CHORD("FM7",          0,   5,  16,        21), // C3, F3, E4, A4
    /* F# */ GCCA_J6_CHORD("Gbm7",         1,   6,  16,        21), // C#3, F#3, E4, A4
    /* G  */ GCCA_J6_CHORD("GM7",          2,   7,  18,        23), // D3, G3, F#4, B4
    /* G# */ GCCA_J6_CHORD("Abm7",         3,   8,  18,        23), // D#3, G#3, F#4, B4
    /* A  */ GCCA_J6_CHORD("Am7",          4,   9,  19,        24), // E3, A3, G4, C5
    /* A# */ GCCA_J6_CHORD("Bb6",          5,  11,  19,        26), // F3, B3, G4, D5
    /* B  */ GCCA_J6_CHORD("Bm7",          6,  11,  21,        26), // F#3, B3, A4, D5
  } },
  // #64 EDM
  { 64, "J6 #64 EDM", {
    /* C  */ GCCA_J6_CHORD("C6",           0,   7,   9,        16), // C3, G3, A3, E4
    /* C# */ GCCA_J6_CHORD("AM7",          1,   8,   9,        16), // C#3, G#3, A3, E4
    /* D  */ GCCA_J6_CHORD("D6",           2,   9,  11,        18), // D3, A3, B3, F#4
    /* D# */ GCCA_J6_CHORD("BM7",          3,  10,  11,        18), // D#3, A#3, B3, F#4
    /* E  */ GCCA_J6_CHORD("E6",           4,  11,  13,        20), // E3, B3, C#4, G#4
    /* F  */ GCCA_J6_CHORD("F6",           5,  12,  14,        21), // F3, C4, D4, A4
    /* F# */ GCCA_J6_CHORD("DM7",          6,  13,  14,        21), // F#3, C#4, D4, A4
    /* G  */ GCCA_J6_CHORD("G6",           7,  14,  16,        23), // G3, D4, E4, B4
    /* G# */ GCCA_J6_CHORD("EM7",          8,  15,  16,        23), // G#3, D#4, E4, B4
    /* A  */ GCCA_J6_CHORD("A6",           9,  16,  18,        25), // A3, E4, F#4, C#5
    /* A# */ GCCA_J6_CHORD("GbM7",        10,  17,  18,        25), // A#3, F4, F#4, C#5
    /* B  */ GCCA_J6_CHORD("B6",          11,  18,  20,        27), // B3, F#4, G#4, D#5
  } },
  // #99 Modern
  { 99, "J6 #99 Modern", {
    /* C  */ GCCA_J6_CHORD("CM13",         0,   4,   9,        11), // C3, E3, A3, B3
    /* C# */ GCCA_J6_CHORD("AM9/C#",       1,   4,   9,        11), // C#3, E3, A3, B3
    /* D  */ GCCA_J6_CHORD("Dm13",         2,   5,  11,        12), // D3, F3, B3, C4
    /* D# */ GCCA_J6_CHORD("EbM13",        3,   7,  12,        14), // D#3, G3, C4, D4
    /* E  */ GCCA_J6_CHORD("CM9/E",        4,   7,  12,        14), // E3, G3, C4, D4
    /* F  */ GCCA_J6_CHORD("FM13",         5,   9,  14,        16), // F3, A3, D4, E4
    /* F# */ GCCA_J6_CHORD("FmM13",        5,   8,  14,        16), // F3, G#3, D4, E4
    /* G  */ GCCA_J6_CHORD("CM9(no3)/G",   7,  12,  14,        23), // G3, C4, D4, B4
    /* G# */ GCCA_J6_CHORD("AbMb5/#9",     8,  12,  14,        23), // G#3, C4, D4, B4
    /* A  */ GCCA_J6_CHORD("Am11",        -3,   0,   7,        14), // A2, C3, G3, D4
    /* A# */ GCCA_J6_CHORD("BbM9",        -2,   0,   9,        14), // A#2, C3, A3, D4
    /* B  */ GCCA_J6_CHORD("G6/9",        -1,   7,   9,        16), // B2, G3, A3, E4
  } },
  // #100 Modern
  { 100, "J6 #100 Modern", {
    /* C  */ GCCA_J6_CHORD("CM9",          0,  14,  16,        23), // C3, D4, E4, B4
    /* C# */ GCCA_J6_CHORD("Cm9",          0,  14,  15,        22), // C3, D4, Eb4, Bb4
    /* D  */ GCCA_J6_CHORD("Dm9",          2,  16,  17,        24), // D3, E4, F4, C5
    /* D# */ GCCA_J6_CHORD("Dm6/9",        2,  16,  17,        23), // D3, E4, F4, B4
    /* E  */ GCCA_J6_CHORD("CM9/E",        4,  12,  14,        23), // E3, C4, D4, B4
    /* F  */ GCCA_J6_CHORD("Dm9/F",        5,  14,  16,        24), // F3, D4, E4, C5
    /* F# */ GCCA_J6_CHORD("D9/F#",        6,  14,  16,        24), // F#3, D4, E4, C5
    /* G  */ GCCA_J6_CHORD("Gsus13",       7,  17,  21,        28), // G3, F4, A4, E5
    /* G# */ GCCA_J6_CHORD("G13b9",        7,  17,  20,        28), // G3, F4, Ab4, E5
    /* A  */ GCCA_J6_CHORD("AbMaj13",      8,  19,  22,        28), // Ab3, G4, Bb4, E5
    /* A# */ GCCA_J6_CHORD("AbDimM7",      8,  17,  23,        31), // Ab3, F4, B4, G5
    /* B  */ GCCA_J6_CHORD("BbM13",       10,  19,  26,        33), // Bb3, G4, D5, A5
  } },
};

#undef GCCA_J6_CHORD

constexpr size_t kNumJ6Sets = sizeof(kJ6ChordTable) / sizeof(kJ6ChordTable[0]);

// Count the number of valid notes in a J-6 chord entry (1..kJ6MaxNotes).
constexpr size_t J6ChordNoteCount(const J6Chord &chord) {
  return (chord.notes[3] != kJ6NoNote) ? 4 :
         (chord.notes[2] != kJ6NoNote) ? 3 :
         (chord.notes[1] != kJ6NoNote) ? 2 : 1;
}

}  // namespace gcca

#endif  // J6_CHORDS_H
