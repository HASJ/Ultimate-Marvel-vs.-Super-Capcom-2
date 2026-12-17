# Dan (23)

[8 items kept, 15 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Names merged: Dan, Dan Hibiki, Beta Dan, Otoko Michi (Joo: Dan-dou), Hissho Buraiken.

Dropped (15): an "Instant Death" that GameFAQs 7816 lists as item 4 of its fake-out list after the DHC fake-outs ("Needs four levels of super and the new character must be coming in from the corner"), with no move named and no recipe; the Beta switch disagreement in the guide's Kouryuu Ken entry (settled below, in 23-Q1), Shinkuu Gadouken knocking the opponent away on its last hits (a hit property; the wiki says the opposite), Advancing Guard letting it hit more (Advancing Guard notes), the Otoko Michi "tap for more damage" rumour (the author could not repeat it; the row is fixed, `data/hit_dt23.c:78`), the autograph cancel into a super (a property of the move's cancel frames, no CPU-only rule exists in the code), the taunt cancelled into a super (an untested rumour), the camera hiding Dan after Kou Ryuu Rekka (camera mode, not a bug), the "five-level zero damage combo" (a Dan/Gouki/Zangief trick of timing, no engine fault), Joo's low-altitude, OTG-window, follow-up, suck-in and cross-up flags for Dan (property tables), Joo's "unavoidable" Dan-dou entry and the wiki's "Unblockable" guard column for Otoko Michi (it is a grab: `otoko_reach` uses `pl_catch_ck`, `src/s_pl23.c:2594-2613`), the Venom bug interrupting Hissho Buraiken (Venom's page), the Otoko Michi push-block guess (Gouki's page), and Rogue's Power Drain list (Rogue's page).

## Glitches

### 23-G1 Premium Sign's hit rows are hyper combo hits
- What happens: the autograph (Premium Sign) is treated "just like a hyper combo finish" when it knocks out the opponent. The rumour that its photo "knocks Captain America, Ken and Cammy out of their hyper combos" has the same root.
- How: finish a round with Premium Sign. GameFAQs 7816 adds that a thrown Premium Sign that kills the last opponent gives the Hyper Combo finish "whether you're controlling Dan or you call him in for an assist": the announcer says "Hyper Combo Finish!" over the swirling background. The rows are the same for an assist's Dan, so this follows from the cause below.
- Sources: GameFAQs 59185 ElectricBanquet, line 3163; GameFAQs 23122 Heat Clarense, lines 1036-1039 (the photo rumour); GameFAQs 7816 Matt DelGiudice (line 2743, "Dan's Secret Premium Sign Finish").
- Versions in the sources: not stated.
- Cause: the thrown piece's rows are tagged as hypers: `pl23_at_sign_hit` (0x4f, `data/hit_dt23.c:122`) and `pl23_at_sign_piece` (0x51, `:124`) have `atck_kind` `A_HYPER`, while the first record `pl23_at_sign` (0x52, `:125`) is `A_SPECIAL`. Everything that reads the kind then treats the hit as a hyper: the KO finish, the gauge (`dm_gauge_add`, `src/pl_dmg.c:920-929`: the target gains 1 unit and the attacker nothing), the damage table (`dm_calc`, `src/pl_dmg.c:557`: `dm_lv_tbl[hyper_chain_cnt]`), the guard table (`src/pl_dmg.c:2926`: `guard_hyper_tbl`). Confidence: high for the data and the readers, low for the "knocks hypers out" rumour (not checked: it would be a clash rule in `hit.c`).
- In our build: yes.
- The mod today: PDS never counts an `A_HYPER` row (`pl_pds_on_hit` returns, `src/pl_pds.c:383`), so the sign's hits are outside PDS: no damage fall-off, no property loss. The pieces do 8 and 9 damage and have `NO_VEC | NO_ZU` (no push), so they cannot carry a loop alone, but they can be added to any combo for free.
- Fix idea: change `A_HYPER` to `A_SPECIAL` on rows 0x4f and 0x51 (`data/hit_dt23.c:122,124`), as row 0x52 has it. Touches the KO flash, the gauge the hit gives and the damage scaling of those two rows only.
- Recommendation: **keep** (the user, 2026-12-16): the sign's hits stay marked as hyper combo hits, as in the original.

## Unblockables and guard breaks

### 23-U1 Supers with no guard cue: Otoko Michi and the Chouhatsu Densetsu start (and Joo's 236+KK)
- What happens: Dan's start gives the opponent nothing to block against, so a fast assist called just before it cannot be blocked (SRK thread 3: "Dan qcfqcf+taunt" is on the list of compatible supers). Joo's DHC table lists "Dan 236+KK" as a flash that "doesn't cause the opponent to block" and adds that it "makes a complete turn that doesn't hit".
- How: assist call, then the super just before the assist's hit.
- Sources: SRK thread 3 (System_1, 2005, posts #1, #10, #11); Joo data_dhctimes (via zachd).
- Versions in the sources: not stated.
- Cause: the defender guards only when the other side has an ATK-flagged work out (`pl_guard_req_ck`, `src/pl_act.c:965-980`; `em_atck_out_ck`, `:1083`). Otoko Michi's start `pl23_super_06` (Char_Super 6, `data/char_23.c:1771`) has `atck` 0 on all frames, and so do the reach and the taunt it plays (`Char_Special 19` for the Densetsu, `src/s_pl23.c:2222`). The flash then freezes the defender and gives it 10 frames of hit stop (`src/hyper_ef.c:84-87`). Joo's "236+KK" is Kouryuu Rekka (`com_rekka`, `src/s_pl23.c:61`), whose start `pl23_super_01` (`data/char_23.c:1710`) has ATK on every frame from the first, so the data does not support Joo for the Rekka; the "complete turn" may be Joo's name for its first 6 frames. Confidence: high for Otoko Michi and the Densetsu, not confirmed for the Rekka.
- In our build: yes, shown in round 1: the Ryu assist (A1) is called and Dan starts Chouhatsu Densetsu (236236+Start) 8 ticks later; the assist's jump attack lands a full hit (20) on the auto-guarding dummy, while A1 alone is guarded (chip 2). Otoko Michi and Joo's 236+KK were not tried.
- The mod today: nothing.
- Fix idea: ATK on the first frames of `pl23_super_06` (Otoko Michi is a grab, so only the assist trick changes); the Densetsu has no attack, so only the system fix of the flash helps it. See Sakura 22-U1.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): part of the system question about the flash, which stays. Dan's own data fix would be only `pl23_super_06`; it is not planned.

## Infinites and loops

### 23-I1 Shin Kuu Ga Dou Ken semi-infinite in the corner (combo o3, JChristopher)
- Loop: `d.s.Jab > s.Strong > s.Roundhouse XX Shin Kuu Ga Dou Ken [8 hit]` four times after the first Jab Ga Dou Ken.
- Conditions: corner.
- Sources: GameFAQs 8167 afroshouji, lines 1689-1699 and 8765-8766.
- What ends it in the original: gauge (one level per Shin Kuu Ga Dou Ken).
- Against PDS: the hyper hits are not counted (`src/pl_pds.c:383`), but the three normals each cycle are, and the Jab Ga Dou Ken; the gauge also bounds it at five uses.
- Recommendation: **keep**: bounded by gauge; PDS thins the normals.

### 23-I2 FAQ Infinite 1
- Loop: `Launch, /\, sj.LP, sj.MP, sj.HP, sj.HK, \/, Down+LK(OTG), MP, HK, (LP, MP, HK)`; the FAQ does not say what repeats.
- A second notation, with a marked repeat: `C.HP /\ SJ.LP ... SJ.HK (land), C.LK, MP, HK, LP, MP, HK etc.`; repeating part: the ground `MP, HK, LP, MP, HK`.
- Conditions: not stated in the FAQ. The second guide needs the opponent in or near the corner, "close enough to the edge of the stage so that your enemy and Dan will both land in the corner after the SJ.HK", and asks readers not to repeat it more than 3 times.
- Sources: FAQ (Will Moose 2001, Dan, lines 305-311); GameFAQs 7816 Matt DelGiudice (lines 928-931 and 1030-1035, the author's play, not stated as tested); the GameFAQs "Infinite Combo/Glitch FAQ" summary lists Infinite 1 and 2 for Dan (not opened).
- What ends it in the original: nothing stated.
- Against PDS: launcher, air normals, OTG LK and ground normals are all counted per row; each repeat loses hit stun from the 4th use; free by about the 7th. The OTG is one a combo. In the second notation MP and HK are used twice a pass, so their 4th use comes in the 2nd pass.
- Recommendation: **covered**.

### 23-I3 K.Throw, Roundhouse Dankuukyaku, repeat ("makeshift infinite")
- Loop: `K.Throw, Roundhouse Dankuukyaku, repeat`; repeating part: the Dankuukyaku after the throw.
- Conditions: not stated; the author "couldn't get this one to work".
- Sources: GameFAQs 7532 Evil Matt-MUN, lines 441-443.
- What ends it in the original: nothing stated.
- Against PDS: the throw is not counted, but each cycle needs it, and a combo takes at most two throws (`em->catch_cnt >= 2`, `src/hit.c:340`). The Dankuukyaku is a counted special.
- Recommendation: **covered**.

### 23-I4 Claims without notation: "some infinites", Joo's 29 hits to dizzy
- Loop: none given. ReCharredSigh: "very powerful corner combos, and even some infinites if I'm right"; Joo sheet 5: "Dan 29 hits, 49+?" among infinites confirmed up to dizzy.
- Conditions: not stated.
- Sources: GameFAQs 14578 ReCharredSigh, lines 2705-2707; Joo 07_System sheet 5.
- What ends it in the original: dizzy (Joo).
- Against PDS: not testable without a recipe.
- Recommendation: **covered** for the dizzy count (PDS and the stun refill at the combo's end are stricter); the rest is **decide** only if the user wants a recipe.

## Quirks

### 23-Q1 Kouryuu Ken is flash-invincible every fourth use
- What happens: Dan flashes and the uppercut is invincible on every fourth use; not random, "unlike SFA2". The Beta assist (Gouryuken) does the same.
- How: use the uppercut four times in a row (a reset of the count: a tag-in, below).
- Sources: GameFAQs 7603 Kao Megura, lines 1155-1171; GameFAQs 59185 ElectricBanquet, line 3156; GameFAQs 21587 Vegita; SuperCombo wiki, Dan page.
- Versions in the sources: not stated.
- Cause: `kouryuu_init` (`src/s_pl23.c:1400-1405`) counts `lw->kouryuu_cnt` (kept in `tlocal`) and masks it with 3; on zero it plays the other animation (`kouryuu_char[atck_level + 2]`) and sets colour 8 (the flash). The count is cleared when the fighter comes in (`pl_change_set` -> `pl_tlocal_init`, `src/pl_sub.c:420-421`, `:443-447`), not when it goes out: this settles the guide's contradiction ("keeps the count when switched out, but not when switched in"). Confidence: high; medium for "exceptions" (a use cancelled before `kouryuu_init` counts differently).
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a designed technique.

### 23-Q2 Otoko Michi leaves Dan at 1 life
- What happens: Otoko Michi (level 3) deals 100 damage to the opponent and takes Dan to 1 life. Joo: "if your own health is 1, the opponent takes 0 damage and you die" ("Dan Dan-dou suicide" in his bug list).
- How: Otoko Michi.
- Sources: SuperCombo wiki, Dan page; Joo sheet AK item 94; GameFAQs gf-1 item 7.
- Versions in the sources: not stated.
- Cause: `otoko_hold` ends the grab with `dm_ko_self` (`src/pl_dmg.c:2477`, `src/s_pl23.c:2641-2648`) on the self row `pl23_at_otoko_self` (`data/hit_dt23.c:79`, damage 200, `NO_KO`); `dm_life_take` (`src/pl_dmg.c:455-468`) clamps a `NO_KO` hit at 1 life, whatever Dan had before. The "dies at 1 life" claim is not in this path. Confidence: high for the clamp; the "opponent takes 0" half not found.
- In our build: yes, shown in round 1: Dan's Otoko Michi grabs and explodes, the dummy loses 100 (187 to 87) and Dan ends at 1 vitality ("DANGER"), the NO_KO clamp (damage 200 clamps at 1 for the mod's vital 200 as well).
- The mod today: vital is 200 (`VITAL_MAX`), so the opponent's 100 is half the bar instead of 69%; nothing else changed.
- Fix idea: none for the clamp; scale the opponent row with `VITAL_PART( 100 )` if the original share is wanted.
- Recommendation: **decide**: keep the 100 or restore the original share of the bar with the vital 200.

## Port-only

None documented.
