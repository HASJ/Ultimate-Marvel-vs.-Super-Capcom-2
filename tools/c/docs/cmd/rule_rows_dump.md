# rule_rows_dump

Paths in this page are relative to `tools/c`.

- `rule_rows_dump --out DIR [--root DIR]` writes what the tools read of the mod's 17 rule tables (`cancel_rules`, `nml_cancel_rules`, `rbeat_chain_len`, `rbeat_rules`, `chain_off_rules`, `nml_from_rules`, `rbeat_cmd_nmls`, `bounce_rules`, `launch_rules`, `hard_down_rules`, `soft_down_rules`,
  `air_hit_rules`, `ground_hit_rules`, `catch_bounce_rules`, `pds_rules`, `pds_move_opts`, `pds_exempt_installs`) into a folder (`lib/rule_rows.h`):
  one file `NAME.txt` per table (its rows as the compiler sees them: the file with its `#include "rules/NAME.h"` lines spliced in, comments cut, white space collapsed, one row a line, the sentinel included) and one `reader_NAME.txt` per reader that returns rows (`c_data`'s cancel, reverse beat, chain,
  From, bounce and PDS parsers, `rbeat_chain_len` through `c_data_parse_rbeat_default`, `nml_cancels_read_rules`, `hit_audit`'s table items).
  It is the proof of the move of the tables' rows into `src/rules/` (item C1): the dump of the tree before and after must be equal, file by file.
  The suite `rule_rows_dump` (in the fast tier) dumps the repository's tree, checks that each of the 17 tables is found and that a table read through its include is the same as one written in place,
  and with `MVC2_RULE_ROWS_BASELINE=DIR` (a folder from an earlier run of the tool) compares every file with it and names each one that differs;
  it ends with its results, then its run metadata.
  `rule_rows_dump --dups [--root DIR]` is the same-key check (`rule_rows_dups`):
  in a table where the first row that matches decides (`rbeat_rules`, `rbeat_cmd_nmls`, `bounce_rules`, `launch_rules`, `hard_down_rules`, `air_hit_rules`, `ground_hit_rules`, `catch_bounce_rules`, `pds_move_opts`) two rows with the same key leave the second dead,
  and a union merge of two branches' rows keeps both;
  `rbeat_chain_len` is indexed by `pl_type`, so each of its rows must carry its own type in hex at the start of its comment.
  It lists each finding and exits with code 1 when there is one.
  `rbeat_cmd_nmls` rows of one group (Anakaris's j.1K and j.3K) are one move reached twice and are not findings.
  The suite `rule_keys` (fast tier) runs it on the repository's tables (none allowed) and on scratch roots built to hold each kind of finding.
 Akuma's two writes in `kuujin_hard_down` repeated the row of `air_hit_rules` and would have undone a PDS step:
 they are gone since the same day, after the measurement against an airborne dummy read `HKD` for `j236LK` with them and again without them (the function still stops the dive's loop from hitting again).
