# Strider Hiryu (05)

[6 items kept, 26 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Pointer: the Venom web into Strider's Ragnarok (the opponent can move during the grab, FAQ and SRK thread 4921) is written on Venom's page, `0e-venom.md`. Strider's side of it is found there.

## Glitches

### 05-G1 Warp: the vanish time depends on a counter; the reappear height can be very high
- What happens: Joo's note on Strider's 214K Warp: "the time between vanishing and appearing is not fixed but depends on a counter; when it bugs, the time changes", and a "position bug" can send him very high.
- How: not stated.
- Sources: Joo's workbook (joo-system.md, item 53 for T. Sakura and Strider).
- Versions in the sources: not stated.
- Cause: not found, and not what our code does. The mod's Warp holds fixed frames: the vanish is `timer0 = 20` (`warp_init`, `src/s_pl05.c:1629-1642`), the reappear pose `WARP_IN_FRAMES` 3, the landing `WARP_LAND_FRAMES` 5 (`:1610-1612`), and the height is set once, from the ground (`warp_out`, `:1644-1658`: `pos.y` plus 128 or 32 dots). Nothing there reads a counter. The original's version of the code is not in our tree to compare. Confidence: not found.
- In our build: not reproduced in code.
- The mod today: the Warp is rewritten with fixed frames; the homing Warp (`hwarp_home_set`, `:1698-1717`) clamps x to the stage and y under the top.
- Fix idea: none.
- Recommendation: **covered** by the rewrite, as far as the code shows. No test is needed unless Joo's claim is meant to be checked on the original build.

## Unblockables and guard breaks

### 05-U1 Eagle guard break on the fighter that pops in
- What happens: after a point fighter is beaten, the next one drops in and the called Eagle (Formation A, the bird) hits at once; the guides say it "will guard break" and the opponent lands in a well-timed launcher. The corner version is a bird called early so that it hits just as the opponent leaves block, with Captain Commando, Psylocke or Cyclops as the assist.
- How: call the bird so that it arrives as the new fighter appears, then launch (Typhoon into Hail in one guide).
- Sources: GameFAQs 22349 Jeff Chan (Atom Edge); 22636 Heat Clarense; SRK guard-break thread, post 7 by System_1 (`srk-2.md`: "it has to be timed so that it hits RIGHT as the new character is popping in").
- Versions in the sources: not stated.
- Cause: the incoming fighter has no guard on the first frames of its entry in the original (the family of the "incoming unblockable"). The corner variant is a timed meaty on the frame guard stun ends; it needs no missing guard state. Confidence: medium for the entry, not found for the corner variant.
- In our build: the entry case is likely gone. The mod's rule `pl_entry_land_ck` (`src/pl_main.c`) gives the incoming fighter 8 frames of auto guard on its landing frame, and the air entries "may block" (system.md, "No unblockable incoming setups" and the entry section). The fighter's air guard is also free of the one-guard limit (`jump_guard_ck`).
- The mod today: as above.
- Fix idea: none for the entry. Test the bird at the frame a new fighter appears (see the final test list) if it is to be sure.
- Recommendation: **covered**.

### 05-U2 Unconfirmed: c.HK after the flying screen, and the orb walk-under
- What happens: SRK posts claim two unblockables: Strider's c.HK as the opponent wakes up after a flying screen ("they get up late into it", "it will trip if you wake up after the blade spins around"), and one more heard of: activate the Ouroboros orbs and walk forward under the opponent.
- How: as written; neither is described in steps.
- Sources: SRK thread 22621 (posts 24 to 30, 2008-01, "unreliable", it did not work without the flying screen); SRK thread 39681 (post 1 by System_1, 2008-04-10, "no answer").
- Versions in the sources: not stated.
- Cause: not found. The first reads as a low meaty on the wake-up frames, which is an ordinary timing, not a missing guard. The second would be a cross: the orbs' shots take the side of the orb (`shl05_01`), so a walk under the opponent could make the shots arrive from the other side, but no trace shows an unblockable. Confidence: not found.
- In our build: not reproduced (rounds 1 to 6): claim 1: Strider does have a blow-away of his own, the air combo after a super jump ending in j.HP or j.HK (`AERIAL_FINISH`, rows 0e and 11 of `data/hit_dt05.c`; `dm_air_combo_ck`, `src/pl_dmg.c:2163`): four hits and `dm_no` 2, P2 flung across the stage with `fly_screen_flag` 1 and up at about tick 155. A c.HK on his wake-up is guarded: P2 is in get-up (`act_st` 17, `dm_flag` 0) to tick 154 and free at 155; a c.HK pressed up to 68 ticks after the last air hit whiffs in the get-up, from 69 on he is in `N_GUARD` on his first free tick, because the game puts him in guard as soon as an attack is on (`em_atck_out_ck`, `src/pl_act.c:1083`, before the box is active). It hits only a P2 holding back standing against a low (a crouch guard guards it) and a P2 hit before he wakes (the corner juggle), so it is an ordinary meaty; with `guard_ng_timer` forced it hits. Round 6 (632 passes: the c.HK's timing, a late back press, j.HP as the finisher, the corner, the CPU as P2, Zangief as the victim) found no hit. Claim 2 (the orb walk-under): no orb shot reached P2 in any run (the CPU as Strider, the CPU as the jumping victim, P2 forced behind him; round 6 did not run it); every hit is a guard of Strider's own punch, one of them under the mod's cross-up guard protection.
- The mod today: the guard protection rule (`guard_prot_ck`, `src/pl_dmg.c`) guards every hit from every side for the hit stop of a first overhead, low or cross-up; it does not reach a shot that starts the string from behind.
- Fix idea: none until shown.
- Recommendation: **decide**: two unconfirmed claims. A run is needed only if they matter (see the final test list).

## Infinites and loops

### 05-I1 The Strider and Doom trap (Ouroboros, Doom assist, Warp, repeat)
- Loop: a blocked ground chain, a tiger or panther (Formation A), cancel into Ouroboros, the orbs fire, call Doom, Warp to the other side, then the chain again. The guides write it as "D.S.Jab, S.Short, S.Strong, Tiger xx Ouroboros, call Doom, teleport to the other side, repeat OVER and OVER". Repeating part: the blocked chain, the animal, Ouroboros and the Warp.
- Conditions: the opponent is grounded and blocking; Doom is called with Strider next to the opponent and the Warp comes at once. Strong against Cable, Magneto, Sentinel, Blackheart, Cyclops, Iron Man and War Machine; poor against Storm, Doom, Captain Commando, Psylocke and Spiral. Each Ouroboros costs a gauge level.
- Sources: GameFAQs 22349 Atom Edge, 14578 ReCharredSigh, 22636 Fireboy and 22102 Cable guide (Heat Clarense), 57829 Hayato FAQ; SRK thread of 2002-10 (srk-2.md, post 7); SuperCombo wiki ("Trap lockdown", the competitive team notes); Low Tier tournament rules ban Strider.
- What ends it in the original: "no more than two rotations" in the guides' own advice; the opponent can pushblock before the Warp ("you'll only push Strider away, and Doom into you"), call a Variable Counter or an assist (an assist cannot be called in continuous block stun), or hit Strider with an armoured super (Sentinel's HSF broke it). A wrong ring, a wrong Doom call or the wrong orbs make it fail.
- Against PDS: not touched. PDS counts hits that were not guarded (`pl_pds_on_hit`, `src/pl_pds.c:358-362`, called from `src/pl_dmg.c:281` only for a hit), and the trap is a block lock; no hit lands in it. Pushblock is unchanged (system.md), so that escape stays, and the mod adds two: the Red Pushblock (LP+HP and a kick for a gauge level, pushes every opposing fighter on screen, Doom included, twice as far) and the PBGC frames (the first move after a pushblock that cut a guard stun short is invincible for 6 frames).
- Recommendation: **keep** (the user, 2026-12-16).

### 05-I2 Jump-in infinite on Sentinel (j.LK, j.MK, j.HP, j.HK, land, repeat)
- Loop: against Sentinel only, start right next to him: j.LK, j.MK, a short pause, j.HP, a pause, j.HK just before landing, then jump again and repeat. The 8167 guide writes it as "Jump LK > LK > HP > HK, jump, repeat" and says the stun of a low hit lets Strider jump again. Repeating part: the whole string.
- Conditions: Sentinel only (he is large); start close; the last hit lands on his shins just before the landing.
- Sources: GameFAQs 22349 Atom Edge, 22636 Fireboy, 10987 Mazroth ("one of the easier infinites"), 8167 afroshouji (combo o1), 10322 Iceman (Magneto, Strider and Storm on Sentinel); SRK post 7 by Crono_Mashitoka, 2003-03-12 (`srk-4.md`); the zachd.com list ("Strider 1 plus 1 sentinel-only").
- What ends it in the original: nothing stated ("repeat for as long as you'd like").
- Against PDS: covered. Every air normal is a counted use on the victim; from the 4th use of a normal its hit stun is cut, so Strider cannot jump again in the stun (the loop depends on that stun), and the 22nd use of any frees Sentinel. The same string is also held down by reverse beat (each normal once a string) and by the one-time use of each air action, but the count is the reason.
- Recommendation: **covered**.

### 05-I3 The launcher repeated inside Ouroboros, and the repeated assist launch
- Loop: while Ouroboros's orbs hold the opponent, c.HP (the launcher) again and again; and, after the point fighter is gone, the same launch on the assist before it lands, until it dies ("the cheezy defenseless assist kill").
- Conditions: the opponent is caught in Ouroboros (for about the 240 frames of the orbs, `shl05_00_init`, `src/shl05_00.c`), or an assist is left alone on the screen.
- Sources: GameFAQs 22349 Atom Edge ("the launcher over and over", "remove a little more than half the life bar"; the assist kill noted as tournament-allowed).
- What ends it in the original: the orbs' duration; "until the assist character is dead".
- Against PDS: covered for both. The launcher is a counted move; PDS keeps its tables for every work, assists included (`pl_pds_combo_reset`, `src/pl_pds.c:314-331`, `work_no < 6`), so the third repeat starts to lose its properties and the 22nd frees the target. The assist case is a system question (a defenseless assist) and belongs on the system page.
- Recommendation: **covered**.

## Quirks

None documented.

## Port-only

None documented.

## Dropped (for the record)

Ordinary move properties: the Ragnarok grab that always attacks and returns the opponent after a delay (Joo's note); Ouroboros orbs as separate options and the 4(charge)6P option that changes; the Formation B robot that stays until a tag or a throw, and the Formation C bomb that cannot be shot down (the robot's flag lives in `tlocal`, which a tag-in clears); the wall cling that comes out of a mis-input and the "b-f twice" release; the close slide that stays in its roll (the push box stops it); body splash that freezes in the air; Excalibur's versions and OTG setups; the Atom Edge rules list (triangle jump, wall-cling fall, no hyper during Ouroboros); the 125% damage factor; the flight rule; the bomb that hits above Cable's beam; the Hyper Sentinel Force drone lag; the pushblock that lets a fighter leave the rings; cross-up j.HP; Joo's "cannot SJ cancel from MP/MK/HP/HK" and "d.HK is not shortenable"; the PS2 version note. Claims with no trigger: the bomb that makes the opponent super jump with Strider (SRK thread 16604, two posts, no steps), the "glitched standing LP" that whiffs at half screen (the switch-glitch opener, a system item). System items: the chaos bug with two Ouroboros projectiles at once; "CCC" crazy chains, a general remark; Joo's held-back "Hiryu infinite" with no notation and the zachd.com video list. Items whose performer is another character: Sonson's POW cancelled into Ouroboros (camera rises, the opponents vanish; arcade only), Strider's Wall Cling with Morrigan's Astral Vision (a UMvC3 report, see Morrigan's page), the Juggernaut glitch with Strider, and the Felicia and Thanos counters to the trap.
