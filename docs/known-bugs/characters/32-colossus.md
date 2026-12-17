# Colossus (32)

[5 items kept (4 glitches, 0 unblockables, 0 infinites, 1 quirk), 6 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: Power Tackle absorbing two projectile hits, the landing recovery of an air tackle, Super Dive being a two-hit super, 5HP retracting the upper hurtboxes, j.HK having no hitbox behind him, Giant Swing's long whiff recovery, kick throw get-up, launcher assist and j.MK notes (move properties, none has a code fault); Ruby Heart barrel bug and Rogue Power Drain behaviours (those pages); the "Maximum (corner)" mark, the leap marks and "Super Dive delayed 2+?" in Joo's sheets (the sources say "unsure"); Sakura's Midare Zakura getting full hits on Hyper Armor and Colossus's launcher ignoring Sentinel's and Juggernaut's armour (properties of other characters' moves); Joo's "Giant Swing can apply the limiter even on Hyper-Armor characters" (kept inside 32-G3).

Code of the character: `src/s_pl32.c` (moves), `include/pl32_def.h`. The Super Armor hyper is `sp_armor` (`s_pl32.c:1355-1375`): it sets `armor_flag = ARMOR_ON` and `lw->armor_timer = 600`. The glow and its end are `armor_glow` (`s_pl32.c:262-280`). The armour of his specials (Power Tackle and others) is `lw->sp_armor_flag`, read by `pl32_armor_ck` (`s_pl32.c:348-366`) and ended by `armor_end_ck` (`s_pl32.c:370-379`). The Giant Swing throw is `rush_top` (`s_pl32.c:1888-1910`).

## Glitches

### 32-G1 Giant Swing: the throw-damage boost stays for later throws
- What happens: Joo says mashing during Giant Swing (`236P`) raises a counter, and a normal throw landed while the counter is up keeps the extra damage; "spin to max, walk, throw" repeated adds more forever.
- How: mash Giant Swing for a high level, then land a normal throw.
- Sources: Joo item 84 "AI. Colossus" (line 217; summary, line 507); code-flint.md "Juggernaut power-up glitch" names `s_pl32.c` as one of the files to check.
- Versions in the sources: not stated.
- Cause: not found. The boost is `pl_w->atck_pow = toss_tbl[lw->mash_lv]` (`rush_top`, `s_pl32.c:1905`; the table is 0x20 to 0x30, so at most 1.5 times), and `pl_damage` multiplies by `atck_pow / 32` when it is not 0 (`src/pl_dmg.c:584`). But `pl32_atck_set` and `pl32_sp_atck` both set `atck_pow = 0` at the start of every normal attack and every special (`s_pl32.c:418`, `1651`). A normal throw starts through `pl32_atck_set`, so the value should be cleared before it. The claim does not match this code. A tag or another path that leaves `atck_pow` set (the Juggernaut case in code-flint.md) is the only way the value could stay. Confidence: low.
- In our build: probably no, from the code.
- The mod today: nothing.
- Fix idea: none until seen. If it shows, clear `atck_pow` where the throw ends (`rush_land`).
- Recommendation: **keep**: not reproduced by code reading; a test run of Giant Swing at max, then a kick throw, would settle it, but the claim is from one author.

### 32-G2 Variable Counter: the hitbox vanishes under the counter bug
- What happens: with the counter bug, Colossus's Variable Counter keeps his presence but loses his hurtbox, so the opponent cannot hit him. The only answer is a Variable Assist that puts the opponent behind him, so he turns round and shows again.
- How: Variable Counter under the counter bug (the recipe is not in the workbook; see 0f-G1 for the family).
- Sources: Joo item 85 "AI. Colossus" (line 218; summary, line 507).
- Versions in the sources: not stated.
- Cause: not found. The counter bug is in Joo's "overflow or desync" family (0f-G1); no part of Colossus's Variable Counter code was found that clears `dm_flag` or the hurtbox. Confidence: not found.
- In our build: not reproduced (rounds 3 to 5, 7 round-5 attempts; no recipe): the counter bug the Variable Counter needs (the overflow family of 0f-G1) has no input in any file of `dl/` or `notes/` (joo-system.md lines 11 and 218) and the harness has no token that sets it. Colossus's own Variable Counter (the counter tag out of guard, at three delays after P2's Hadouken is guarded) runs as designed: `dm_flag` is 0 for the tag's 17 invulnerable ticks and -128 again from the tick the partner shows, and a second Hadouken thrown to arrive in or after that window does not hit him; no part of the Variable Counter code clears `dm_flag` or the hurtbox.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: a single claim with no inputs; needs a test run (Variable Counter with the counter bug set up as in 0f-G1) or drop.

### 32-G3 `J.HK > Giant Swing > d.LK HK > SJ > HK` does not apply the limiter
- What happens: "Colossus: J.HK > Giant Swing > d.LK HK > SJ > HK: for some reason does not apply the limiter." Joo adds that Giant Swing can apply the limiter even to Hyper-Armor characters.
- How: the chain as written.
- Sources: Joo `07_System` sheet 7, Mamimi quote (line 308).
- Versions in the sources: not stated.
- Cause: not found. The limiter is the original's assist-limit mark on combo length; this mod replaces the combo rules with PDS, so the question has little weight here. Confidence: not found.
- In our build: unknown (the mod's PDS counts the same chain with its own rules).
- The mod today: PDS (`src/pl_pds.c`) limits repeats of each move; the original limiter is not what ends a combo here.
- Fix idea: none.
- Recommendation: **keep**: an original-limiter oddity that PDS does not use.

### 32-G4 Invisible when frozen and snapbacked during Super Armor
- What happens: with Super Armor on, if Iceman's ground punch throw or Magneto's ground or air punch throw freezes him, a snapback on him while he is stunned turns him invisible. In the open both fighters end up at the far side of the arena. Low attacks and normal throws miss him; command throws still connect. He shows again when he is hit (maybe more than once), jumped over, or moves or attacks.
- How: Colossus in Super Armor, frozen by Iceman or Magneto's punch throw, snapback while stunned.
- Sources: GameFAQs 7603 Kao Megura (lines 6079-6100, credited to Chris MacDonald); code-flint.md "Ice Metal glitch".
- Versions in the sources: not stated.
- Cause: the same as Mecha Zangief's. Super Armor sets `armor_flag = ARMOR_ON` (`s_pl32.c:1366`), and a snapback on a fighter with `armor_flag` takes the armour branch of `pl_damage` (`src/pl_dmg.c:317-327`): it returns a caught fighter to stand or jump (`pl_stand_ret` or `pl_jump_ret`) and then `armor_back_set`. Why that leaves him invisible is in code-flint.md (partly found there); the same branch gives 2f-G1 (Silver Samurai's third Ice element). In round 4's recording the hit landed in the freeze after the hold, not in it: Iceman's throw caught him at tick 101 and froze him at tick 173, the orb hit at tick 267, and the armour took it (`GUARDTRACE armor ... via=flag`, `armor_back_timer` 5, `dm_no` 12) with no `PL_CAUGHT` release. What sets `disp_flag` to 0 14 ticks later was not traced. Confidence: high that the armour branch takes the hit; the release of a held fighter did not occur here; not found for the invisibility.
- In our build: yes (no `BUILD_DATE` block on this path), shown in round 4: Colossus with Super Armor (`cs:9:1:900`, `armor_flag` 1) at the left wall, thrown and frozen by Iceman's 6HP, then a real snapback (Iceman walks up first). At tick 281 his `disp_flag` goes 1 to 0, he is thrown out past the wall (x -1459) and is back at x -1245, standing, from the freeze's end (tick 311) with `disp_flag` 0 to the end of the run (tick 430): only Iceman is on screen. Without the snapback he stays visible. Away from the wall the snapback never arrived (Iceman about 250 to 450 units off) in rounds 3 and 4; with Magneto's throw (round 2) he stayed visible.
- The mod today: nothing.
- Fix idea: from code-flint.md: in the armour branch, return the caught fighter in a clean state (not just the stance), or refuse a snapback on a fighter held by a freeze throw. One change fixes Mecha Zangief, Silver Samurai and Colossus.
- Recommendation: **fix**: an invisible fighter that low attacks and throws miss is a bug, and one change in the shared branch covers all three.

## Unblockables and guard breaks

None documented.

## Infinites and loops

None by Colossus himself (GameFAQs 8167 lists "no"; the wiki has "Nothing on the page").

Pointer: Anakaris's curse infinite with Colossus's anti-air assist is on `04-anakaris.md` (the GameFAQs infinites guide `gf-H-infinites.md`, lines 259-260). Infinites that others do on him are on their pages: Iron Man (`33-iron-man.md`, `Iron Man25`), Iceman (`09-iceman.md`, `Iceman13`), Servbot (`10-tron-bonne.md`, `Servbot12`) and Shuma-Gorath's Psylocke alpha loop (`2d-shuma-gorath.md`, 2d-I3); all are normal-and-air loops that PDS ends by about the 7th repeat.

## Quirks

### 32-Q1 Super Armor Hyper Combo: what it keeps out
- What happens: Super Armor (`QCB+PP`) gives Hyper Armor for about 8 seconds, in the air as well. Hyper Armor users cannot be dizzied or snapbacked. Colossus still gains meter during it, and combo damage scaling does not apply to him. The sources disagree on throws: the wiki says "he can still be grabbed", bahmat says "he cannot be stunned, tripped, launched, thrown, etc.".
- How: `QCB+PP`, then be hit or thrown.
- Sources: SuperCombo wiki Colossus page (line 368); GameFAQs 14001 bahmat (line 288, note lines 154-159); GameFAQs 7603 Kao Megura (lines 5312-5316).
- Versions in the sources: not stated.
- Cause: the glow lasts `armor_timer = 600` frames (10 seconds in the code; the wiki says about 8). The snapback case is the armour branch of `pl_damage` (`src/pl_dmg.c:317-327`). The throw question: `catch_ck` (`src/hit.c:335-349`) has no test of `armor_flag`, so a throw connects on him, as the wiki says; what a connected throw does to an armoured fighter is not in `s_pl32.c` and was not run. Confidence: medium for the throw, high for the timer.
- In our build: yes.
- The mod today: nothing; PDS touches only reactions 0, 1, 2 and 21 and bounces, so it does not change armour.
- Fix idea: none.
- Recommendation: **keep**: a designed hyper; the throw disagreement is a doc question (the code lets him be thrown), the 10 seconds against the wiki's 8 is a doc question.

## Port-only

None documented.

Pointer: whether Spiral's Metamorphose air-LP swap (31-G1) works on Colossus is an open question from code-slate.md (line 168): nobody tested it and Colossus's catch box was not compared with Juggernaut's. It needs the test run named in 31-G1.
