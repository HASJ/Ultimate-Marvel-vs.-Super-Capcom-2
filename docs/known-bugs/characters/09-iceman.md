# Iceman (09)

[9 items kept, 12 dropped as ordinary move properties, tables or false claims. Sources: see ../sources.md]

His code is `src/s_pl09.c`, with the ice effects in `src/shl09_0x.c` and the throw's tint in `src/pls09_05.c`. None of these files has a `BUILD_DATE` block, so the arcade and Dreamcast builds are the same. The mod has no balance file for him. Caution: in GameFAQs guide 10322 "Iceman" is the author's name, so none of that guide's lines belong here.

## Glitches

### 09-G1 Ice Metal glitch: a snapback on a frozen armoured fighter makes it invisible
- What happens: after Iceman (or Magneto) throws Metal Zangief, a snapback while he is still in the freeze leaves Metal Zangief invisible until he enters the standing frame a second time, or another Zangief's Spinning Piledriver brings him back. GameFAQs 7603 adds: if both fighters are in the open they move to the far side; low attacks miss the invisible fighter; Colossus and Silver Samurai become visible when hit; Mega Zangief stays invisible ("permanent Hyper Armor"); normal throws fail, command throws work.
- How: the FAQ: "Throw Metal Zangeif with Iceman or Magneto. While they are still in the freeze position hit him with a snapback." 7603: Iceman's ground P throw (Magneto: ground or air P throw), then a snapback while the opponent is stunned. Targets named: Colossus (Super Armor hyper), a Rogue with Hyper Armor stolen, Mega Zangief, Silver Samurai (Touki Koori x3). A 2021 video (Jmcrofts, via EventHubs) shows the same.
- Sources: FAQ (Will Moose 2001, "Ice Metal Glitch"); GameFAQs 7603 (Kao Megura, credited to Chris MacDonald); EventHubs video report 2021-04-01; `code-flint.md` section "Ice Metal glitch". Joo's cancel sheet line 226 "snapback: a bug against armour types" may be the same.
- Versions in the sources: not stated.
- Cause: found in part. In `pl_damage` a hit on any fighter with `armor_flag` takes the armour branch and never reaches the snapback reaction: `src/pl_dmg.c:317-322` (`if( dm_w->routine_1 == PL_CAUGHT ){ ... pl_stand_ret( dm_w ) ; } goto armor ;`), then `armor_back_set` and `dm_hitmark_set` (`pl_dmg.c:323-327`). Reached on a held fighter, that would release it to stand while Iceman's catch (his `catch_w`, `pl09_catch`, `src/s_pl09.c:1538-1546`) and the tint effect still point at him. But a held fighter cannot be hit: Iceman's throw leaves `catch_type` 0, and `pl_move_fight` sets `dm_flag` to 0 for a `PL_CAUGHT` fighter with `catch_type` 0 on every frame (`src/pl_main.c:394`), so no snapback reaches `pl_damage` during the hold. Colossus's Super Armor hyper reaches the branch too: `pl32_armor_ck` answers a hit (and `armor_guard` returns first, `src/pl_dmg.c:231-235`) only while the armour of his armoured special move is on (`sp_armor_flag`, `src/s_pl32.c:346-352`); the hyper's armour is `armor_flag` (`s_pl32.c:1366`), which takes the armour branch. Round 4 shows it on 32-G4 (`GUARDTRACE armor ... via=flag`). The tint effect `pls09_05_tint` (`src/pls09_05.c:46-95`) ends without restoring the colour when the victim has `dm_elem` (`pls09_05.c:78-79`), and it writes colour 7 every frame while the victim is in `PL_DAMAGE` or `PL_CAUGHT` (`pls09_05.c:80-81`); colour 7 reads palette lines of the character's own table (`pl_color_set`, `src/pl_char.c:~300`), but an armoured Zangief draws from an effect palette (`get_pl_col_adrs`, `pl_char.c:173-175`). A mismatch there would explain an invisible body. Not proven. Confidence: medium for the path, low for the cause of the invisibility.
- In our build: yes, shown in round 5 with Mecha Zangief (`cs:8:1`, `armor_flag` 128) at the left wall (`pos:-1245:-1175`): Iceman's 6HP throw (tick 101), the freeze (tick 173), then Iceman walks up and does a real snapback; the orb hits the frozen Zangief at tick 267 and the armour takes it (`dm_no` 12), at tick 281 `disp_flag` goes 1 to 0, he is thrown out to x -1460 and is back at the wall from tick 311, not drawn to the end of the run (tick 430). The control without the snapback leaves him visible. It shows at either wall and in the open, as long as the snapback lands inside the freeze (it ends at tick 252): at the right wall with the same ticks; at mid-screen the throw flings him 470 away, so Iceman walks 52 to 58 ticks (the 27-tick walk never reaches him) and the sprite flickers back for 2 ticks before it is gone (`disp_flag` 0 to the end); an orb landing after the freeze (a 64-tick walk or more) is taken by the armour with no effect. It also shows with the snapback started by an event (`p2on:hit1`) and for Silver Samurai (`cs:7:2:2`; a 52-tick walk misses him, he is thrown a different distance). The game's computer as Iceman never throws him in 7 runs. Shown before in round 4 for Colossus (32-G4) and Silver Samurai (2f-G1). The hold itself stays out of a snapback's reach (`dm_flag` 0), and a catch that leaves `catch_type` nonzero (Venom's web, 01-G1) lets the armour branch release a held fighter, but its invisibility ends with the web. The code is the same in both builds; the mod changes neither the snapback nor the armour branch.
- The mod today: nothing. The mod's rule that a throw cannot be counter-tagged out of does not touch it.
- Fix idea: in `pl_damage` do not take the armour branch for a snapback hit on a `PL_CAUGHT` fighter, or restore the colour (`pl_color_set( dm_w, 1 )`) and the display flags in that branch; make `pls09_05_tint` restore the colour when it ends on `dm_elem`. Touches every armoured fighter hit by a snapback.
- Recommendation: **fix**: a real invisible-fighter bug that needs one test run (Iceman P throw on Metal Zangief, snapback, log `disp_flag`, `alpha`, palette `trans_flag`) to pick the right half of the fix. It is also on Magneto's page.

### 09-G2 Arctic Attack under the "Venom bug": endless ice
- What happens: Joo: the huge, effectively endless amount of ice of Arctic Attack under the Venom bug has an unknown cause; "some counter has overrun"; and Iceman is "a character with something fundamentally different in his construction ... among the top for how weirdly he glitches with the Venom bug, abnormal program".
- How: Joo's "Venom bug" is a family of bugs; the workbook gives no recipe.
- Sources: Joo's Unabridged MvC2 Data, system sheet section J items 19 and 21.
- Versions in the sources: not stated.
- Cause: the end state is found, its trigger is not. In `arctic_keep` the mash is bounded: `timer1` starts at 30 (`src/s_pl09.c:1136`) and a press adds one frame only while `timer1 >= 0` (`s_pl09.c:1192-1195`), and the move ends only when `--timer0 <= 0` (`s_pl09.c:1196`). Both counters are `Sint16` (`include/pl_work.h:57-58`), so a `timer0` that is large (30000, about 8 minutes) or negative (-32768 wraps to 32767 at the next decrement) keeps the move going for that many frames, and the ice falls to the end of the pass: shown in round 5 with a forced write. What gives `timer0` such a value (the "Venom bug") was not found; the presses alone cannot. Confidence: not found for the trigger.
- In our build: the endless ice exists once `timer0` is forced (round 5, `set:80:p1.timer0:30000:1` once, while Arctic Attack is in its keep state; -32768 wraps to 32767 at the next decrement): act 29 with the ice falling to the end of the pass (900 ticks), the combo count at 67 and P2 down to vitality 1; `arctic_keep` ends only when `--timer0 <= 0`. No natural route in 6 attempts: `arctic_init` sets `timer0` 104 and `timer1` 30 (both 16-bit) at every cast, and the move ran 213 to 215 ticks plain, 237 to 254 mashed or with the work pool emptied (`fillworks:0`: the ice is never made), the same in the air and after a DHC from Venom's web or his cocoon state (0e-G8); a `timer1` write buys nothing. Which game state gives `timer0` such a value (the "Venom bug") was not found.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: close it with the Venom/B.B. Hood items (`code-garnet.md`, "B.B. Hood and Venom glitch") unless one test shows the endless ice without them.

## Unblockables and guard breaks

None documented. (His assist beam is blocked normally. A guide says the opponent "cannot block" it after the caller jumps to the other side. That is the ordinary side switch of an assist: the beam keeps its side and the defender holds the wrong way. Dropped.)

## Infinites and loops

### 09-I1 Joo's "Iceman13": air dash, LK HP, SJGC, xN (corner Colossus)
- Loop: `（Ｄ＞小Ｋ大Ｐ＞ＳＪＧＣ）＊Ｎ`; repeating part: air dash, LK, HP, super jump cancel.
- Conditions: corner Colossus; pattern 188 (SJGC into an air dash).
- Sources: Joo's loop table.
- What ends it in the original: nothing stated.
- Against PDS: j.LK and j.HP each get one use a pass and repeat; hit stun is cut from the 4th pass, and the 7th frees the opponent.
- Recommendation: **covered**.

### 09-I2 Suki-cancel dash-in s.HP
- Loop: SRK (System_1): "Iceman's [dash in string, s.HP xx Suki Cancel], repeat"; also named by tech_master (2006-12-21) as "iceman's dashing infinite". Repeating part: dash in, s.HP, suki cancel.
- Conditions: needs the suki state (a blockable thing on screen while he is not in block stun); "almost completely impractical in real matches" (System_1).
- Sources: SRK thread on Suki cancel (srk-1); SRK thread 2006 (srk-2).
- What ends it in the original: the opponent's distance; nothing else.
- Against PDS: s.HP is one move used again, so the 4th s.HP cuts hit stun and the 7th frees the opponent.
- Recommendation: **covered**.

Loops of other characters that name Iceman as the target (their pages hold the details): Dhalsim, FAQ "Infinite 2" `(Dash+LP, Down+MK)`, "Only works on Venom and Iceman"; Magneto's flight-cancel repeat (GameFAQs 7346, written against Iceman players). No other infinite of his own: the wiki, the afroshouji guide and the FAQ list none.

## Quirks

### 09-Q1 Iceman takes no chip damage from anything that carries HIT_SHOT
- What happens: he takes no damage while blocking energy attacks. The wiki says "any energy based attacks"; GameFAQs 7603 shows the list is longer: Blackheart's hypers, Bulleta's, Cable's Viper Beam and Hyper Viper, Doom's beams, Gouki's Hadou moves, Hayato's, Hulk's Gamma Slam and all his hypers except the hand hit of Gamma Quake, Juggernaut's Earthquake Punch except the hand hit, Sonson's hypers. Doom's Molecular Shield does hurt him.
- How: block the move. The guides build keep-away plans on it.
- Sources: SuperCombo wiki (Iceman); GameFAQs 7603 (Kao Megura), 7608, 7757, 7482, 8306, 7359; GameSpot summary (a collection patch note: "seem to have been fixed", unread).
- Versions in the sources: not stated; the GameSpot line is about the 2024 collection.
- Cause: `guard_ef_set`, `src/pl_dmg.c:1311`: `if( dm_w->pl_type == PL_ICEMAN && ( at_w->atck_flag & HIT_SHOT ) ) return ;` before the chip is worked out. The rule is the work's `HIT_SHOT` flag, set by 137 effect files, not "beams": any shot or hyper effect that carries the flag. Doom's shield (`src/shl0f_05.c`) has no `HIT_SHOT`, which is why it chips him; Captain America's shield (`shl0b_00.c:1148`) carries `HIT_OBJ` and chips. Confidence: high.
- In our build: yes.
- The mod today: nothing (the mod's guard rules are about guard direction and stun, not chip).
- Fix idea: if wanted, limit the test to hits with `ATR_CHIP` shots or to non-hyper effects; one line in `guard_ef_set`.
- Recommendation: **keep** (the user, 2026-12-16).

### 09-Q2 Crouching LP also hits behind him
- What happens: the wiki: "The hitbox behind Iceman is due to programmer error, but it's a really nice thing to have! ... 2LP will hit on either side of you ... fantastic anti-crossup tool that will even autocorrect when chaining out of it".
- How: crouching LP against a cross-up.
- Sources: SuperCombo wiki (Iceman, Ground Normals).
- Versions in the sources: not stated.
- Cause: the frame row of his crouching LP's active frame names a second attack box behind him: `data/char_09.c:441` (frame 3 uses frame box 21), `data/frame_box09.c:21` (`atck` 27 in front, `atck2` 61), and box 61 of `data/hit_09.c:71` is `x = 44, w = 27, y = -69, h = 15`, a positive x, which is behind him (x is negative toward the way he faces). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: set `atck2` of row 21 to 0 (or the box's x negative); one data change.
- Recommendation: **keep**: a documented anti-cross-up tool that costs nothing; it is a data slip, but a valued one.

### 09-Q3 Ice Beam cancelled into Arctic Attack
- What happens: the beam can be cancelled into the hyper before it leaves his hands; one guide says it "will levitate Iceman a little higher" and more ice connects, the wiki says a kara cancel "will freeze you in place as you do the super", and Joo lists it under the trajectory-changing air moves.
- How: air combo, `qcf + P`, then at once `qcf + PP`.
- Sources: GameFAQs 12007 (Joseph Christopher); SuperCombo wiki (Iceman, Ice Beam); Joo sheet 030.
- Versions in the sources: not stated.
- Cause: the hyper's air start divides the carried speed by 8 (`arctic_init`, `src/s_pl09.c:1130-1133`), so he keeps almost no momentum and hangs. Confidence: medium.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a technique.

### 09-Q4 A missed air Arctic Attack leaves him floating
- What happens: "you will not touch the ground, meaning you are immune to low attacks" (GameFAQs 7608); Joo: able to land when the move ends.
- How: Arctic Attack in the air, miss.
- Sources: GameFAQs 7608 (Beta); Joo system sheet J item 20.
- Versions in the sources: not stated.
- Cause: `arctic_fall` stops him at the floor and `arctic_end` returns with `pl_jump_ret` in the air (`src/s_pl09.c:1093-1106`, `1209-1217`). Confidence: medium.
- In our build: yes.
- The mod today: the mod's air guard rules do not change this.
- Fix idea: none.
- Recommendation: **keep**.

### 09-Q5 Double ice from two P throws
- What happens: Joo: P-throw, jump-in LP, P-throw puts ice twice; the window is under one frame.
- How: as written.
- Sources: Joo system sheet J item 23.
- Versions in the sources: not stated.
- Cause: not found. Each ground P throw creates one tint effect (`pls09_05_set`, `src/s_pl09.c:1488`, `1528`), which lives until the victim is out of `PL_DAMAGE`/`PL_CAUGHT` (`pls09_05.c:80-90`); a second throw in the window would add a second effect on the same victim. Confidence: low.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: cosmetic as far as the sources say.

## Port-only

- Iceman's Arctic Attack "less damage when mashed" and the end of his chip immunity in the 2024 collection are claimed by search summaries of the SuperCombo Versions page and a GameSpot review; neither was read in full. Not researched further.
