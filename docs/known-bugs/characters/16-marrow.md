# Marrow (16)

[2 items kept, 16 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Searches of the SRK threads and of the code notes found nothing on Marrow. The 2001 FAQ has no Marrow entry. The wiki page and the ARC combo FAQ (8167) list no infinite for her.

Dropped (16): the Bone-merang lingering before it falls (the strike timer, `shl16_00_strike`, `src/shl16_00.c`); Stinger Bones' constant hurtboxes, Bone Burst's three spine sizes with one hitbox, and the d.HP > Bone Burst weight limit (move properties); the Ricochet Slash assist knock-down; the air throw recovering early; 5HK jumping over lows; 2MK half-launch; j.LK instant overhead; the Towering Spine reset; 18% more damage at low vitality; the triangle jump (wall jump) that refreshes the air count and forbids a second wall jump or an air dash (this is the design: `act_wall_jump`, `src/pl_main.c:1490`, sets `jump_com_cnt = 0`, adds to `jump_dash_cnt`, and `pl_wall_jump_ck`, `src/pl_act.c:547`, refuses a jump when `jump_dash_cnt` is set); the chain of three delayed supers and the tag-in that sends the victim up and down (system items: see the system page); the Hulk Gamma Crush pointer (Hulk's page); the "infinite helpers" sentence (no content).

## Glitches

### 16-G1 Two Bone-merangs at once ("chaos bug")
- What happens: Marrow has two Bone-merangs out at the same time. Joo's combo 10 for Marrow is "Bone-merang > Bone-merang (chaos bug used)" against Shuma-Gorath; his chaos-bug list names Marrow's boomerang, Strider's Ouroboros and Cable's Electrap as moves that can be thrown twice, and says it fails for shuriken, Armed Birdie and Leaf Shield.
- How: Bone-merang, then a second one with the chaos bug (the family of Chaos Dimension and a well-timed tag; Joo gives no recipe). Found in round 3 without the chaos bug: Marrow called as an assist throws her bone; about 50 frames later the same assist button again tags her in as the point, and her own Bone-merang (`236+LP`) throws a second bone while the first still flies, so two bones are out for 15 to 30 frames. A gap of 40 frames cut the assist's move before its bone was thrown. As the point from the start, a second bone is refused while the first flies.
- Sources: joo-skill-combo.md (Marrow combo 10, line 397; chaos-bug list, line 509; pattern 171, line 323); system digest "Chaos bug".
- Versions in the sources: not stated.
- Cause: one flag allows one bone. `bone_ck` refuses the move while `lw->shot_flag` is set (`src/s_pl16.c:130`); `shl16_00_init` sets it (`src/shl16_00.c:113`) and the bone clears it when it leaves the screen, hits the floor or fades (`src/shl16_00.c:139, 159, 227`). The flag lives in `tlocal`, which every tag-in path clears: `pl_change_set` (`src/pl_sub.c:421`, a normal tag), `change_active_tag` (`src/pl_team.c:673`) and `change_counter_tag` (`src/pl_team.c:808`) call `pl_tlocal_init` on the incoming fighter, and nothing in those paths removes the old bone (the bone's `master_w` stays, `shl16_00_main`). So a Marrow who throws a bone, leaves and comes back inside the bone's life (16 frames of flight, up to 60 striking, a fade of 10 or more) has `shot_flag = 0` and may throw a second one. The chaos-bug family of Joo is a probable way to do it faster; no part of the chain is proven. Confidence: high for the `tlocal` reset (seen in a run), low for the chaos bug.
- In our build: yes, shown in round 3 (the tag-in clears the one-bone flag, `shot_flag`). The three tag paths are the same in the Dreamcast build, and the mod's active tag and counter tag add two ways to bring a fighter back quickly.
- The mod today: nothing limits the number of bones; PDS counts each throw as a use of `pl16_sp_bone`, so a second bone's hits get 80% damage and the 4th use in a combo loses properties.
- Fix idea: count the bones, not a flag: put the number of live bones in a variable that survives `pl_tlocal_init` (or clear the live bone in `pl_change_set`, `change_active_tag` and `change_counter_tag` when its master leaves). Touches `src/s_pl16.c`, `src/shl16_00.c`, `include/pl16_def.h`.
- Recommendation: **decide**: two bones is a strong but limited effect (Joo lists it as a combo tool); the user chooses whether it is a bug. It needs one test run (Marrow throws a bone, tags out and in) to confirm the `tlocal` path.

## Unblockables and guard breaks

None documented.

## Infinites and loops

### 16-I1 Chain, then an immediate second jump (Joo pattern 78, Marrow combo 12)
- Loop: Joo: "チェーン＞即２段" (chain > immediate second jump), "develops into an infinite". His cell for the character is read as "Marrow12" with the warning that the columns may be shifted by one (UNSURE).
- Conditions: not stated. Joo's cell for Cable in the same pattern reads "impossible", so it depends on the character.
- Sources: joo-skill-combo.md (pattern 78, line 321).
- What ends it in the original: not stated.
- Against PDS: the repeating part is a chain of normals plus a jump. Each normal repeats once per string (reverse beat, system.md), and each use counts in PDS; the 4th use of a normal in the combo loses its properties and the 7th frees the opponent. The jump and the landing do not clear the count.
- Recommendation: **covered**: no loop can be named from the notes; if one exists on normals, PDS stops it by the 7th pass. Joo's pattern is also the only source, against the wiki and the ARC FAQ that list none.

## Quirks

None documented.

## Port-only

None documented.
