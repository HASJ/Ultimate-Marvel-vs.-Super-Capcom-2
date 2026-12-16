# Blackheart (35)

[9 items kept (0 glitches, 2 unblockables and guard breaks, 5 infinites and loops, 2 quirks), 17 dropped as ordinary move properties or untested guesses (an assist hit while the opponent is stunned, then `juggernaut punch, Inferno XX Heart of Darkness`, which GameFAQs 8531 says "leads to infinite possibilities" but gives no repeating part: a combo that ends in a super; the dash cannot be cancelled, the air dash from a backward fall, Judgment Day vanishing on an early cancel, demons vanishing on a hit or an assist, Judgment Day resetting on an assist hit, its random seed, the Heart of Darkness flying screen, the Dark Thunder beam lasting, the sequence the combo counter ignores, S.LK and J.LK priority, the CPU folding to a rush, the Magneto blocking guess, demons giving meter, Storm and Blackheart assists seeking the target, Iceman's block damage and Storm's off-screen position, which belong to other pages), 1 port-only. Sources: see ../sources.md]

No glitch of the "something breaks" kind is documented for him in the Dreamcast or arcade build. The notable things are the dash, the demon loop and the demons' hit stop.

## Glitches

None kept.

## Unblockables and guard breaks

### 35-U1 He cannot block after demons or Heart of Darkness until he air dashes or lands
- What happens: "After superjumping and throwing HP or HK demons he cannot block until he airdashes" (Vegita). After Heart of Darkness "he ends in normal jump state: if you get a flying screen, you cannot block momentarily on recovery; mash to recover faster" (wiki), and the flying screen leaves him "totally vulnerable to quick start-up attacks" (Joseph Christopher).
- How: super jump, throw demons, do not dash; or Heart of Darkness into a flying screen.
- Sources: GameFAQs 24457 Vegita (SonSon Part 2); SuperCombo wiki Blackheart page (Heart of Darkness); GameFAQs 12007 Joseph Christopher.
- Versions in the sources: not stated.
- Cause: the original rule is the air action count: an air attack (the demon throw) spent the jumper's one action, and `jump_guard_ck` refused air guard while it was spent. The mod removed that rule (`jump_guard_ck` returns 1, `src/pl_act.c:1041-1045`; system.md, Guard). What stays is the attack's own recovery: no guard while the throw animation runs (the guard request is made only from a free act, `pl_guard_req_ck`, `src/pl_act.c:960-976`). The "normal jump state" after Heart of Darkness was not read (the hyper's end was not traced). Confidence: high for the demon throw, low for Heart of Darkness.
- In our build: the original no; the recovery of the move itself stays.
- The mod today: covered by the air-guard rule.
- Fix idea: none.
- Recommendation: **covered**.

### 35-U2 Guard break: Blackheart assist, pause, launcher or Inferno into Heart of Darkness
- What happens: a guard break from the assist's pressure, "far from inescapable" (push-block as they come in, or take the hit).
- How: call the Blackheart assist, wait, launch or Inferno, then Heart of Darkness.
- Sources: GameFAQs 10987 Mazroth (guard breaks).
- Versions in the sources: not stated.
- Cause: the air action rule of 35-U1 plus the block stun of the assist; the push-block is the way out in the original.
- In our build: the air half is gone (see 35-U1). A defender in block stun still cannot move.
- The mod today: covered by the air-guard rule; the push-block still exists.
- Fix idea: none.
- Recommendation: **covered**.

## Infinites and loops

### 35-I1 Super jump roundhouse, air dash, roundhouse (Cyclops anti-air assist)
- Loop: "Catch the opponent in the air with a midair roundhouse, sj rh, air dash, ad rh, sj rh, air dash, ad rh ... repeat" (Mazroth); "-sj.roundhouse, Back Dash, sj.roundhouse. Land and Repeat." (Dasrik, who calls it worthless: negligible damage and a lot of meter to the opponent); "super jump up while the opponent is still hit by the AAA, throw a roundhouse, air dash, throw another roundhouse, land and repeat" (ReCharredSigh); Iceman. The midair roundhouse demons make the victim bounce up and down, which is what leaves time for the next hit (Mazroth: "almost looks like a glitch").
- Conditions: Cyclops AAA called first and still connecting; "no real set timing" (Mazroth). No other limit is given.
- Sources: GameFAQs 10322 Iceman, 10987 Mazroth, 14578 ReCharredSigh, 39947 Dasrik; SuperCombo wiki team note (Blackheart-B/Cable-B/Cyclops-B).
- What ends it in the original: nothing; meter and life drain on both sides (the loop gives the victim more meter).
- Against PDS: every sj.roundhouse is a new action (`act_st_set` -> `pl_pds_move_start`, `src/pl_act.c:~1450`), and the demons it throws take their owner's action number when they spawn (`pds_pool_seq`), so each throw is one counted use, keyed by the demon hit row (`pl_pds_on_hit`, `src/pl_pds.c:362-457`). After 3 free uses the hits lose properties and deal 80% of the use before; around the 7th repeat the opponent can tech, and the 22nd deals 1%. The air dash itself is not a hit. Not infinite.
- Recommendation: **covered**: PDS ends it. A test run (this loop against the Ryu dummy with Cyclops) would confirm that the demons' bounce does not skip the counter.

### 35-I2 cr.LK with Cyclops AAA, then sj.HK and backward air dash repeated
- Loop: "cr.LK+Cyclops AAA, cr.LK, sj., sj.HK, Air Dash backwards, sj.HK, land, jump again, sj.HK, Air Dash backwards, sj.HK, repeat ... when you get to about 40 hits while they are still bouncing up, walk up and do cr.HP (his launcher)".
- Conditions: Cyclops AAA start; the victim still bouncing. The guide's own exit is the launcher after about 40 hits.
- Sources: GameFAQs 14433 Gen2000 (credit ph34r my ski11z).
- What ends it in the original: the player.
- Against PDS: as 35-I1; sj.HK is one row counted per use.
- Recommendation: **covered**.

### 35-I3 Demon throws from the air, repeated (HK demons, super jump)
- Loop: "throw down HK demons, air dash, throw them again, land, super jump, throw more HK demons and repeat" (Joseph Christopher, ending with Heart of Darkness while the opponent is trapped); Vegita's "air infinite" (HK demons while the victim is in the air, "you will begin bouncing"); the wiki's "Easy Infinite" (capture demons and air dash).
- Conditions: Cyclops AAA called before the super jump; the victim in the air. Corner not stated.
- Sources: GameFAQs 12007 Joseph Christopher; GameFAQs 24457 Vegita; SuperCombo wiki Blackheart page.
- What ends it in the original: the player (Heart of Darkness).
- Against PDS: as 35-I1; the demons count per throw.
- Recommendation: **covered**.

### 35-I4 "Infinite 1" and "Infinite 2" of the original FAQ
- Loop: Infinite 1 "(j.HK, Air Dash)"; Infinite 2 "(HK XX /\ XX Air Dash, sj.LK, sj.MK, \/)". The FAQ does not say what repeats or when.
- Conditions: none given.
- Sources: FAQ (Will Moose, 2001, lines 263-271); GameFAQs infinite list (search summary only).
- What ends it in the original: not stated.
- Against PDS: j.HK is one counted row, the air dash is not a hit; the other strings are rows of 35-I1. Not infinite under the mod.
- Recommendation: **covered**; the notation cannot be tested as written.

### 35-I5 Ground LK, HK with an air dash and landing, repeated
- Loop: `(in really close) lk, hk, (airdash), (land), lk, hk,` (GameFAQs 8124 GoukenX); `lk, rk jump, airdash \/, lk, rk....` (GameFAQs 8531 Elff_Zero, item 9). Repeating part: the LK, HK, air dash, land.
- Conditions: GoukenX: "Works on everyone, except Kobun/Serverbot and anyone in super armor"; the opponent can button-mash out; better in the corner. Elff_Zero: works better on computer opponents "because they don't hit the buttons to reduce the stun"; in the corner "you don't have to jump".
- Sources: GameFAQs 8124 GoukenX (lines 332-342); GameFAQs 8531 Elff_Zero (lines 352-355); the authors' own play, not stated as tested. Distinct from 35-I4 (the FAQ's j.HK air dash).
- What ends it in the original: the opponent's mash (the stun count), his being a Servbot or in armour.
- Against PDS: LK and HK are one counted use each a pass (the air dash is not a hit). 3 free passes, then the hit stun is cut and the grounded hit stun ends at once, so the opponent is free by about the 7th pass; the stun count also refills when the combo ends. Not run.
- Recommendation: **covered**: PDS ends it.

## Quirks

### 35-Q1 The ground dash moves in teleport steps, with small hurtboxes and no pushing
- What happens: the dash looks invulnerable in some guides (Kao Megura, Lemur-X: "dashes under an opponent"), "vulnerable, he turns to goo" in another (Vegita), and "hit only by low attacks and throws" in a third (Iceman). It passes through projectiles and characters.
- How: f,f (dash) or b,b (back step) on the ground.
- Sources: GameFAQs 7603 Kao Megura, 7329 Lemur-X, 10322 Iceman, 24457 Vegita.
- Versions in the sources: not stated.
- Cause: the dash moves in steps the animation gives: `step_move` (`src/s_pl35.c:788-806`) adds `step_tbl[n]` to `pos.x` at once (240, 32 and 112 dots forward, -205 back) and sets `push_ng_timer = 1` on every step frame, so the body does not push and is not blocked by the other fighter (`src/pl_sub.c:603`). The hurtbox is not zero: the dash start frames use rows 4 to 7 of `frame_box_35` (`data/frame_box35.c`, three body boxes down to two small ones) and the dash itself row 7 (two small boxes, 12 and 11); only the first frame of the dash stop (row 8, `data/char_35.c:552`) has no body box. Every row keeps its catch box (208), so a throw hits him. A shot can pass through because he is not in the old position between steps. So "invulnerable" is false, "hit by throws" is true, "passes through" is true. Confidence: high for the steps and the pushing, medium for how often a shot misses.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none needed; a measurement of the hurtbox widths would settle the guides.
- Recommendation: **keep**.

### 35-Q2 A normal is cancelled by an air dash
- What happens: "his ability to cancel normal attacks with air dashes" (Dasrik); an air dash cancels a normal or command attack, not into another normal, but into specials and hypers (Kao Megura, "air dash PP cancel", which lists him with Anakaris, Iron Man and the eight-way dashers).
- How: a PP (two punches) after an air normal.
- Sources: GameFAQs 39947 Dasrik, 7603 Kao Megura.
- Versions in the sources: not stated.
- Cause: `pl_air_dash_sw_ck` (`src/pl_com.c:260-289`), called from his main (`src/s_pl35.c:120`): with the dash chord down it starts `N_AIR_DASH` if `pl_nml_atck_kara_ok` allows (the attack flags are cleared, 283-284) or the special rules allow it (`sp_ok_ck`). A hit confirm or whiff is not required. Confidence: medium (the gate `pl_nml_atck_kara_ok` was not read).
- In our build: yes (a rule of the air dashers).
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: it is how the loops above work, and it is the character's design.

## Port-only

### 35-P1 His super does no chip damage on the Xbox 360 and PS3 releases
- What happens: "the Xbox 360 and PS3 versions have a variety of glitches involving Blackheart, such as his super sometimes doing no chip damage." No other glitch is listed.
- Sources: SuperCombo wiki Blackheart page.
- In our build: not in our build (Dreamcast and arcade code).
- Recommendation: **port-only**.

Infinites other characters perform with Blackheart as an assist (Sentinel, Doom, Dhalsim's escape) are on those characters' pages.
