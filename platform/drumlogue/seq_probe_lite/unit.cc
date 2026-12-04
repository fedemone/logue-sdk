/**
 * @file unit.cc
 * @brief SeqProbeLite — SeqProbe without bitmap knobs or file access (../seq_probe)
 *
 * Finished, like SeqProbe (../seq_probe/README.md, "Status"): both appeared
 * on the drumlogue, so neither bitmap knobs nor file access keep a unit off
 * its list.
 *
 * Its own file rather than a path to ../seq_probe in config.mk: see header.c.
 */
#define PROBE_LITE 1
#include "../seq_probe/unit.cc"
