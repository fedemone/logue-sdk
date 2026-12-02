#pragma once
// Brachetti Kick — the family's constants: every number its code uses that is
// not one preset's own voicing value (those are presets.h's tables).  Look
// here before writing a number into the code; add it here if it is missing.
// The library's constants (sample rate, the contact layer, ...) are in
// ../../brachetti_common/constants.h.

// ── The swept booms' bottom frequencies (Hz) ────────────────────────────────
// Where each kick's boom settles at the end of its sweep (Tune moves it; the
// booms are absolute Hz, so Pitch does not).
constexpr float kKickDrumBaseFreqHz = 55.0f;   // Kick: settles here ...
constexpr float kKickDrumSweepHz    = 35.0f;   // ... from this far above it (90 -> 55 Hz)
constexpr float kKick2BaseFreqHz    = 58.0f;   // Kick2: its fixed boom, which dives only with Dive up
constexpr float kSub808BaseFreqHz   = 45.0f;   // 808Sub: 160 -> 45 Hz
constexpr float kBoomBaseFreqHz     = 35.0f;   // Boom: 125 -> 35 Hz
