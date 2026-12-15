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

// ── Punch up: a harder beater, not a sharper one ────────────────────────────
// Turned up, the kick's Punch hits harder: the beater's thump (the Thump
// layer, the fast pitch-dropping punch around 115 Hz that Thump dials) comes
// in with it, up to kKickPunchThump at the top of the knob; the boom rises
// faster; and once the hit has passed (kKickPunchHoldMs: the thump and the
// boom's first cycle) the boom tightens (τ kKickPunchBodyMs), down to −15 dB
// (brc::Punch).  The onset ramp keeps its voiced length, so the beater's click
// stays as voiced (Click sets it): a shorter ramp let its raw spike through,
// and the kick sounded struck by a stick.
constexpr float kKickPunchThump  = 1.0f;
constexpr float kKickPunchHoldMs = 25.0f;
constexpr float kKickPunchBodyMs = 40.0f;
