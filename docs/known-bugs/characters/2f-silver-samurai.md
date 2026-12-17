# Silver Samurai (2f)

[10 items kept (3 glitches, 1 unblockable, 3 infinites, 3 quirks), 9 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: the power-up supers' timer, stacking and damage numbers (the code does what the guides say: `elem_k_set`, `src/s_pl2f.c:1658-1721`; repeating the same element keeps the time if it is over half, `0x240` of `0x480`, and a new element refills it); Hyper Armor never snapbacked, never dizzied and kept in the air (the armour rule, see 2f-G1); Ice Hyper Combo freezing a defender who releases guard, and the hop with no collision box (properties of the move); Dashing Slash hitting "with no input" (`sp_dash_move`, `s_pl2f.c:1343-1375`, runs the whole dash by its animation, then `sp_dash_end` slides; a long recovery, not a state left on); standing MK missing Wolverine but hitting as a snapback (different hit row for the snapback); `5HK` hop, `j.HK` instant overhead and `5LP` delay properties; Raimeiken, Cho-Shuriken and Hyakuretsutou hit counts; the `j.HK` instant overhead and `j.HP` knockdown "vortex" (mix-up strategy, not an infinite); the Ruby Heart barrel and Rogue Power Drain behaviours (those pages); the victory walk-in HK (win pose).

The mod's file for him, `docs/balance/marvel/silver-samurai.md`, has one entry: with the lightning element on (Toki-Rai) the reverse beat penalty reads the six-normal chain everywhere (80%, `rbeat_chain_len`, `src/pl_com.c:648`). PDS knows his element as an install (`PDS_INST_SAMURAI_ELEMENT`, `src/pl_pds.c:198`) but `pds_exempt_installs` (`src/pl_pds.c:56`) lists only Hayato's field, so none of his elements exempts his moves from PDS.

## Glitches

### 2f-G1 Invisible when frozen by Iceman or Magneto's throw and snapbacked (Touki Ice x3)
- What happens: with Touki Koori x3 (Hyper Armor), frozen by Iceman's ground P throw or Magneto's ground or air P throw, a snapback while he is stunned makes him invisible; both fighters go to the far side. Low attacks and normal throws miss him, command throws connect. He shows again when attacked, jumped over or when he moves.
- How: Ice element three times; Iceman or Magneto P throw; snapback during the hold.
- Sources: GameFAQs 7603 Kao Megura (lines 6079-6100, credited to Chris MacDonald).
- Versions in the sources: not stated.
- Cause: the same path as the Mecha Zangief "Ice Metal" glitch of code-flint.md. His third Ice element sets `armor_flag = ARMOR_ON` (`elem_k_set`, `src/s_pl2f.c:1695`). In `pl_damage` a snapback hit on any fighter with a non-zero `armor_flag` takes the armour branch (`src/pl_dmg.c:317-327`): a held fighter (`PL_CAUGHT`) is put back to stand or jump while the thrower still holds him, and never reaches `dm_snap`. In round 4's recording the hit did not land in the hold: Iceman's throw caught him at tick 101 and froze him at tick 173, and the snapback orb hit him at tick 267, in the freeze, where the armour took it (`GUARDTRACE armor ... via=flag`, `armor_back_timer` 5) with no `PL_CAUGHT` release. What makes him invisible (the hold's tint effect `pls09_05` or a draw state not restored) is not shown; `disp_flag` went to 0 14 ticks after that hit and no trace of what wrote it was taken. Confidence: high that the armour branch takes the hit; the release of a held fighter did not occur here; not found for the invisibility.
- In our build: yes (same code), shown in round 4: Samurai with the third Ice element (`cs:7:2:2`, `armor_flag` 1) at the left wall, thrown and frozen by Iceman's 6HP, then a real snapback (Iceman walks up first). The orb hits at tick 267; at tick 281 his `disp_flag` goes 1 to 0, he is thrown out past the wall (x -1459), and he is back at x -1245, standing, from the freeze's end (tick 311) with `disp_flag` still 0 to the end of the run (tick 430): only Iceman is on screen. Without the snapback he stays visible all 430 ticks. Round 3's runs never got a real snapback to him (Iceman was about 480 units away); the Magneto throw was not tried again.
- The mod today: nothing. The mod's counter-tag and hold rules do not touch the snapback of a held fighter.
- Fix idea: from code-flint.md: in `pl_damage` do not take the armour branch for a snapback hit on a `PL_CAUGHT` fighter, or restore colour and draw state in that branch. One change fixes Mecha Zangief and Silver Samurai.
- Recommendation: **fix**: a fighter that goes invisible is a real bug; the cause is shared with Zangief (see code-flint.md).

### 2f-G2 Variable Combination while off screen is always Raimeiken (lightning strike)
- What happens: a Variable Combination (team super) with the chosen element does a plain lightning strike when he is off screen.
- How: choose an element, then a Variable Combination with him as the support.
- Sources: GameFAQs 7684 Cybermitsu (lines 296-300, "citing Chris McDonald"); GameFAQs 18126 UltimaZER0 (lines 657-660); wiki.
- Versions in the sources: not stated.
- Cause: the team hyper is chosen from his element when he is the third assist type: `pl2f_sp_unison` and `pl2f_sp_gattai` (`src/s_pl2f.c:2243-2269`) use `unison_sp[2 + elem]`. A fighter that has left the screen has been through `pl_tlocal_init` on his return and the element data is wiped by `pl2f_tlocal_init` (`s_pl2f.c:2193-2199`: `armor_flag`, `atck_pow`, `def_pow` and the whole `tlocal`, so `elem` is 0), so `no = 2 + 0` is `pl2f_sp_raimei`. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none if the user keeps "elements are lost on tag-out"; otherwise keep `elem` outside `tlocal`.
- Recommendation: **keep**: it follows from the rule that an element is lost on a tag; the wiki lists it as a mechanic.

### 2f-G3 Venom bug and shuriken duplication; shuriken loses hits
- What happens: Joo: with the Venom bug only one shuriken comes out and then "a duplication bug occurs for some reason"; the shuriken can be on screen several times (first time only), and loses hits on a clash.
- How: `QCF + P` shuriken under the Venom bug.
- Sources: Joo `01_Combo` sheet 002 (line 311); `03_Skill2` sheets 028 and 029 (lines 233-234, 239); Joo item 59 (line 165); Cybermitsu (GameFAQs 7684, lines 139-151: 6 hits up close, 3 at full screen).
- Versions in the sources: not stated.
- Cause: the shuriken limiter is a counter in his local work: `pl_w->tlocal[TM_SHURIKEN]`, counted down by `pl2f_main` (`src/s_pl2f.c:363`), read by `shuriken_ck` (`:220`) and set to 2 on every tick the shuriken's own work runs (`shl2f_00_main`, `src/shl2f_00.c:43`; `sp_shuriken`, `s_pl2f.c:894-916`, does not write it), so the limiter is one shuriken alive and 2 ticks after it. The Venom bug is the system bug of the 0e page; whether it leaves the counter and the shot works out of step is not traced. Confidence: low.
- In our build: the duplication exists once the shuriken limiter is forced open (round 5, `set:20:p1.lw+4c:4:0:0` every tick from tick 20; Samurai with the ice element at the left wall, P2 held 300 up so nothing hits): his next 236+LP, pressed as soon as the throw's 63 ticks of recovery end, throws a second shuriken at tick 96 while the first is still flying (tick 38 to 116), two on screen for 20 ticks, which the limiter forbids. No natural route in 6 attempts: the limiter is `shuriken_timer`, set to 2 on every tick the shuriken's work runs (`shl2f_00_main`, `src/shl2f_00.c:43`), so it is one shuriken alive and 2 ticks after it, and a second press during the flight comes out as a plain LP (`shuriken_ck`, `src/s_pl2f.c:220`); what opens the counter in play was not found, and the Venom bug it is said to ride on has no recipe (joo-skill-combo.md line 23 "Recipe not given"; 0e-G8, 0e-G9). The "3 hits at full screen" was not seen (6 hits at gap 100 and at the centre gap 427).
- The mod today: nothing.
- Fix idea: none until the Venom bug is understood (see 0e-venom page).
- Recommendation: **decide**: it depends on the Venom bug; settle that first.

## Unblockables and guard breaks

### 2f-U1 Homuraken and Hyper Hyakuretsutou unblockable after the flash
- What happens: Homuraken (Fire mode Raimeiken, `qcf+KK` as Fire) is "unblockable post freeze"; Hyper Hyakuretsutou (THC with the alpha assist) is unblockable at point blank.
- How: a Homuraken used as a DHC or as a team hyper, at a defender who is not already in guard. In our build it works on point (round 4), not as a DHC partner.
- Sources: SuperCombo wiki Silver Samurai page (sections 1 and 3); code-jasper.md "Unblockables from missing proximity guard, and unblockable DHCs".
- Versions in the sources: not stated.
- Cause: the general flash rule of code-jasper.md. `homura_init` and `homura_wait` give the DHC partner `stop_move_flag = 0xff` and `stop_move_timer` (`src/s_pl2f.c:1857-1882`, `team_type == 6`), so the startup frames run inside the flash; the flash freezes the opponent's side (`player_move`, `src/pl_main.c:211-216`), and `hyper_ef_nml_move` then gives every opposing fighter 10 frames of hit stop (`src/hyper_ef.c:84-87`) during which a guard cannot start. The first hit at point blank lands in those frames. Round 3 did not show it: a defender holding back from tick 0 guarded Homuraken on point, Hyper Hyakuretsutou from the Variable Combination, and the DHCs, and the 10 frames of hit stop fell before the first hit. Round 4 did, with a defender who is not yet guarding when the flash starts (see In our build). Nor can fire be carried into a DHC: Samurai's element is wiped when he leaves the point, by a tag and by a DHC (`pl_change_set` runs `pl_tlocal_init` on the fighter who leaves, `src/pl_sub.c:421`), so a DHC into him gives a plain Raimeiken. Confidence: medium for the flash rule (see SYS-U1), shown for Samurai on point in round 4.
- In our build: yes for Homuraken on point and for Hyper Hyakuretsutou from the Variable Combination, shown in round 4 against a defender who is not in guard when the flash starts; not for the DHC. In round 3 all three routes were guarded with only chip, because P2 held back from tick 0. Homuraken (fire element, `cs:7:1:0`, 236+KK at 120 units): the flash (ticks 19 to 64) gives Ryu 10 ticks of hit stop, the first hit lands at tick 73 inside it, and he takes the full 38 hits (200 to 153) whether he presses back at tick 50 or never; holding back from tick 0, 8, 14 or 18 guards (act 18 from tick 11 to 19), from tick 22 on does not. Plain Raimeiken started the same way is first hit at tick 75, after the hit stop, and is guarded, so it is Homuraken's earlier first hit that lands in the window. Hyper Hyakuretsutou (Variable Combination, Ryu point, Samurai's alpha): flash 94 to 139, first hit at tick 145; P2 holding back from tick 100, 120 or 140 is hit in full, from tick 0, 60 or 80 he guards. The fire element does not survive a DHC (`lw+1c` 0 after a DHC and a tag), so Homuraken is unblockable only on point, not as a DHC partner.
- The mod today: nothing: guard protection starts only after a guarded hit, the 8 frames of auto guard are for landings.
- Fix idea: the system fix of code-jasper.md (no 10-frame lock after a flash, or auto guard after it) covers it.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): follows the system rule on flashes, which stays.

## Infinites and loops

### 2f-I1 Standing HP crouch cancel in the corner (`5HP, crouch cancel -> PP dash, 5LK 5HP`) and FAQ Infinite 1 (`HP, Push Down once`)
- Loop: wiki: `5HP, crouch cancel -> PP dash, 5LK 5HP, repeat`; FAQ: `(HP, Push Down once)`; repeating part: `5HP`, crouch, dash, `5LK`, `5HP`.
- Conditions: opponent in the corner; the FAQ does not say corner.
- Sources: SuperCombo wiki Silver Samurai page (sections 1 and 2); FAQ (Will Moose 2001) Silver Samurai Infinite 1; zachd.com (one unnamed video).
- What ends it in the original: nothing stated.
- Against PDS: `5HP` (atck_no `ATCK_STAND_HP`) is used twice a loop and `5LK` once; each is a counted use per victim (`pl_pds_on_hit`, `src/pl_pds.c:362`). `5HP` is free for its first 3 uses, then loses its hit stun in three steps (3/4, 1/2, 1/4) and at the 7th use (the 4th loop) the grounded hit stun ends at once; the loop is a link on grounded hit stun, so the cut hit stun ends it earlier than that. The 22nd use deals 1%. The dash and crouch cancel do not reset the count (only the combo ending does).
- Recommendation: **covered**: PDS cuts the hit stun this loop lives on within about three loops.

### 2f-I2 Lightning-mode air-dash NJ loop on Sentinel (`Silver Samurai08`)
- Loop: Joo `01_Combo` sheet 004 (line 365): `雷モード＞(Ｄ＞ＮＪ＞小Ｐ中Ｐ大Ｐ大Ｋ)＊Ｎ` (lightning mode, then `(air dash, NJ, LP MP HP HK) xN`); repeating part: `LP, MP, HP, HK` per loop.
- Conditions: lightning mode; corner Sentinel; pattern 151.
- Sources: Joo `01_Combo` sheet 004 (line 365).
- What ends it in the original: `xN`, none stated.
- Against PDS: four normals once per loop, each its own counted move: free to the 3rd loop, hit stun cut from the 4th, freed at the 7th (about 28 hits), 1% on the 22nd. Lightning mode chains all normals (see his balance file); that adds the reverse beat penalty of 80% on top. The hyper armor of the Ice mode is not involved.
- Recommendation: **covered**: PDS.

### 2f-I3 Corner loop by Spiral on him (`Spiral01`, `Spiral08`)
- Loop: Joo `01_Combo` sheet 004 (lines 368-369): `｛Ｄ＞小Ｋ中Ｋ大Ｋ＞剣飛ばしＡ＞Ｄ＞小Ｋ中Ｋ大Ｐ＞剣飛ばしＡ＊４＋ザンギエフγ＞剣装備｝＊Ｎ`: air-dash chains, sword throws four times with Zangief gamma, equip sword, xN. On Silver Samurai (`Spiral01` pattern none; `Spiral08` patterns 2, 166, 217, corner).
- Conditions: corner; Zangief gamma assist.
- Sources: Joo `01_Combo` sheet 004.
- What ends it in the original: `xN`.
- Against PDS: belongs to Spiral's page (31). Seen from his side: the victim is a normal fighter; the sword throws are counted uses of Spiral's moves. His Ice x3 hyper armor does not stop PDS (the armor changes hit reactions only; `pl_damage`, `src/pl_dmg.c:317`).
- Recommendation: **covered**: see 31-spiral.md; the same PDS count.

## Quirks

### 2f-Q1 Standing HP can be crouch-cancelled (ground and air)
- What happens: `5HP` has a 12-frame recovery when cancelled by crouching (the second hit of `5HP, 5HP` cannot be); Joo adds that in the air `HP` can be crouch-cancelled against a ground attack, and as he cannot crouch in the air he goes into his fall.
- How: `5HP`, then down.
- Sources: wiki Silver Samurai page (section 1); Joo item 59 (line 165).
- Versions in the sources: not stated.
- Cause: the move's first hit lets the next frame be a crouch only while `!pl_crouch_ck` is false for the lunge (`nml_move_stand_hp`, `src/s_pl2f.c:620-636`: the second hit starts only if the player is not crouching); the cancel itself is in the animation data (`pl2f_stand_p_*` frames in `data/char_2f.c`) and the generic recovery. Confidence: low (the data flag is not identified).
- In our build: yes.
- The mod today: reverse beat and kara cancel do not change it; the loop it feeds is 2f-I1.
- Fix idea: none.
- Recommendation: **keep**: a documented move property; its only danger is the infinite, which PDS ends.

### 2f-Q2 Accidental element power-up on a cross-up
- What happens: when crossed up (or after a super jump overhead), a raimeiken input comes out as the sword power-up, even with the opponent two or three body lengths in front.
- How: opponent super jumps over him; input toward the opponent.
- Sources: SRK thread (#1, #4 zachdms, 2003-02-21 and 2003-05-05); SRK thread (System_1, 2003-02-26: cancelling a special into a super locks facing).
- Versions in the sources: not stated.
- Cause: the command reads left and right by his facing (`pl_dir`), which turns only in neutral states; `com_elem_p`, `com_elem_k` (`s_pl2f.c:81-82`: down, down-back, back + button) and `com_raimei` (`s_pl2f.c:76`: down, down-forward, forward + button) differ only in the horizontal key, so with the facing not yet turned the same stick motion reads as the other move. The opponent's overhead is "in front" until he clears the rear foot (zachdms). `elem_k_init` also does not call `pl_dir_set` (`s_pl2f.c:1634-1644`), unlike `homura_init` (`s_pl2f.c:1862`). Confidence: medium.
- In our build: yes.
- The mod today: nothing.
- Fix idea: call `pl_dir_set` in `elem_k_init`; a system-wide change would be to turn the command's direction with the opponent. Touches every character.
- Recommendation: **keep**: the facing delay is how the game works for everyone.

### 2f-Q3 Cannot be thrown while crouching
- What happens: a crouching Silver Samurai cannot be thrown (the wiki "Odd fact"; Joo's dummy sheet lists `12/1` crouching frames for Zangief's K throw, flagged as a possible typo).
- How: be crouching when thrown.
- Sources: wiki Silver Samurai page (line 445); SRK thread (#6 System_1, 2004-01-24); Joo `05_Dummy` sheet 4 (line 456).
- Versions in the sources: not stated.
- Cause: not found. A throw needs the victim's frame box to have a catch box and the throw box to overlap it (`catch_ck`, `src/hit.c:335-349`). His crouching pose, frame box row 35 (`data/frame_box2f.c:53`, used by `pl2f_crouch_00`), has catch box 7 (`data/hit_2f.c:17`, 16 dots in front, 30 wide, 29 up, 30 high), so the data does not remove it. Whether the box is out of reach of the throw boxes is a test. Confidence: not found.
- In our build: yes, shown in round 1: Ryu's throw (6+HP) on a crouching Silver Samurai (P2 holds down, at the right wall) does not catch him: the input comes out as a normal hit (two small hits of 5), while the same throw on a crouching Ryu catches him (act 31, 16 damage and a bounce).
- The mod today: nothing.
- Fix idea: if confirmed, give crouching rows (35, 89) a catch box like his standing rows (rows 5 and 7 have 24 and 11).
- Recommendation: **decide**: a data check settles it; needs a test run (throw a crouching dummy Silver Samurai from close range).

## Port-only
None documented.
