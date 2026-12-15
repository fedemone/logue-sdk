#ifndef BRC_USER_FILES_HEADER_H_
#define BRC_USER_FILES_HEADER_H_
/*
 * Brachetti common library — the header.c side of the player's own files
 * (user_files.h): page 1's slots 2 and 3, File and Action, and the unit
 * presets that load a file.  Plain C: every header.c includes it.
 *
 *   File    1-8: which file Action saves; shows the file's number and name
 *   Action  "--" (rest) · "Save?" · "Saved": turning it to Saved saves the
 *           knobs into the file File shows
 *   presets the unit's own presets, then one per file: selecting one loads
 *           it (the drumlogue reads the knobs back after a preset load, so
 *           the panel shows what loaded)
 *
 * -DBRC_NO_USER_FILES builds them out (both slots blank, the preset counts
 * as before): the check tools build so, and compare the sound as before.
 */

#ifndef BRC_NO_USER_FILES

#define BRC_USER_FILES 8                    /* files per unit: <unit>_1 … _8.json */
#define BRC_USER_FILE_PRESETS BRC_USER_FILES
/* A family unit's presets: "--" (loads nothing: a program stores it), then
   the files. */
#define BRC_FAMILY_PRESETS (1 + BRC_USER_FILES)

/* Action's values.  Saved at the bottom: a turn down from "--" passes Save?
   first, so one click never saves. */
#define BRC_ACTION_SAVED 0
#define BRC_ACTION_ASK   1
#define BRC_ACTION_REST  2

#define BRC_USER_FILE_PARAMS                                                              \
    {0, BRC_USER_FILES - 1, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"File"}},          \
    {BRC_ACTION_SAVED, BRC_ACTION_REST, 0, BRC_ACTION_REST, k_unit_param_type_strings, 0, 0, 0, {"Action"}}

#else

#define BRC_USER_FILES 0
#define BRC_USER_FILE_PRESETS 0
#define BRC_FAMILY_PRESETS 0
#define BRC_USER_FILE_PARAMS                                         \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},             \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}}

#endif

#endif /* BRC_USER_FILES_HEADER_H_ */
