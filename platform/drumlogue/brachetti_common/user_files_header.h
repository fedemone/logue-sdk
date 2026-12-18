#ifndef BRC_USER_FILES_HEADER_H_
#define BRC_USER_FILES_HEADER_H_
/*
 * Brachetti common library — the header.c side of the player's own files
 * (user_files.h): page 1's slots 2 and 3, File and Action, and where a file
 * is loaded from.  Plain C: every header.c includes it.
 *
 *   File    1-8: which file Action saves into; shows its number and name
 *   Action  "Saved" · "Save?" · "--" (rest): turned down to Saved, it saves
 *           the knobs into the file File shows
 *   loading a family unit: Program, past the instruments (its range is
 *           BRC_NUM_PROGRAMS + BRC_USER_FILES positions; no presets).
 *           Brachetti: the presets after the twelve families
 *           (BRC_USER_FILE_PRESETS), since a file can change the family.
 *           The offset knobs (panel_knobs.h) let the panel show a loaded
 *           file's values at the next draw, with no preset load.
 *
 * -DBRC_NO_USER_FILES builds them out (both slots blank, Program the
 * instruments alone, Brachetti its families alone): the check tools build so,
 * and compare the sound as before.
 */

#ifndef BRC_NO_USER_FILES

#define BRC_USER_FILES 8                    /* files per unit: <unit>_1 … _8.json */
#define BRC_USER_FILE_PRESETS BRC_USER_FILES   /* Brachetti's, after its families */

/* Action's values.  Saved at the bottom: a turn down from "--" passes Save?
   first, so one click never saves. */
#define BRC_ACTION_SAVED     0
#define BRC_ACTION_SAVE_ASK  1
#define BRC_ACTION_REST      2

#define BRC_USER_FILE_PARAMS                                                              \
    {0, BRC_USER_FILES - 1, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"File"}},          \
    {BRC_ACTION_SAVED, BRC_ACTION_REST, 0, BRC_ACTION_REST, k_unit_param_type_strings, 0, 0, 0, {"Action"}}

#else

#define BRC_USER_FILES 0
#define BRC_USER_FILE_PRESETS 0
#define BRC_USER_FILE_PARAMS                                         \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},             \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}}

#endif

#endif /* BRC_USER_FILES_HEADER_H_ */
