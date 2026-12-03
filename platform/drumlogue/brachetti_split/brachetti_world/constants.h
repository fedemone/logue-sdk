#pragma once
// Brachetti World — the family's constants: every number its code uses that
// is not one preset's own voicing value (those are presets.h's tables).  Look
// here before writing a number into the code; add it here if it is missing.
// The library's constants are in ../../brachetti_common/constants.h.

// ── The human touch (brc::HumanTouch), always on ────────────────────────────
// Every strike varies its velocity by up to ±6 % (louder and brighter
// together, as a harder hand is), its level by up to ±0.6 dB and where it
// lands by up to ±0.05 of HitPos's travel (the modal bank's balance; the
// triangular draws make the extremes rare).  Zero-mean, so the presets' trims
// still hold.
constexpr float kTouchVel    = 0.06f;
constexpr float kTouchGainDb = 0.6f;
constexpr float kTouchHit    = 0.05f;
