/**
 * @file header_real.c
 * @brief header.c once more, as the unit means its knobs (brc_real_header)
 *
 * A knob a Program change sets is an offset on the panel (header.c:
 * BRC_INSTRUMENT_KNOB, brachetti_common/panel_knobs.h): the unit's header
 * declares it 0 .. 2·span, its middle the instrument's own value.  Compiled
 * here with BRC_REAL_KNOBS, the same file gives each knob's own range and
 * format, marked BRC_KNOB_OFFSET, as a plain const table (no `.unit_header`
 * section): brc::RingOver reads the real value's range and format there.
 */

#include "unit.h"

#undef __unit_header
#define __unit_header   /* a plain const table here, not this unit's header */
#define BRC_REAL_KNOBS
#define unit_header brc_real_header
#include "header.c"
