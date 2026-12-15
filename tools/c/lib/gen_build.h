/* Construct the movelist pages consumed by the generator's writers. */
#ifndef MVC2TOOLS_GEN_BUILD_H
#define MVC2TOOLS_GEN_BUILD_H

#include "frame_data.h"
#include "gen_page.h"
#include "move_catalog.h"

typedef struct {
    char *display, *measure; /* owned by the caller */
} GenBuildInput;

bool gen_build_is_button(const char *command);
GenBuildInput gen_build_input_for(const char *command, const char *version, bool hyper);
char *gen_build_combine_inputs(const char *command, const StrList *alternatives);
char *gen_build_setup_for(const char *command, bool air, bool hyper, const char *distance, bool high);
bool gen_build_presses_in_move(const char *input);

typedef struct {
    const char *root, *disc;
    const FdI64Map *ref_damage;
    const BounceVec *bounce;
    bool air; /* the reactions are those of an opponent in the air (gen_build_air_outcomes): the on-hit column is then that outcome */
    bool down; /* or those of an opponent lying down (gen_build_down_outcomes) */
} GenBuildOptions;

/* NULL data/catalog/overrides use the character binary, a fresh catalogue, and the tracked override file. */
bool gen_build_page(const GenBuildOptions *options, int64_t character, const FdPlDatCharData *data,
                    const McCatalog *catalog, const PyJson *overrides, GenCharPage *out, char **error);
bool gen_build_refill(const GenBuildOptions *options, const FdPlDatCharData *data, const GenRow *row,
                      GenRow *out, char **error);
/* Fills GenRow.air of the page's rows: the outcome the data gives each move against an opponent in the air, for the
 * check against the measured one (gen_merge_measured). The page is built once more with the air stance's reactions
 * (dm_tbl's third row, any bounce, soft_down_rules) and each row's on-hit column read; a knockdown of air_hit_rules
 * comes from the row's own properties. A row with no reaction name there keeps NULL. */
bool gen_build_air_outcomes(const GenBuildOptions *options, GenCharPage *page, char **error);
/* The same for an opponent lying down (GenRow.down): dm_tbl's fourth row, where nearly every reaction is the hit on
 * a lying fighter (dm_air, named OTG), a snapback stays one (Snap) and a hold stays one (Hold). The rule tables do not
 * apply there. Whether a move reaches a lying body at all is not in the data: only a measurement says. */
bool gen_build_down_outcomes(const GenBuildOptions *options, GenCharPage *page, char **error);
/* The outcome a row built with another stance's reactions (GenBuildOptions.air or .down) names, NULL when it names
 * none; a static string. */
const char *gen_build_stance_outcome(const GenRow *built, bool down);
/* Same outcome rule given an explicit hit reaction tag and property list directly. */
const char *gen_build_stance_outcome_for(const char *hit, const StrList *props, bool down);




#endif
