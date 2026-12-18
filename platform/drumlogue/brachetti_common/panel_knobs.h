/*
 * Brachetti common library — the header.c side of the OFFSET KNOBS (the
 * unit side is brc::RingOver, ring_over.h).  Plain C: every header.c
 * includes it.
 *
 * Why.  The drumlogue keeps its own copy of a synth unit's 24 knob numbers
 * and overwrites it from the unit only after a preset or program load: never
 * on entering a page, never after a Program turn (found on hardware, BrcBar
 * and Brachetti; NeonLabirinto, an effect unit, is read on every page).  A
 * Program turn loads the new instrument's own values into the unit, and the
 * panel kept showing the old numbers.  But the drumlogue asks the unit for a
 * "strings" knob's text each time it draws it, passing its own number
 * (Partls, whose text comes from the live instrument, was right after every
 * Program turn).
 *
 * So a knob that a Program change sets is declared on the panel as an
 * offset: a strings knob running 0 .. 2·span (span = max − min), its middle
 * the instrument's own value.  Its text is the real value, the instrument's
 * own plus the offset, clamped to the knob's range and formatted as the knob
 * itself is (a number as the drumlogue would show it, or the unit's own
 * text); once moved, the signed move follows it, "1400+200" (offset_text.h:
 * the number alone cannot say it, the same number giving another value on
 * another instrument).  After a Program turn the panel's numbers are still right: they say
 * how far each knob was moved, and every text shows the new instrument's
 * real value at the next draw.  A strings knob never has a negative range
 * (the drumlogue passes its value unsigned, 16 bits: −1 arrives as 65535,
 * found on hardware), hence 0 .. 2·span and not −span .. span.
 *
 *   BRC_INSTRUMENT_KNOB(min, max, center, init, type, frac, frac_mode, name)
 *
 * takes the knob as the unit means it — the row header.c had before — and
 * makes, by how header.c is compiled:
 *
 *   header.c itself (the unit's header)   the offset row: 0 .. 2·span,
 *                                         strings, centre and default span
 *   with BRC_REAL_KNOBS (header_real.c,   the knob's own row, marked
 *     Brachetti's family_headers.c)         BRC_KNOB_OFFSET: RingOver reads
 *                                           the range and format there
 *   with BRC_ABSOLUTE_KNOBS (the check    the knob's own row in both, not
 *     tools that compare sound)             marked: the panel as before, no
 *                                           offsets
 *
 * The knobs a Program change leaves (Program, Pitch, Tone, Cutoff, Resnc,
 * File, Action, and slot 10 where a family's knob there is no instrument
 * setting: Slap, Crack, Tang, VelThmp, Kernel's VlMllRes) stay plain rows.
 * offset_knobs_check.sh fails a unit where the offset knobs and the knobs a
 * Program change sets differ.
 *
 * The macro is defined outside the include guard on purpose: header_real.c
 * and family_headers.c include header.c again with BRC_REAL_KNOBS set, and
 * this file then redefines it.
 */
#ifndef BRC_PANEL_KNOBS_H_
#define BRC_PANEL_KNOBS_H_

/* unit_param_t.reserved, in the real table: this knob is an offset on the
   panel. */
#define BRC_KNOB_OFFSET 1

#endif /* BRC_PANEL_KNOBS_H_ */

#undef BRC_INSTRUMENT_KNOB
#if defined(BRC_ABSOLUTE_KNOBS)
#define BRC_INSTRUMENT_KNOB(mn, mx, ctr, init, type, frac, frac_mode, name) \
    {mn, mx, ctr, init, type, frac, frac_mode, 0, {name}}
#elif defined(BRC_REAL_KNOBS)
#define BRC_INSTRUMENT_KNOB(mn, mx, ctr, init, type, frac, frac_mode, name) \
    {mn, mx, ctr, init, type, frac, frac_mode, BRC_KNOB_OFFSET, {name}}
#else
#define BRC_INSTRUMENT_KNOB(mn, mx, ctr, init, type, frac, frac_mode, name) \
    {0, 2 * ((mx) - (mn)), (mx) - (mn), (mx) - (mn), k_unit_param_type_strings, 0, 0, 0, {name}}
#endif
