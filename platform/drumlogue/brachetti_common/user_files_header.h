#ifndef BRC_USER_FILES_HEADER_H_
#define BRC_USER_FILES_HEADER_H_
/*
 * Brachetti common library — the header.c side of the player's own files
 * (user_files.h): page 1's slots 2 and 3, File and Action, and Brachetti's
 * presets that load a file.  Plain C: every header.c includes it.
 *
 *   File    1-8: which file Action saves or loads; shows its number and name
 *   Action  "Saved" · "Save?" · "--" (rest) · "Load?" · "Loaded": turned
 *           down to Saved it saves the knobs into the file File shows, up to
 *           Loaded it loads them from it
 *   presets Brachetti only: its families, then one per file (selecting one
 *           loads it).  The family units have none (num_presets 0).
 *
 * -DBRC_NO_USER_FILES builds them out (both slots blank, Brachetti's twelve
 * presets alone): the check tools build so, and compare the sound as before.
 */

#ifndef BRC_NO_USER_FILES

#define BRC_USER_FILES 8                    /* files per unit: <unit>_1 … _8.json */
#define BRC_USER_FILE_PRESETS BRC_USER_FILES   /* Brachetti's, after its families */

/* Action's values, "--" in the middle: a turn down passes Save? before
   Saved, a turn up Load? before Loaded, so one click never saves or loads. */
#define BRC_ACTION_SAVED     0
#define BRC_ACTION_SAVE_ASK  1
#define BRC_ACTION_REST      2
#define BRC_ACTION_LOAD_ASK  3
#define BRC_ACTION_LOADED    4

#define BRC_USER_FILE_PARAMS                                                              \
    {0, BRC_USER_FILES - 1, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"File"}},          \
    {BRC_ACTION_SAVED, BRC_ACTION_LOADED, 0, BRC_ACTION_REST, k_unit_param_type_strings, 0, 0, 0, {"Action"}}

#else

#define BRC_USER_FILES 0
#define BRC_USER_FILE_PRESETS 0
#define BRC_USER_FILE_PARAMS                                         \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},             \
    {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}}

#endif

#endif /* BRC_USER_FILES_HEADER_H_ */
