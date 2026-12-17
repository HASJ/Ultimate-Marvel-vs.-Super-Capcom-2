# Hulk (0d)

[4 items kept, 21 dropped as ordinary move properties, rules, rumours, tables, system items or other characters' items. Sources: see ../sources.md]

His code is `src/s_pl0d.c`, with Gamma Crush's effects in `src/shl0d_00.c`. The file has no `BUILD_DATE` block, so the arcade and Dreamcast builds are the same for him. The mod has no balance file for him; `docs/balance/system.md` does not name him. His armour is permanent: `pl0d_main` sets `armor_timer = 2` every frame (`src/s_pl0d.c:273-279`), so the armour branch of `pl_damage` (`src/pl_dmg.c:317-327`, on the Iceman page, `09-iceman.md`, 09-G1) applies to him all the time.

Dropped (21): rules and properties (Gamma Tornado into a standing roundhouse and then a super not connecting, the author does not know why, GameFAQs 11265; the Gamma Wave assist that sometimes is bounced up and takes less than full damage from a super, same guide; the Gamma Crush missing more often on an opponent launched high, because the rock falls forward: "success rate is inversely proportional to the opponent's launch height", workaround c.short, c.fierce, Gamma Crush, GameFAQs 7880 quoting Michael Carlton, a hit-box and trajectory property; the Gamma Crush's hit count by corner and stick is `crush_turn`, `s_pl0d.c:1866-1890`, where holding Down picks the straight-down type; mashing out of an ordinary Gamma Crush; the second Gamma Charge's direction; a launcher that does not launch him but still allows a super jump; Super Armor in the wiki's words; Joo's rows on Gamma Crush, Gamma Wave, Gamma Tornado and the Gamma assist; Joo's tables with Hulk as the performer or the victim); an unconfirmed rumour (mash after the knockdown to get up and block a Gamma Crush); a repeated claim with no thread behind it (Gamma Crush doing up to 130); items of other characters (Iceman taking no block damage from Gamma Slam, Joo's Hulk01 with the Venom bug, the Juggernaut assist unblockable on the wiki's Juggernaut page, the Juggernaut and Spiral lines in the notes); one system item that names him only as an example body: the Dead Body glitch (a KO'd fighter can be juggled and the next fighter's entry restarts, found in `code-jasper.md`, "Dead Body glitch", cause found, `pl_damage` and `act_down`), which belongs to the system and not to him.

## Glitches

### 0d-G1 Double Gamma Crush: the Crush hits twice when an assist holds the opponent in the air
- What happens: with an assist that keeps the opponent in the air, the Gamma Crush hits on the way down, the opponent falls with Hulk on top, and "THE ROCK DOES NOT BREAK and is still in use", so a second Crush follows on landing. "Two Gamma Crushes for the price of one". The guide says the double form is unmashable and the opponent cannot roll out of the first part.
- How: the guide (Racewing, lines 146-168 and the setups of 240-1285): an assist (for example `c.LP + call Ken, c.HP`, cancelled into Gamma Crush) puts the opponent in the air; Hulk's Crush hits on the way down; after a set number of hits the opponent falls with Hulk on top; a second Crush hits.
A second trigger, from another guide: a triple hyper combo (THC) with Gamma Crush, where the opponent is held still at about a third of the screen height (the top of Blodia Punch, Doom's Photon Sphere) or caught and bounced in mid-air; a second hit comes sometimes, with the meteor not close. Launch with Hulk and THC with Jin or King Kobun, not both. It does not work with vertical supers; area supers (Legion, Omega Destroyer, Ruby Ghosts) "screw everything up". The same guide says a THC with Gamma Crush takes no damage reduction: a launch with Hulk, THC with Jin gives "3 big hits ... 100%".
- Sources: GameFAQs 19839 (Racewing, "Hulk Double Gamma Crush FAQ"), tested by the author; GameFAQs 11265 Surreal (lines 937-1000), "still experimental", "I need to do a lot more testing".
- Versions in the sources: Dreamcast (US); the author thinks the arcade is no different. 11265 notes differences between arcade and Dreamcast, not named.
- Cause: a candidate (confidence low). The Crush's attack effect (`shl0d_00_atck_*`, `src/shl0d_00.c:100-168`) keeps hitting through its whole fall: in `atck_fall` it sets the fall hit row again every frame (with `ATR_DOWN_LIFT`) and re-arms it after each hit stop, and when Hulk lands (`crush_land_flag`) it changes to the landing row (`pl_w->type + 63`) and `atck_land` keeps hitting until the bounce. An opponent who is still inside the box at the landing, because an assist keeps him up and falling with Hulk, takes the fall rows and then the landing rows: two Crushes. The rocks are scenery (`shl0d_00_rock_*`), so "the rock does not break" is only the picture of this. The "no damage reduction" of the THC guide is in the data: the landing rows `0x3f` to `0x41` (`pl_w->type + 63`, 40 damage each, `A_HYPER`) carry `NO_SCALE` (`data/hit_dt0d.c:106-108`), so `dm_calc` skips the hit-count and hyper-chain tables for them (`src/pl_dmg.c:555-558`) whatever the chain; only the descent hits (`0x3d`, `0x3e`, `0x57`: 8, 10 and 5) are scaled. Not run; not traced against the hit table `hit_0d`.
- In our build: yes, as read, shown in round 2: Hulk launches Ryu with 2HP, calls Jin's beta assist (Saotome Dynamite) that keeps him up, and does the Gamma Crush 6 ticks later; the meteor hits on the way down (40) and again on the ground (40), 175 to 95: two Crushes for one hyper.
- The mod today: PDS never counts a hyper's hits (`pl_pds_on_hit`, `src/pl_pds.c`), so it does not limit this. The mod's bounce and wall splat rules do not touch a hyper.
- Fix idea: none if it stays; to remove it, give the landing rows an `em->hit_flag` check so a victim already hit by the fall rows in the same pass takes only the landing rows.
- Recommendation: **decide**: a named, tested technique (a whole guide) whose cause is only a candidate. It needs a test run (Hulk's Gamma Crush after an assist hit, logging each hit row and the victim's `catch_type`) before a fix is picked.

## Unblockables and guard breaks

None documented. (An unconfirmed claim in SRK thread 14340 says `c.HP, sj.LP..HK XX Silhouette Blade DHC Gamma Crush` makes the Crush unmashable; see 0d-Q1.)

## Infinites and loops

### 0d-I1 Gamma Charge corner loop: Roundhouse charge up, Short charge up-forward, repeat
- Loop: the FAQ ("Infinite 1"): `Down+HK(Gamma Charge Up w/ HK, Gamma Charge Forward/Up)`. afroshouji (8167): `c.HP [1 hit] XX Roundhouse Gamma Charge (aim upward) XX Short Gamma Charge (aim up-forward) \/ Roundhouse Gamma Charge (aim upward) XX Short Gamma Charge (aim up-forward) \/ ...`; short form `(c.HP XX u+HK XX uf+LK (charge d) \/ ...)`. The two notations may be one loop; the sources do not say.
- Conditions: opponent in the corner and low after the `c.HP` semi-launch; the cancel is "after Hulk has finished saying `Gamma Charge!`" (afroshouji). The FAQ gives no condition. A zachd.com video list has one Hulk entry with no notation.
- Sources: FAQ (Will Moose 2001); GameFAQs 8167 (afroshouji, coverage table "yes, 1").
- What ends it in the original: afroshouji: "If you catch them too high in the air, they can air recovery and guard the Short Gamma Charge." Nothing else is stated; the usual dizzy and gauge limits apply.
- Against PDS: both charges are specials with their own counts (`atck_no` of each strength). Each gets three free uses; after that the hit stun is cut over three uses and the damage falls by 80% a use. By the 7th pass the opponent is freed, so the loop ends. Hulk has no PDS exemption (`pl_pds_install`, `src/pl_pds.c:184-216`). The corner wall splat and bounce rules do not apply to a charge that keeps its own launch.
- Recommendation: **covered**.

### 0d-I2 Helper loop on a snapped-in assist: Gamma Charge, then NJ.LK, NJ.MK repeated
- Loop: SRK 121450 (MadTitan, 2011): "Snap both point and assist... immediately start charging back after you input the snapout... gamma charge fwd (reaches full screen easily), xx gamma charge up... then just [nj.lk, nj.mk] (repeat brackets til they die)." Corner variant: `launcher (cancelled after 1 hit) XX snapout (hit both)... g.charge fwd XX g.quake (OTGs the assist)`, then the same loop. Repeating part: `nj.LK, nj.MK`.
- Conditions: the assist is on screen as a juggle target after the snapback. The first post says both are snapped; its edit says it works "only if you snap just the point"; another poster doubts a double snap is possible and doubts the `LK, MK` pair ("Hulk could only do... Lp / LK, then a medium and a heavy"); the author then writes "lk, mk... repeat". Not confirmed by a second player (Deathfist: "I'll have to test it. I think it can work").
- Sources: SRK thread 121450 (MadTitan, Deathfist, Augmint, 2011).
- What ends it in the original: the assist's life ("until they die"); the point is not hit.
- Against PDS: each normal counts per victim, per move: a pass of `nj.LK, nj.MK` is the same two uses again, so the 4th pass is cut in hit stun and the 7th frees the assist. The assist is its own victim, so the count starts fresh for it. The reverse beat only stops repeats inside one string, not passes that land between.
- Recommendation: **covered**; **decide** whether to test it (one run: snap the point with an assist out, then the loop) since the sources doubt each other.

## Quirks

### 0d-Q1 An unmashable Gamma Crush: the meteor hits before the victim lands
- What happens: "Hulk players love to find ways to make the meteor hit you before you hit the ground thus making it unmashable, so watch out for that." The same is said of the double Crush (0d-G1). An SRK post says `c.HP, sj.LP, sj.LK, sj.MP, sj.MK XX Silhouette Blade DHC Gamma Crush` (Morrigan, then Hulk-B) "makes it unmashable". Not confirmed.
- How: no steps are given; both ways make the Crush land while the victim is still in the air.
- Sources: GameFAQs 57829 (Hayato FAQ, b0x0rzkirb0); GameFAQs 19839 (Racewing); SRK thread 14340 (System_1, 2004-06-03).
- Versions in the sources: Dreamcast (19839); not stated in the others.
- Cause: not found. An ordinary Crush leaves the victim on the ground in a mashable state; one guide (14578) lists Gamma Crush among the "pseudo flying screen" supers whose victim can mash only once he has fallen, and the fall row carries `ATR_DOWN_LIFT` (`shl0d_00.c:154-156`). Which state refuses the mash, and where, was not traced (confidence not found).
- In our build: not reproduced (rounds 1 to 6): the Gamma Crush's victim is mashable in every case tried (plain, in the air, after Hulk's assist of any type, after Ryu's Shinkuu Hadouken DHC at four delays and Strider's Ouroboros DHC, at either wall, the SRK route of Morrigan's Silhouette Blade with a DHC into the Crush, and the airborne route of 0d-G1): he lands in a knockdown (`act_st` 23) and a mash gets him up 4 to 8 ticks earlier. `act_down` (`src/pl_act.c`) sets `down_timer` from `dm_down_time` and `renda_cnt` 10 whenever the timer is 0 on landing, and every landing from the meteor's hit found it 0 (round 6, about 430 passes: `down_timer` 14 and `renda_cnt` 10 fresh; sweeping the mash's start across the landing, only a mash that starts after the landing wins), so the landing after the lift is a fresh, mashable knockdown. Forced, `renda_cnt` 255 still lets a mash shorten the lie (it steps the knockdown's animation, `pl_renda_ck`, `src/pl_sub.c`), with `down_timer` 200 held the mash breaks even that, and `renda_cnt` 0 sends him up at once: no field makes the lie unmashable. There is no air Crush to hit an airborne victim with.
- The mod today: nothing.
- Fix idea: none until a run shows which state refuses the mash.
- Recommendation: **decide**: needs a test run (Gamma Crush on an airborne victim; log the victim's `routine_1`, `catch_type` and `hold_renda` use).

## Port-only

None documented.
