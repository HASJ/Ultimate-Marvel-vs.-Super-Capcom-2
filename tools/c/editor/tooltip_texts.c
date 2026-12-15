/* Generated verbatim from tools/move_editor/tooltip.py tables (lines 155-511). */
#include "tooltip.h"

#include <string.h>

static const TooltipPair FIELD_TOOLTIPS[] = {
    {
        "char",
        "Select the character (00..3A) to load its animations, hitboxes, and move hit data. With the box focused, typing "
        "the start of a name shows that character and Enter loads it; Ctrl+P finds a character by name or id too.",
    },
    {
        "palette",
        "Preview palette (Color 1-6) used when rendering character sprites on the canvas.",
    },
    {
        "form",
        "Which form's palette the preview shows (Sakura / Dark Sakura). Only characters with forms have this.",
    },
    {
        "category",
        "Filter the Action / State dropdown by animation group (e.g. Standing Punches, Special Moves, Projectiles).",
    },
    {
        "action",
        "Select a specific animation sequence / state ([Group:Index] Name). Use the Move dropdown to see all states"
        " that belong to the same special/hyper move.",
    },
    {
        "move",
        "The moves of this character's movelist page, grouped by category (Normals, Specials, Hypers, Assists, ...)"
        ". Picking one opens its animation state; a move the game never starts is tagged [UNUSED IN ENGINE]. Specia"
        "ls and hypers group their projectiles/shadow clones (e.g. Vajra, Warp, Formation A).",
    },
    {
        "live_cm",
        "[C] is the selected move's frame data computed from the data in the editor (edits included): startup, acti"
        "ve, recovery, advantage on hit and on block. [M] is what the headless harness measured in the game (tools/"
        "movelist_measured/char_XX.txt). A column where they differ is highlighted. Measure: is the recipe the harn"
        "ess used (setup, input, guard).",
    },
    {
        "frame_group",
        "Click this heading, or press Enter or Space on it, to fold the group of frame fields shut or open it again"
        ". The folded groups are remembered between runs.",
    },
    {
        "version",
        "The version of the move now selected (Light LP/LK vs Heavy HP/HK, Punch vs Kick, or one button). Pick anot"
        "her one from the move's \"version\" rows in the tree: it updates the linked hit row and shows which states"
        " and timers belong to that version.",
    },
    {
        "sync_toggle",
        "When ON, selecting an Action/State automatically selects its matching Move Hit Data, and selecting Move Hi"
        "t Data jumps to its primary Action/State.",
    },
    {
        "atck",
        "The hit row (HIT_DATA entry: damage, stun, knockback, guard type, meter gain, ...) the inspector edits. Pi"
        "ck it from a move's \"hit row\" rows in the tree, or type its number in the Hit row box for a row no tree "
        "row lists (a new or empty one).",
    },
    {
        "undo",
        "Undo the last edit to animations, hitboxes, move hit data, bounce rules, or whiff meter (Ctrl+Z). With no step "
        "left, the key says \"Nothing to undo.\" in the status line.",
    },
    {
        "redo",
        "Redo the last undone edit (Ctrl+Y or Ctrl+Shift+Z). With nothing undone, the key says \"Nothing to redo.\" "
        "in the status line.",
    },
    {
        "discard_action",
        "Revert all unsaved changes made to the currently selected Action/State (its frames, its used FrameBoxes/Hi"
        "tBoxes, and its linked Hit Data) back to the last saved state. This action itself can be undone with Ctrl+"
        "Z.",
    },
    {
        "test_in_game",
        "Temporarily patch PLXX_DAT.BIN in-memory/temp and launch mvc2dc.exe (the Dreamcast program: the edited cha"
        "racter data and the training movelist exist only there) in training mode with the loaded character as play"
        "er 1's point, to test your unsaved animation, hitbox, and Move Hit Data changes without saving to C files. "
        "Unsaved C source edits are built into a temporary mvc2dc.exe first, in the background: the button reads Pr"
        "eparing Test... until the build ends, and Cancel beside the progress bar stops it. The movelist page in th"
        "e game (Ctrl+5 / Ctrl+M in training) shows your edited frame data. Automatically restores PLXX_DAT.BIN, th"
        "e movelist page and the EXE when the game closes.",
    },
    {
        "push_edits_to_game",
        "Send the unsaved data edits (frames, boxes, attack rows, the movelist page) to the game Test in Game started"
        ": it reads the character again inside the fight and resets the training round; save state slots are cleared."
        " An edit that needs a compile (character properties, shots, assists, the rule tables) is not sent: restart "
        "Test in Game for it. Sounds, the other picture files and portraits are not read again.",
    },
    {
        "measure_movelist",
        "Measure the selected move in the game (mvc2dc.exe, started minimized without taking focus): the row selec"
        "ted in this table when the Movelist workspace is on show, else the Move workspace's move with all its vers"
        "ions. The rows are merged into tools/movelist_measured/char_XX.txt, the movelist page is regenerated and c"
        "opied to ports/build-dist/movelists/. Seconds a move, in the background. A selection the harness cannot me"
        "asure asks whether to measure the whole character instead. The measurement uses the installed game, so it "
        "asks first when anything is unsaved or the EXE needs a rebuild.",
    },
    {
        "measure_whole",
        "Measure every move of this character in the game, as Measure & Update Movelist does for one move. It take"
        "s minutes and runs in the background.",
    },
    {
        "measure_chain",
        "Save, Rebuild & Measure: Save when anything is unsaved, Rebuild EXE when saved source edits need it, then "
        "measure the selected move, one step after the other with no box between them, and one result line at the "
        "end (in the status bar and the Output pane). A step that fails ends the chain with an error report that n"
        "ames it; Cancel beside the progress bar cancels the running step and the rest.",
    },
    {
        "update_ml_on_save",
        "After Save, measure this character and update its movelist page (same as the Measure & Update Movelist but"
        "ton). It takes minutes, so it is off by default. Skipped while src/ edits are not yet rebuilt into the EXE"
        ".",
    },
    {
        "zoom",
        "Canvas zoom multiplier (1x..8x).",
    },
    {
        "aspect_43",
        "Scale vertically by MvC2's native 4:3 arcade pixel aspect ratio (DOT_Y_SCALE / DOT_X_SCALE).",
    },
    {
        "face_right",
        "Mirror sprite and boxes to face right (Player 1 side).",
    },
    {
        "traj",
        "Show predicted launch/knockback velocity vector and parabolic trajectory arc. For the ZU and Sweep reactions "
        "the arc is labelled 'on an airborne opponent' and drawn in blue: they launch along it only a target in the air, "
        "and slide or sweep one on the ground. A hit whose bounce rule needs an airborne opponent and has a launch of "
        "its own (launch_rules in src/pl_bounce.c) gets a second, blue arc for that launch. A hit with values of its "
        "own 'Against an Airborne Opponent' (Knockback & Bounce tab) shows them in blue too: its knockdown as a note, "
        "its own launch as a blue arc whose tip can be dragged to set the angle and the power. A hit with values of "
        "its own 'Against a Grounded Opponent' is labelled 'on a grounded opponent': its own launch is the arc a "
        "grounded target flies along (the hit row's arc is then the airborne target's, in blue), and its knockdown is "
        "a note.",
    },
    {
        "ai_range",
        "Show AI range detection boxes (range_box / range_box2) if defined on the current Hit Data.",
    },
    {
        "clone_shared",
        "When ON, an edit of a box changes only the frame on show: a FrameBox that any other frame names, in this "
        "animation or another, is cloned first, so is the box's HitBox when another FrameBox names it, and the status "
        "line says what was cloned. With several frames selected on the strip and Edit > Edit Selected Frames Together "
        "on, a row that a frame outside the selection names is cloned once for the selected frames, so the edit never "
        "reaches a frame outside the selection. When OFF, every frame that names the row changes with it.",
    },
    {
        "hb_slot",
        "Which box of this frame's FrameBox row (include/pl_data.h FRAME_BOX) you are viewing and editing: atck_box"
        " (red) and atck_box2 (orange/purple) are attack boxes, body_box0..3 (blue) are the hurtboxes, catch_box (g"
        "reen) is what a throw grabs, push_box (yellow) keeps the two characters apart.\n"
        "Read by: src/hit.c:hit_ck_work (atck_box, atck_box2), hit_box_ck_all (body_box0..3), catch_ck (catch_box, "
        "catch_box2); src/pl_sub.c:pl_push (the push box).",
    },
    {
        "hb_throw_prox",
        "atck_box2 is a signed 16-bit field. With bit 0x8000 set it is negative: hit_ck_work only tests atck_box2 >"
        " 0 for a hitbox, so it never hurts anyone, and pl_catch_ck / pl_catch_ck2 read it instead as the throw's r"
        "each (no &= 0x1fff) against the target's catch_box. It is drawn purple and dashed here and is not counted "
        "as an active frame in the timing.\n"
        "Read by: src/hit.c:hit_ck_work, pl_catch_ck, pl_catch_ck2, push_ck.",
    },
    {
        "timeline",
        "Animation timeline, one cell per frame, width = duration (at least 14 px: a long move scrolls sideways, with"
        " the scrollbar, the wheel or Shift+wheel). The band above brackets the startup, each active run and the"
        " recovery. Cell colours: red = attack hitbox, green = ATE, orange = NG, dark red = ATK flag only. Cyan bar ="
        " no hurtbox (invulnerable). Yellow diamond = projectile/effect spawn (type & 0x80). Purple bar = atck_box2"
        " throw/proximity box. White dot = shares the current frame's FrameBox. Blue bar below = selected. Click: jump"
        " to a frame; Shift+click: select a range; click a bracket: select it; drag: scrub; right-click: frame menu."
        " Focused: Left / Right step (Shift: extend the selection), Ctrl+Left / Ctrl+Right change state.",
    },
    {
        "hb_id",
        "Which row of the character's HIT_BOX table (data/hit_XX.c) the selected slot of this frame's FrameBox poin"
        "ts to. 0 means no box in that slot. The push box slot works on the global push box rows 252..255 instead."
        "\nRead by: src/hit.c:hit_box_ck and box_ck index the work's hit_box_tbl with it.",
    },
    {
        "hb_throw",
        "Bit 0x8000 of atck_box2: makes the box a throw's reach (a negative number) instead of a second attack hitb"
        "ox. hit_ck_work only hits with atck_box2 > 0; pl_catch_ck and pl_catch_ck2 use a negative atck_box2 (box n"
        "umber in the low 13 bits) to find the opponent's catch_box.\n"
        "Read by: src/hit.c:hit_ck_work, pl_catch_ck, pl_catch_ck2.",
    },
    {
        "hb_body3",
        "The two bits 0x6000 of body_box3 pick a type 4..7: the hit box number the defender reports (dm_w->hit_box_"
        "no = ((body_box3 & 0x6000) >> 13) | 4) when this box is the one hit. The box number itself is the low 13 b"
        "its (BOX_MASK). Boxes 0..2 report types 1..3. What the type changes is up to the code that reads hit_box_n"
        "o.\nRead by: src/hit.c:hit_set (the type is built there).",
    },
    {
        "hb_lift_on",
        "Bit 0x8000 of catch_box2 makes the word a lift, not a box: its low byte is the lift. While the character i"
        "s turned, the game takes the first frame of the held animation it is in (group 16), reads that frame's Fra"
        "meBox row and sets rot_ofs_y = -lift / 2. Without bit 0x8000 a non-zero catch_box2 is a second catch box, "
        "which this form leaves as it is unless Turned lift is ticked.\n"
        "Read by: src/pl_dm.c:pl_rot_ofs_set (-(Uint8)catch_box2 / 2 to rot_ofs_y); src/hit.c:catch_ck (catch_box2 "
        "> 0 is a second catch box)",
    },
    {
        "hb_lift",
        "Bit 0x8000 of catch_box2 makes the word a lift, not a box: its low byte is the lift. While the character i"
        "s turned, the game takes the first frame of the held animation it is in (group 16), reads that frame's Fra"
        "meBox row and sets rot_ofs_y = -lift / 2. Without bit 0x8000 a non-zero catch_box2 is a second catch box, "
        "which this form leaves as it is unless Turned lift is ticked.\n"
        "Read by: src/pl_dm.c:pl_rot_ofs_set (-(Uint8)catch_box2 / 2 to rot_ofs_y); src/hit.c:catch_ck (catch_box2 "
        "> 0 is a second catch box)",
    },
    {
        "hb_x",
        "Where the box's centre is, in dots, from the fighter's position. The game multiplies it by the fighter's s"
        "cale and 1.6667, flips its sign when the fighter is turned (disp_dir) and adds the fighter's pos.x, so the"
        " number is relative to the facing side.\n"
        "Read by: src/hit.c:hit_box_ck, box_ck; include/pl_data.h HIT_BOX.x.",
    },
    {
        "hb_w",
        "Half the box's width, in dots. Two boxes overlap when the sum of their half widths (each times scale.x * 1"
        ".6667) is greater than the distance between their centres; a defender box of half width 0 never gets hit."
        "\nRead by: src/hit.c:hit_box_ck; include/pl_data.h HIT_BOX.w.",
    },
    {
        "hb_y",
        "Where the box's centre is, in dots, from the fighter's position. The game computes the centre as pos.y - y"
        " * scale.y * 2.142857 (the sign is flipped before adding), so a larger Y puts the box lower in pos.y terms"
        ".\nRead by: src/hit.c:hit_box_ck, box_ck; include/pl_data.h HIT_BOX.y.",
    },
    {
        "hb_h",
        "Half the box's height, in dots, scaled by scale.y * 2.142857. The same overlap test as Half-W on the verti"
        "cal axis; a defender box of half height 0 never gets hit.\n"
        "Read by: src/hit.c:hit_box_ck; include/pl_data.h HIT_BOX.h.",
    },
    {
        "hb_push",
        "Which of the four global push boxes to view and edit: 252 stand, 253 crouch, 254 air, 255 down (PUSH_BOX ="
        " 252 plus the character's pl_stance). They are the body's box that keeps two characters apart.\n"
        "Read by: src/pl_sub.c:pl_push (hit_box_tbl + pl_stance + PUSH_BOX); src/sprite.c:hit_box_disp.",
    },
    {
        "fr_ctr",
        "Duration of this animation frame in game frames (60 per second). The engine loads it into cg_ctr (a signed"
        " byte) and counts it down once per tick; when it reaches 0 the next frame is loaded. A frame stored as 0 i"
        "s skipped (the loader keeps reading until it finds a non-zero one). 255 is stored as -1 and simply counts "
        "up to 0, 255 ticks later.\n"
        "Read by: src/pl_char.c:pl_char_move / pl_char_set.",
    },
    {
        "fr_spr",
        "The sprite drawn on this frame: its number in the character's sprite list (SPR_NO_MASK = low 15 bits). -1 "
        "draws nothing.\nRead by: include/pl_data.h CHAR_DATA.spr_no, copied to the work's spr_no by pl_char_set / "
        "pl_char_move (src/pl_char.c).",
    },
    {
        "fr_box",
        "This frame's entry in the character's FRAME_BOX table (data/frame_box_XX.c): the attack, body and catch bo"
        "xes active on it. Several frames and moves can share one entry.\n"
        "Read by: src/pl_char.c:pl_char_move sets pl_w->frame_box = frame_box_tbl[frame_box_no]; the hit and body c"
        "hecks in src/hit.c read it.",
    },
    {
        "fr_atk",
        "ATK (0x80, CG_ATCK_ON): the frames of the attack where its boxes are out. The attack bits (ATK 0x80, ATE 0"
        "x40, NG 0x20) together are cg_atck_flag & CG_ATCK_ALL: while any is set the player is 'in an attack', and "
        "commands marked COM_ATCK_NG are refused (src/pl_com.c:1258). The jump cancel and the hyper cancel on hit o"
        "nly work while the phase is exactly ATK (src/pl_com.c:421, 1350).\n"
        "Read by: src/pl_com.c (command checks), src/pl_act.c:242, src/pl_dmg.c:606,614.",
    },
    {
        "fr_ate",
        "ATE (0x40): the frames after the last ATK frame that still count as part of the attack (recovery). Any att"
        "ack bit makes commands marked COM_ATCK_NG refuse (src/pl_com.c:1258), and the jump and hyper cancels that "
        "need exactly ATK (src/pl_com.c:421, 1350) fail on ATE frames. The editor's timeline shows it green and cou"
        "nts it as recovery.\n"
        "Read by: cg_atck_flag & CG_ATCK_ALL, include/pl_work.h; src/pl_com.c.",
    },
    {
        "fr_ng",
        "CG_ATCK_NG (0x20): on this frame there is no chain, special cancel or hyper cancel; the special and hyper "
        "command checks return 0 while it is set, unless a custom cancel rule for the move allows it (src/pl_com.c:"
        "1278, 1342; src/pl_act.c:177).\n"
        "Read by: src/pl_com.c, src/pl_act.c; include/pl_work.h CG_ATCK_NG.",
    },
    {
        "fr_flag1",
        "A number the animation hands to the character's move code (cg_flag1, 'set by the animation'). Most charact"
        "ers' routines read it and reset it to 0: for multi-hit moves it is the next hit's HIT_DATA number (atck_no"
        " = cg_flag1, e.g. Ryu's Shinkuu Tatsumaki, src/s_pl00.c:shinkuu_tatsu_hit); for Sentinel, Abyss and heavy-"
        "armor forms a non-zero flag1 makes the screen shake (src/pl_sub.c:829). The shared engine gives it no othe"
        "r meaning.\nRead by: the character files src/s_plXX.c and effect files (67 files reference cg_flag1).",
    },
    {
        "fr_se",
        "The sound this frame asks for when it starts. 0 is none. 1 to 63 is a voice: number se of the character's "
        "own bank (PLxx_VOI.BIN), so the same number is another line for another character; many numbers of a "
        "bank are empty and play nothing. 128 to 208 (0x80 on) is the shared effect se - 128, 0 to 80, the same for everyone. 64 to "
        "127 and 209 on play nothing. The name beside the field says what it asks for.\n"
        "Read by: src/pl_char.c:pl_char_move / pl_char_set call cg_se_req (src/sound.c:cg_se_req).",
    },
    {
        "sound_name",
        "What the frame's se asks for, by name. The names are the tools' own files (tools/move_editor/sound_names/), "
        "filled from where each sound is used. (?) marks a name nobody has confirmed by hearing it: press Play, then "
        "Rename... to set it right. \"plays nothing\" marks a number with no recording in its bank of "
        "ports/build-dist/disc; without the bank nothing is said of it.",
    },
    {
        "sound_play",
        "Plays the sound on show: the port's own sound code makes it from the disc in ports/build-dist/disc "
        "(AICADRV.BIN, SE_COMN.BIN and the character's PLxx_VOI.BIN), centred, at full volume. A sound that loops is "
        "cut after 6 seconds. Many numbers play nothing: the status line says so.",
    },
    {
        "sound_rename",
        "Gives the sound on show a name of your own. It is written at once into the character's names file (or "
        "effects.txt, which every character shares) and marked as heard, so the generator never replaces it. It is "
        "not game data: Save, Undo and the Changes list do not touch it.",
    },
    {
        "sound_rename_entry",
        "The sound's name, up to 60 characters. Enter saves it, Escape closes the window.",
    },
    {
        "sound_rename_save",
        "Writes the name into the names file now, marked as heard.",
    },
    {
        "fr_zoom",
        "Index of a SPR_PRM record (data/char_XX.c, SPR_PRM in include/char_tbl.h) that rescales and moves the spri"
        "te: width and height in thousandths (zm_x, zm_y), an added angle, the point it turns about (ofs_x, ofs_y) "
        "and a flip. 0 uses none.\n"
        "Read by: src/disp.c (the w->cg_zoom blocks near lines 512 and 555).",
    },
    {
        "fr_prio",
        "cg_prio: a signed byte added to the fighter's draw priority on every frame, prio = depth + cg_prio - pl_no"
        " + team_no * 5 - prio_ofs. The field shows it signed; the data files write it as a byte, so -128 is 0x80, "
        "the commonest value.\n"
        "Read by: src/pl_sub.c:pl_prio_set (prio = depth + cg_prio - pl_no + team_no * 5 - prio_ofs)",
    },
    {
        "fr_shadow",
        "cg_shadow: 0xFF draws no shadow. Otherwise the low 5 bits pick the sideways offset in the character's row "
        "of shadow_ofs_tbl, and the top 3 bits pick the size pair in shadow_size_tbl.\n"
        "Read by: src/shadow.c:shadow_main (0xff none; cg_shadow & 31 the offset in shadow_ofs_tbl, (cg_shadow >> 4"
        ") & 14 the size pair in shadow_size_tbl)",
    },
    {
        "fr_prm",
        "A signed byte beside the type code that character code reads as a number (a speed, an attack number, a voi"
        "ce); 0 is none. A negative value (0x80 set) is a frame jump code: when the frame ends, pl_frame_jump steps"
        " the animation back or forward (bit 0x40 clear: back by the low 4 bits minus 1 frames; set: forward by (pr"
        "m & 0x3f) * 4 bytes).\n"
        "Read by: src/pl_sub.c:pl_frame_jump (jump code) and the character files src/s_plXX.c (81 files reference c"
        "g_prm).",
    },
    {
        "fr_type",
        "A signed byte the frame passes to the program (cg_type). The shared engine only tests whether the low 4 bi"
        "ts are non-zero in a few places (src/pl_main.c:533,753, src/pl_act.c:295) and treats cg_type != 0 as a pau"
        "se for walking heavy characters (src/pl_sub.c:834); every other meaning is character-specific (src/s_plXX."
        "c, src/plsXX_YY.c). Bit 0x80 is the projectile or effect spawn marker the editor uses (spawn 0x80 box).\n"
        "Read by: src/pl_main.c:act_jump and act_sjump (low 4 bits), src/pl_act.c:pl_air_jump_ck, src/pl_sub.c:pl_w"
        "alk_spd_set, and each character's src/s_plXX.c / src/plsXX_YY.c (cg_type).",
    },
    {
        "fr_spawn",
        "Bit 0x80 of the type byte: cg_type is a signed byte, so the bit makes it negative. What it does is each mo"
        "ve's own code: Ryu's moves test cg_type (nonzero) to start the next hit or spawn the fireball and clear it"
        " (docs/HOW_THE_GAME_WORKS.md, the fireball), Tatsumaki counts a spin on cg_type < 0 (src/s_pl00.c:tatsu_sp"
        "in). The editor marks the frame because frame_data.py treats the first such frame as the projectile's spaw"
        "n tick.\nRead by: src/s_pl00.c (per move), src/pls1c_00.c, src/pls1e_04.c, src/pls35_02.c (cg_type < 0).",
    },
    {
        "fr_flag1_jump",
        "Selects the Hit Data entry this frame's flag1 names. The engine copies flag1 into cg_flag1 when the frame "
        "starts, and the character's code decides what it means; most do atck_no = cg_flag1 for a later hit of a mu"
        "lti-hit move, a few add a base. Enabled when flag1 is non-zero and that Hit Data entry exists; only the Hi"
        "t Data panel changes, the current state stays.\n"
        "Read by: include/pl_work.h cg_flag1 ('set by the animation'); the code of each character in src/s_plXX.c.",
    },
    {
        "fr_flag2",
        "A second code for the character's effects (cg_flag2). The shared engine never reads it; the effect and sho"
        "t files that do pick a sub-type from it: src/pls15_02.c, src/pls1f_02.c (which hit kind), src/shl04_02.c, "
        "src/shl09_04.c.\nRead by: src/pls15_02.c, src/pls1f_02.c, src/shl04_02.c, src/shl09_04.c only.",
    },
    {
        "fr_rival",
        "Two bytes in one value (cg_rival). The low byte is the grip: which CATCH_POS record of the thrower holds t"
        "he victim (catch_pos_tbl[victim type][low byte], src/pl_dm.c). The high byte is a code for the character's"
        " effects (for example src/pls00_00.c, src/pls03_02.c).\n"
        "Read by: src/pl_dm.c (low byte), src/pls00_00.c, src/pls00_01.c, src/pls03_02.c (high byte).",
    },
    {
        "hd_comment",
        "A name or note for this HIT_DATA entry. It is saved as a comment in hit_dtXX.c and is only for you.\n"
        "Read by: nothing in the game; the editor writes it to data/hit_dtXX.c.",
    },
    {
        "hd_damage",
        "Raw damage dealt on a clean hit (before combo scaling and guts/defense). Score points = damage / 5.\n"
        "Read by: src/pl_dmg.c:dm_data_set (damage, strong vibration above 13), guard_ef_set (chip); include/pl_dat"
        "a.h HIT_DATA.damage",
    },
    {
        "hd_special",
        "A_SPECIAL (0x10): marks move as a Special Move (grants chip damage on block and special meter scaling).\n"
        "Read by: src/pl_dmg.c:dm_calc, dm_gauge_add, guard_ef_set (A_SPECIAL in atck_kind)",
    },
    {
        "hd_hyper",
        "A_HYPER (0x20): marks move as a Hyper Combo (uses hyper chip/scaling rules, breaks super armor).\n"
        "Read by: src/pl_dmg.c:dm_calc (hyper damage table), dm_gauge_add, guard_ef_set, guard_tbl_get (A_HYPER in "
        "atck_kind)",
    },
    {
        "hd_cls40",
        "Attack class bit 0x40: used for command grabs / throws (grants 8 meter on hit).\n"
        "Read by: src/pl_dmg.c:dm_gauge_add (atck_kind & 0x40)",
    },
    {
        "hd_cls80",
        "Attack class bit 0x80: enables chip damage even without A_SPECIAL/A_HYPER.\n"
        "Read by: src/pl_dmg.c:guard_ef_set (atck_kind & 0xb0)",
    },
    {
        "hd_no_chip",
        "NO_CHIP (0x02): guarded hits deal 0 chip damage.\n"
        "Read by: src/pl_dmg.c:guard_ef_set (hit_flag & NO_CHIP)",
    },
    {
        "hd_no_scale",
        "NO_SCALE (0x08): damage is not reduced by combo hit-count scaling.\n"
        "Read by: src/pl_dmg.c:dm_calc (hit_flag & NO_SCALE)",
    },
    {
        "hd_no_combo",
        "NO_COMBO (0x10): hit does not increment the combo counter.\n"
        "Read by: src/combo.c:combo_hit2 (hit_flag & NO_COMBO)",
    },
    {
        "hd_no_ko",
        "NO_KO (0x20): hit cannot KO the opponent (leaves at least 1 HP).\n"
        "Read by: src/pl_dmg.c:dm_data_set (hit_flag & NO_KO)",
    },
    {
        "hd_shc",
        "Base Hyper Combo gauge gained by the attacker on hit (144 = 1 full bar).\n"
        "Read by: src/pl_dmg.c:dm_gauge_add (shc & 63, and 0x40)",
    },
    {
        "hd_shc_nogauge",
        "Bit 0x40 on shc: attacker gains 0 meter on hit.\n"
        "Read by: src/pl_dmg.c:dm_gauge_add (shc & 0x40)",
    },
    {
        "whiff_normal",
        "Global normal-move whiff meter table (atck_gauge_tbl in src/pl_act.c) for Light, Medium, Heavy, and Extra "
        "normals.\nRead by: src/pl_act.c:pl_atck_gauge_add (atck_gauge_tbl[nml_level])",
    },
    {
        "whiff_sp",
        "Meter added when starting this special move (pl_gauge_add call in src/s_plXX.c).\n"
        "Read by: src/pl_dmg.c:pl_gauge_add, called from the move's code in src/s_plXX.c",
    },
    {
        "hd_guard",
        "How the opponent must block this attack: Mid (stand or crouch), Overhead (must stand-block), Low (must cro"
        "uch-block), or Unblockable.\n"
        "Read by: src/pl_dmg.c:guard_ck (atck_kind & A_GUARD_MASK, A_GUARD_NG)",
    },
    {
        "hd_strength",
        "Hit strength level (Light/Medium/Heavy): sets default blockstun (11F/14F/18F), hitstop, and pushback tier."
        " Level 0x40 (Hulk's and Chun-Li's heavy punches, some hypers) uses the fourth pushback row, back_step_3, w"
        "ith Heavy's 18F blockstun, but the light hit and guard animations and the small hit mark, because those te"
        "st for 0x20 and 0x30 only.\n"
        "Read by: src/pl_dmg.c:guard_char_set, guard_back_set (damage_kind & K_LV_MASK); dm_data_set copies it to d"
        "m_kind",
    },
    {
        "hd_k_low",
        "K_LOW (0x80): forces standing opponents into the lower-body hitstun animation.\n"
        "Read by: src/pl_dmg.c:dm_char_set (dm_kind & K_LOW)",
    },
    {
        "hd_k_back_max",
        "K_BACK_MAX (0x08): uses maximum block pushback regardless of strength level.\n"
        "Read by: src/pl_dmg.c:guard_back_set (damage_kind & K_BACK_MAX)",
    },
    {
        "hd_element",
        "Elemental hit effect (Normal, Fire burn, Ice freeze, Electric shock, Dark, etc.).\n"
        "Read by: src/pl_dmg.c:dm_elem_set (dm_kind & K_ELEM_MASK)",
    },
    {
        "hd_hit_stop",
        "Freeze frames (hitstop) applied to both attacker and defender on hit/block.\n"
        "Read by: src/hit.c:hit_data_set; src/pl_dmg.c:pl_damage",
    },
    {
        "hd_guard_time",
        "Custom blockstun duration in frames. 0 = use default for Strength (11F Light, 14F Medium, 18F Heavy).\n"
        "Read by: src/pl_dmg.c:guard_char_set (guard_time, else the default by damage_kind)",
    },
    {
        "hd_sandbag",
        "Frames before an airborne hit victim is allowed to air-tech (recover).\n"
        "Read by: src/pl_dmg.c:dm_data_set (copied to dm_recover_time)",
    },
    {
        "hd_sleep",
        "Extra frames the victim stays lying down on the ground after knockdown.\n"
        "Read by: src/pl_dmg.c:dm_data_set (copied to dm_down_time)",
    },
    {
        "hd_catch_ng",
        "Frames of throw invulnerability granted to the victim after being hit.\n"
        "Read by: src/pl_dmg.c:dm_data_set (catch_ng_time & CATCH_NG_MASK to catch_ng_timer)",
    },
    {
        "hd_piyo",
        "Dizzy / stun gauge damage dealt to the victim.\n"
        "Read by: src/pl_dmg.c:dm_data_set (stun points less a random amount)",
    },
    {
        "hd_hit_cnt",
        "Number of combo hits this attack counts for (0 = counts as 1 hit).\n"
        "Read by: src/combo.c:combo_hit2 (hit_cnt, 1 when 0)",
    },
    {
        "hd_jug",
        "How much this attack adds to the target's armour hit count (armor_cnt). When armor_cnt reaches the target'"
        "s armor_max the armour breaks and the hit goes through; below it the hit is absorbed.\n"
        "Read by: src/pl_dmg.c:armor_ck (armor_cnt += hd->jug); include/pl_data.h HIT_DATA.jug.",
    },
    {
        "hd_abyss_jug",
        "What this attack adds to the armour count of Abyss instead of Armor Damage. 0 means use Armor Damage.\n"
        "Read by: src/pl_dmg.c:abyss_damage (no = abyss_jug ? abyss_jug : jug); include/pl_data.h HIT_DATA.abyss_ju"
        "g.",
    },
    {
        "hd_kd_preset",
        "Fills Reaction Type and the knockdown flags (Launcher, Aerial Finisher, Camera Follow, Fixed Angle ...) wi"
        "th a common combination, for the Apply Preset button. It is only a shortcut: the row stores the resulting "
        "fields, not the preset. See Reaction Type and each flag for what the game reads.",
    },
    {
        "hd_dm_no",
        "Reaction handler (dm_no 0..21) determining hitstun, air launch, soft knockdown, hard knockdown, sweep, sna"
        "pback, etc.\nRead by: src/pl_dmg.c:dm_data_set (damage_type & DM_NO_MASK to dm_no)",
    },
    {
        "hd_black_combo",
        "BLACK_COMBO (0x40): launcher flash; allows attacker to super-jump cancel on hit.\n"
        "Read by: src/pl_com.c:pl_sjump_set (the super jump after a launcher), src/pl_dmg.c:dm_hitmark_set (the fla"
        "sh)",
    },
    {
        "hd_aerial_fin",
        "AERIAL_FINISH (0x80): air combo finisher camera/knockback behavior.\n"
        "Read by: src/pl_dmg.c:dm_air_combo_ck (hit_flag & AERIAL_FINISH)",
    },
    {
        "hd_fly_screen",
        "FLY_SCREEN (0x20): victim flies off-screen and camera follows.\n"
        "Read by: src/pl_dmg.c:dm_buttobi_ng; src/pl_main.c:caught_blow_init (damage_type & FLY_SCREEN)",
    },
    {
        "hd_no_vec",
        "NO_VEC (0x40): uses fixed knockback speed instead of the Vector angle.\n"
        "Read by: src/pl_dmg.c:dm_back_set, dm_blow_spd_set (damage_type & NO_VEC)",
    },
    {
        "hd_no_zu",
        "NO_ZU (0x80): disables corner pushback on the attacker when hitting near the wall.\n"
        "Read by: src/pl_dmg.c:dm_back_move, back_move_wall, dm_blow_move (damage_type & NO_ZU)",
    },
    {
        "hd_no_weight",
        "NO_WEIGHT (0x04): ignores defender character weight when calculating launch/knockback.\n"
        "Read by: src/pl_dmg.c:dm_back_no_get (hit_flag & NO_WEIGHT)",
    },
    {
        "hd_power",
        "Knockback speed magnitude index (0..15, looked up in DM_POW_TBL / BACK_SPD_TBL).\n"
        "Read by: src/pl_dmg.c:dm_data_set (copied to dm_lv), guard_back_set",
    },
    {
        "hd_vector",
        "Launch angle in 32 steps (0..31), with or without NO_VEC (NO_VEC only leaves out the attacker's speed). For "
        "the ZU and Sweep reactions it is the launch of an opponent hit in the air only.\n"
        "Read by: src/pl_dmg.c:dm_data_set (copied to dm_dir), dm_hitmark_set (the hit mark's angle)",
    },
    {
        "hd_bounce_prop",
        "Custom UMvSC2 ground/wall bounce rule in src/pl_bounce.c for this move.\n"
        "Read by: src/pl_bounce.c:bounce_rule_find, pl_bounce_on_damage_post (called from src/pl_dmg.c)",
    },
    {
        "hd_bounce_air",
        "If checked, the bounce only triggers if the victim was airborne when hit.\n"
        "Read by: src/pl_bounce.c:pl_bounce_on_damage_post",
    },
    {
        "hd_bounce_nofly",
        "If checked, suppresses FLY_SCREEN camera behavior during the bounce.\n"
        "Read by: src/pl_bounce.c:pl_bounce_on_damage_post (its no_fly_screen argument)",
    },
    {
        "hd_bounce_height",
        "Rebound vertical velocity in DOT_Y units (0 = default: 8.0 ground, 5.5/7.5 wall).\n"
        "Read by: src/pl_bounce.c:bounce_launch_set",
    },
    {
        "hd_air_level",
        "The version of the move the fields beside show and edit: both, the light one or the heavy one (the "
        "attacker's atck_level: 0 light, anything else heavy). 'Both versions' writes the two alike. Choosing a "
        "version changes nothing by itself. Stored in src/pl_bounce.c air_hit_rules[] (its level column).\n"
        "Read by: src/pl_bounce.c:hit_rule_find",
    },
    {
        "hd_air_on",
        "If checked, this version of the hit has values of its own against an opponent who is in the air when hit. "
        "Unchecked, an airborne opponent takes the hit row's own reaction, angle and power. A grounded opponent "
        "always takes the hit row's. Stored in src/pl_bounce.c air_hit_rules[].\n"
        "Read by: src/pl_bounce.c:hit_rule_find",
    },
    {
        "hd_air_down",
        "The knockdown an airborne opponent ends in. Soft: no air recovery, ground recovery allowed. Hard: neither. "
        "It applies when the hit knocks the opponent into the air (reactions 1 and 2, which the air row of the "
        "reaction table also gives the ZU push-back and the sweep); the hit keeps its reaction and poses. PDS takes "
        "it away like any other knockdown.\n"
        "Read by: src/pl_bounce.c:pl_bounce_on_damage_post",
    },
    {
        "hd_air_launch",
        "If checked, an airborne opponent is launched at the angle and power below in place of the hit row's. "
        "The canvas draws that launch in blue (Trajectory Arc); drag the arrow's tip to set both.\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set (called by dm_data_set, src/pl_dmg.c)",
    },
    {
        "hd_air_vector",
        "Launch angle against an airborne opponent, 0..31, as the hit row's Launch Angle. It also takes the place "
        "of the attacker's own direction on a hit that uses it (ATCK_DIR).\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set",
    },
    {
        "hd_air_power",
        "Knockback power against an airborne opponent, 0..15, as the hit row's Knockback Power.\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set",
    },
    {
        "hd_ground_level",
        "The version of the move the fields beside show and edit: both, the light one or the heavy one (the "
        "attacker's atck_level: 0 light, anything else heavy). 'Both versions' writes the two alike. Choosing a "
        "version changes nothing by itself. Stored in src/pl_bounce.c ground_hit_rules[] (its level column).\n"
        "Read by: src/pl_bounce.c:hit_rule_find",
    },
    {
        "hd_ground_on",
        "If checked, this version of the hit has values of its own against an opponent who is on the ground when "
        "hit, standing or crouching. Unchecked, a grounded opponent takes the hit row's own reaction, angle and "
        "power. An opponent lying down always takes the hit row's. Stored in src/pl_bounce.c ground_hit_rules[].\n"
        "Read by: src/pl_bounce.c:hit_rule_find",
    },
    {
        "hd_ground_down",
        "The knockdown a grounded opponent ends in. Soft: no air recovery, ground recovery allowed. Hard: neither. "
        "It applies when the hit knocks the opponent off their feet (reactions 1, 2, 4, 7, 10 and 17); a hit that "
        "only pushes them back (reaction 0) knocks nothing down. The hit keeps its reaction and poses. PDS takes it "
        "away like any other knockdown. The move list reads it: KD or HKD on hit for that version.\n"
        "Read by: src/pl_bounce.c:pl_bounce_on_damage_post",
    },
    {
        "hd_ground_launch",
        "If checked, a grounded opponent is launched at the angle and power below in place of the hit row's. "
        "The canvas draws the hit's arrow from them (Trajectory Arc) and says so.\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set (called by dm_data_set, src/pl_dmg.c)",
    },
    {
        "hd_ground_vector",
        "Launch angle against a grounded opponent, 0..31, as the hit row's Launch Angle. It also takes the place "
        "of the attacker's own direction on a hit that uses it (ATCK_DIR).\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set",
    },
    {
        "hd_ground_power",
        "Knockback power against a grounded opponent, 0..15, as the hit row's Knockback Power.\n"
        "Read by: src/pl_bounce.c:pl_bounce_hit_rule_set",
    },
    {
        "cancel_jump",
        "Grant Jump Cancel on hit (Super Jump on ground, Air Jump in air if character has one). Stored in src/pl_co"
        "m.c cancel_rules[].\n"
        "Read by: src/pl_com.c:pl_sjump_set (custom_jump = cancel_rule_flags & 0x01)",
    },
    {
        "cancel_special",
        "Grant Special Cancel (ignores CG_ATCK_NG on normals, and allows cancelling this special into another speci"
        "al on hit). Stored in src/pl_com.c cancel_rules[].\n"
        "Read by: src/pl_com.c:sp_ok_common_ck (cancel_rule_flags & 0x02)",
    },
    {
        "cancel_hyper",
        "Grant Hyper Cancel (ignores CG_ATCK_NG and cancel_timer restrictions on hit/block). Stored in src/pl_com.c"
        " cancel_rules[].\nRead by: src/pl_com.c:sp_ok_hyper_ck (cancel_rule_flags & 0x04)",
    },
    {
        "cancel_separate",
        "Edit cancel overrides for the selected version of this special. Turn this off to use the selected "
        "version's settings for all versions.",
    },
    {
        "rbeat_default",
        "On: this character uses the reverse beat every character has, with the penalty its original chain gives: "
        "RBEAT_DEFAULT_PCT (src/pl_com.c) for a full six-normal chain, RBEAT_CHAIN_STEP_PCT less for each normal "
        "short of it (rbeat_chain_len[]): the ground chain on the ground, the jump's own chain in a normal jump or a "
        "super jump. Off: it has an override row in rbeat_rules[] with the switch and percent shown here. Per-character tuning waits for the "
        "open beta.\nRead by: src/pl_com.c:pl_rbeat_pct",
    },
    {
        "rbeat_on",
        "Reverse beat for this character: in a ground string any ground normal not yet used in it may follow, "
        "heavier into lighter too. Changing it writes this character's override row of src/pl_com.c rbeat_rules[]; "
        "off is a row with percent 0.\n"
        "Read by: src/pl_com.c:pl_rbeat_pct",
    },
    {
        "rbeat_pct",
        "Damage (1..100%) of every later hit of a combo once a reverse beat cancel into a lighter normal hits; "
        "rounded down, minimum 1. Changing it writes this character's override row of src/pl_com.c rbeat_rules[].\n"
        "Read by: src/pl_com.c:pl_rbeat_pct, src/pl_dmg.c:dm_calc",
    },
    {
        "chains_on",
        "Chains for this character: on, its normals cancel into each other through their chain tables (chain_tbl), "
        "the game's chain combos and target combos. Off writes this character's row of src/pl_com.c "
        "chain_off_rules[]: its chain tables are never used, on the ground or in the air. Normal-cancel rules and "
        "reverse beat still work.\n"
        "Read by: src/pl_com.c:pl_chain_on, src/pl_act.c:pl_nml_atck_ck",
    },
    {
        "from_src",
        "From limits of the selected normal (the target). With no row, any normal may cancel into it. Add From "
        "writes a row of src/pl_com.c nml_from_rules[] for the source picked here (one per record it runs): from "
        "then on, a cancel into the selected normal is taken only from a listed source, on every cancel path "
        "(chains, reverse beat, normal-cancel rules). A start from neutral is never limited. Remove From drops the "
        "source's rows.\n"
        "Read by: src/pl_com.c:pl_nml_from_ck, src/pl_act.c:pl_nml_atck_ck",
    },
    {
        "rbeat_status",
        "Which reverse beat this character has: the default every character has (on or off, with the percent its "
        "original chain gives: RBEAT_DEFAULT_PCT and RBEAT_CHAIN_STEP_PCT in src/pl_com.c), or this character's override row of rbeat_rules[] (on with its percent, or "
        "off).\n"
        "Read by: src/pl_com.c:pl_rbeat_pct",
    },
    {
        "from_status",
        "From limits of the selected normal: the sources its rows of src/pl_com.c nml_from_rules[] list (a cancel "
        "into it is taken only from one of them), or none, when any normal may cancel into it. Without a selected "
        "normal it asks for one.\n"
        "Read by: src/pl_com.c:pl_nml_from_ck",
    },
    {
        "btn_from_add",
        "Adds the normal picked in Source to the From limits of the selected normal: a row of src/pl_com.c "
        "nml_from_rules[] for each record the source runs, none twice. Once the normal has a row, a cancel into it is "
        "taken only from a listed source. Undo takes it back; written on Save, in the game after Rebuild EXE.",
    },
    {
        "btn_from_remove",
        "Removes the rows of the selected normal's From limits that name the source picked in Source (src/pl_com.c "
        "nml_from_rules[]). With no row left, any normal may cancel into it again. Undo takes it back; written on "
        "Save, in the game after Rebuild EXE.",
    },
    {
        "pds_status",
        "Property Deterioration System (PDS) status of the selected hit row and character install: whether the row is "
        "exempt (whitelisted in pds_rules[]), its repeat group and free uses (pds_move_opts[]), and whether this "
        "character's install hyper is exempt (pds_exempt_installs[]).\nRead by: src/pl_pds.c:pl_pds_on_hit",
    },
    {
        "pds_exempt",
        "Exempt from PDS: adds or removes the selected hit row in src/pl_pds.c pds_rules[] (whitelist). Every "
        "non-hyper move is under PDS by default unless whitelisted here.\nRead by: src/pl_pds.c:pds_exempt_find",
    },
    {
        "pds_group",
        "PDS repeat group (0..255) for this hit row in src/pl_pds.c pds_move_opts[]. 0 uses the engine default "
        "(specials share by pl_sp_type; normals/assists count per row). Rows with the same non-zero group share a "
        "single repeat counter per combo.\nRead by: src/pl_pds.c:pl_pds_on_hit",
    },
    {
        "pds_free_uses",
        "PDS free uses override (0..255) for this hit row in src/pl_pds.c pds_move_opts[]. 0 uses the default (3 free "
        "uses before PDS steps begin). Set both fields to 0 to remove the override.\n"
        "Read by: src/pl_pds.c:pl_pds_on_hit",
    },
    {
        "btn_pds_share",
        "Assigns one shared non-zero group ID across every hit row of the selected move in src/pl_pds.c "
        "pds_move_opts[], preserving each row's free uses.",
    },
    {
        "btn_pds_split",
        "Assigns distinct explicit non-zero group IDs across every hit row of the selected move in src/pl_pds.c "
        "pds_move_opts[], so versions or multi-part attacks are counted separately by PDS.",
    },
    {
        "pds_install",
        "Exempts this character's install super (Hayato Plasma Field, Strider Ouroboros, Wolverine Berserker Charge, "
        "etc.) from PDS step progression while active, stored in src/pl_pds.c pds_exempt_installs[]. Repeats during "
        "an exempt install are still counted and scaled.\nRead by: src/pl_pds.c:pds_exempt_install",
    },
    {
        "hd_mark",
        "Visual hit spark graphic ID (0=Small, 1=Medium, 2=Heavy, 4/5=Slash, 128/255=None).\n"
        "Read by: src/pl_dmg.c:dm_hitmark_set (negative = none, else hitmark_set)",
    },
    {
        "hd_se",
        "Hit sound effect ID (played via hit_se_tbl).\n"
        "Read by: src/sound.c:dm_se_req (hit_se_tbl[hit_se])",
    },
    {
        "hd_score",
        "Not read by the game: include/pl_data.h HIT_DATA.score ('its score, SC100 to SC300; not read: the points c"
        "ome from damage'). Meaning not found in the source beyond that comment; no routine in src/ reads it.",
    },
    {
        "hd_range",
        "atck_range: 'the attack's reach across, for the guard; not read' (include/pl_data.h HIT_DATA.atck_range). "
        "Meaning not found in the source beyond that comment; no routine in src/ reads it.",
    },
    {
        "hd_cpu_ans",
        "AI response index when the CPU is hit/blocked by this attack.\n"
        "Read by: src/em_cmd.c:em_answer_sel (a record of cpu_answer_adrs)",
    },
    {
        "hd_rbox1",
        "Primary HIT_BOX index used by the CPU AI to measure this attack's reach (0 = none).\n"
        "Read by: src/em_ck.c:em_atck_near, atck_dist_ck, em_atck_hit_ck (range_box)",
    },
    {
        "hd_rbox2",
        "Secondary HIT_BOX index used by the CPU AI to measure this attack's reach (0 = none).\n"
        "Read by: src/em_ck.c:em_atck_near, atck_dist_ck, em_atck_hit_ck (range_box2)",
    },
    {
        "hd_unk13",
        "Meaning not found in the source (include/pl_data.h HIT_DATA.unk_13 has no comment); the only mention is an"
        " empty branch, if( hd->unk_13 ){ }, in src/pl_dmg.c:dm_data_set (line 407).",
    },
    {
        "hd_unk15",
        "Meaning not found in the source (include/pl_data.h HIT_DATA.unk_15 has no comment); no routine in src/ rea"
        "ds it.",
    },
    {
        "hd_unk1a0",
        "Extra hit stun (stun_add, this fork's: the first of the two last bytes of HIT_DATA, include/pl_data.h): "
        "the frames a grounded victim's hit stun is lengthened by; 0 changes nothing. "
        "Counted only when the attacker did not chain into this normal from another normal (PLAYER_WORK.nml_chained, "
        "src/pl_act.c:pl_nml_atck_ck): a chained normal gives the ordinary stun. Blocks, air hits and "
        "throws do not read it. Read by: src/pl_dmg.c:dm_zuri (to the victim's timer1); "
        "src/pl_dm.c:dm_zuri_move (holds the damage animation's last frame that long).",
    },
    {
        "hd_unk1a1",
        "The last byte of HIT_DATA (unk_1a[1], ex_flag in include/pl_data.h): this fork's extra rules. Bit 0x01 is "
        "EX_PULL, set by the 'Pull on Grounded Hit/Block' box (which wins over this box's bit 0); the other bits are "
        "not read. The Abyss's rows hold other bytes here, so an Abyss attacker's are not read.\n"
        "Read by: src/pl_dmg.c:dm_back_move",
    },
    {
        "hd_pull",
        "EX_PULL (bit 0x01 of unk_1a[1]): on a grounded hit with the ZU reaction or a grounded block, the opponent "
        "slides toward the attacker instead of away, by the same steps (the hit's strength picks them; half strength "
        "on block), and the corner does not push the attacker back. Pushblock (advancing guard) still pushes the "
        "attacker away, and an airborne hit still follows the Launch Angle and Knockback Power.\n"
        "Read by: src/pl_dmg.c:dm_back_move (from src/pl_dm.c:dm_zuri_move and src/pl_main.c:act_guard)",
    },
    {
        "assist_panel",
        "Assists and timers of this character, read from src/s_plXX.c, src/chrdef.c and src/sel_light.c. Changes ar"
        "e staged like every other edit: Save backs the files up and writes them, then rebuild the EXE. Undo and Re"
        "do cover them.",
    },
    {
        "ml_table",
        "Every row of this character's movelist page. Click a row to select that move in the Move workspace. Double"
        "-click a Name, Properties, Measure input or Setup cell (or press Enter on the row; Enter edits the cell la"
        "st clicked) to edit it in place: Enter or leaving the cell applies, Esc cancels, Tab applies and moves to "
        "the next cell. A cell the kind of move has no place for does not open. The edit is an undo step and Save w"
        "rites it to the override file. [C] is the computed start-up / active / recovery, [M] the measurement's sta"
        "tus.",
    },
    {
        "attack_table",
        "Every attack row (hit data) of this character: its number, the name the Attack choice shows, the hit form's "
        "fields and the first move that uses it. Click a heading to sort by that column (again: the other way). Doubl"
        "e-click a number (or press Enter or F2 on the row) to edit it in place: the hit form's range check, an undo s"
        "tep, and Save writes it with the rest of the hit data. The choices (Guard, Strength, Element, Reaction Type, "
        "Bounce Property) are picked in the hit form. A row that differs from the saved file is coloured, and each "
        "changed cell starts with a bullet. Ctrl+click and Shift+click select several rows, Ctrl+A every row; Scale "
        "Column..., Copy Row Values (Ctrl+C) and Paste Row Values... (Ctrl+V) act on them, also from the right-click "
        "menu.",
    },
    {
        "btn_attack_scale",
        "Changes one number column on every selected row as one undo step: scale it by a percent (-10 is 10% less; "
        "rounded to the nearest whole number, halves away from zero; a row at 0 stays 0) or set it to one value. The "
        "window previews each row's old and new value and refuses the whole batch while any row would leave the hit "
        "form's range.",
    },
    {
        "btn_attack_copy",
        "Remembers the values of the selected attack row (its numbers, its choices and its bounce rule; not its name or "
        "note) for Paste Row Values. A copy belongs to its character. Ctrl+C in the table does the same.",
    },
    {
        "btn_attack_paste",
        "Puts the copied row's values on every selected row as one undo step. The window has a check box per field (the "
        "numbers ticked, the choices not) and lists per row what would change. Ctrl+V in the table does the same.",
    },
    {
        "batch_column",
        "The number column to change on the selected rows. The column of the cell last clicked is chosen when the "
        "window opens.",
    },
    {
        "batch_percent",
        "Scale by a percent, from -100 to +1000, with an optional sign and decimals: -10 is 10% less, +12.5 is 12.5% "
        "more. Each new value is rounded to the nearest whole number, halves away from zero; a row at 0 stays 0.",
    },
    {
        "batch_set",
        "Set every selected row to this whole number.",
    },
    {
        "batch_preview",
        "Every selected row with what Apply would do to it. A greyed row does not change; a row in the error colour "
        "would leave the field's range, and then Apply changes nothing.",
    },
    {
        "batch_fields",
        "The fields to paste. The numbers are ticked and the choices (Guard, Strength, Element, Reaction Type, Bounce "
        "Property) are not when the window opens; Bounce Property pastes the whole bounce rule.",
    },
    {
        "batch_apply",
        "Writes the preview's changes as one undo step (Ctrl+Z takes it back) and closes the window. Disabled while "
        "nothing would change or any row would leave the field's range.",
    },
    {
        "btn_goto_move",
        "Shows the selected attack row's first move in the Move workspace, with its hit row selected in the tree (as "
        "Ctrl+P goes to a hit row). Ctrl+Enter does the same.",
    },
    {
        "used_by",
        "Every move and version that uses this attack row (hit data), in move tree order, then any move of the catalog "
        "the tree does not list (greyed: nowhere to go). Pick one to show it in the Move workspace with its hit row "
        "selected. Check it before you change a row that several moves share. A row no move uses reads Used by (0) "
        "and \"no catalog match\".",
    },
    {
        "override_panel",
        "The hand-written part of this character's movelist page, stored in tools/move_editor/move_overrides/char_X"
        "X.json. A field left empty falls back to the automatic value. The Move list shows edits at once; Save writ"
        "es the file (after a backup) and the next Measure & Update Movelist or Test in Game uses it. A kind of mov"
        "e that has no place for a field greys it out.",
    },
    {
        "ov_traits",
        "Character traits shown at the top of the movelist page, one per line. Empty removes them.",
    },
    {
        "ov_name",
        "Display name of the move. A special or hyper keeps one name for all its strengths (the (LP)/(HP) suffix is"
        " added by the page); a target combo's name is shared by every combo row. Empty goes back to the automatic "
        "name.",
    },
    {
        "ov_properties",
        "Extra combat properties of the move, comma separated (Overhead, Throw, Armor...). They are added to the on"
        "es the page detects.",
    },
    {
        "ov_input",
        "The input the measurement harness performs for this move (numpad notation with +, e.g. 236+LP). Empty uses"
        " the move's own command.",
    },
    {
        "ov_distance",
        "Where the harness puts the dummy: close, or mid (centre of the screen). Empty keeps the automatic choice.",
    },
    {
        "ov_setup",
        "Measure setup tokens, comma separated: close, mid, left, air:N, gauge:N, charge_back:N, pre:<input>|<frame"
        "s or wait_act>, form:<id> (the character first changes to that form, for example form:dark), non_attack, s"
        "kip. Empty uses the automatic recipe.",
    },
    {
        "ov_non_attack",
        "The move has no hitbox (a warp, a buff): the page measures the time until P1 can act again instead of star"
        "tup and active frames.",
    },
    {
        "ov_attack",
        "Force the move to be measured as an attack although the data shows no hitbox (cancels an automatic non-att"
        "ack).",
    },
    {
        "ov_skip",
        "The game never starts this move: the page lists it as unused and does not measure it.",
    },
    {
        "assist_offset",
        "Entry offset: dots (signed) added to the assist's x position when it is called in, before it slides in fro"
        "m 640 dots away over 21 frames. The sign is mirrored when it faces the other way, and the offset is skippe"
        "d when it is against the wall on that side. One value per character and pl_personal (3 per character).\n"
        "Read by: src/pl_act.c:pl_assist_in_set (change_in_ofs_tbl in src/chrdef.c).",
    },
    {
        "timer_frames",
        "Length in frames of the timer or install this move sets with Timer_Gauge_Set (the number in the source).\n"
        "Read by: src/gauge.c:Timer_Gauge_Set shows the timer as a gauge (it keeps the pointer); the move's own cod"
        "e in src/s_plXX.c sets and counts it.",
    },
    {
        "btn_new_attack",
        "Adds a new HIT_DATA row (damage 10, hitstop 10, hit spark 1, hit sound 6) in the first empty row from 0x12"
        " up, or appends one, and selects it. A row only matters once a move uses it: a work's atck_no picks the ro"
        "w (docs/HOW_THE_GAME_WORKS.md), set by the character's code or by a frame's flag1.",
    },
    {
        "btn_save",
        "Writes this character's data/char_XX.c, frame_boxXX.c, hit_XX.c and hit_dtXX.c, the src/ files with staged"
        " edits (cancel rules, bounce rules, whiff meter, assists, timers), the movelist page edits, and patches po"
        "rts/build-dist/disc/PLXX_DAT.BIN, after a pre-save backup. Edits to src/ only reach the game after Rebuild"
        " EXE.",
    },
    {
        "btn_reload",
        "Loads this character again from the files on disk. With unsaved edits it asks first: keep them as a draft "
        "(they come back after the load, except those whose files changed outside the editor) or discard them.",
    },
    {
        "btn_rebuild",
        "Runs the PC port build (cmake --build ports/build, then cmake --install into ports/build-dist), so edits t"
        "o src/*.c reach mvc2dc.exe. Data edits already reach it through PLXX_DAT.BIN.",
    },
    {
        "btn_git",
        "Opens a dialog that groups the changed files into commits, shows the diff and commits the files you tick w"
        "ith your message.",
    },
    {
        "btn_backups",
        "Opens the list of backups the editor made before each Save, with a button to make one by hand and to resto"
        "re the original or a snapshot.",
    },
    {
        "btn_center",
        "Puts the middle of the frame's sprite in the middle of the canvas (without a sprite: the origin 45% across, 7"
        "8% down), and the view follows resizes and zooms again until the next pan. Key: Ctrl+0 (canvas focused). The"
        " right or middle mouse button drags the view.",
    },
    {
        "canvas",
        "The frame as the game draws it, with its boxes over it. Left button: click a box to select its slot (click "
        "the selected box again, without dragging, to take the next box under the pointer), drag its edges or corner"
        "s to resize or move it (a shared FrameBox is cloned first when 'Clone shared' is on). With several frames "
        "selected on the strip and Edit > Edit Selected Frames Together on, the drag (like the arrow keys and the box"
        " form's numbers) changes the slot's box on every selected frame by the same amount, as one undo step. Right"
        " or middle button: pan the view. Wheel: zoom in or out. The top-left corner shows the pointer's X and Y in dots (as the box"
        " form gives them) and the box a click there takes, with (+N) for the other boxes under it.",
    },
    {
        "layer_atk",
        "Show or hide the frame's attack box (atck_box, the first attack hitbox of its FrameBox row).",
    },
    {
        "layer_atk2",
        "Show or hide atck_box2, the FrameBox row's second attack box. With bit 0x8000 set it is a throw range or p"
        "roximity box, not a hitbox.",
    },
    {
        "layer_body0",
        "Show or hide body_box0, the first of the four body (hurt) boxes of the FrameBox row.",
    },
    {
        "layer_body1",
        "Show or hide body_box1, the second of the four body (hurt) boxes of the FrameBox row.",
    },
    {
        "layer_body2",
        "Show or hide body_box2, the third of the four body (hurt) boxes of the FrameBox row.",
    },
    {
        "layer_body3",
        "Show or hide body_box3, the fourth body (hurt) box. Its bits 0x6000 hold a type (see Body3 Type).",
    },
    {
        "layer_catch_box",
        "Show or hide catch_box, the FrameBox row's box for being thrown.",
    },
    {
        "layer_push_box",
        "Show or hide the push box, the body's box from the global push box rows 252..255 (stand, crouch, air, down"
        ").",
    },
    {
        "hb_add",
        "Gives the selected slot a new box row in the HIT_BOX table (an attack box x -40, half-w 28, y -55, half-h "
        "22; any other slot 0, 26, -50, 30). With Clone Shared on Edit on, a FrameBox that any other frame names is "
        "cloned first, so only this frame gets the box. Not for the push box.",
    },
    {
        "hb_remove",
        "Empties the selected slot of this frame's FrameBox (the slot becomes 0). The box row itself stays in the t"
        "able. With Clone Shared on Edit on, a FrameBox that any other frame names is cloned first, so only this "
        "frame loses the box. Not for the push box.",
    },
    {
        "hb_clone",
        "Copies this frame's FrameBox row into a new row and points the frame at the copy, so the boxes of other fr"
        "ames that share the row are not touched.",
    },
    {
        "hb_share_info",
        "How many frames outside the strip's selection name this frame's FrameBox row, and how many FrameBox rows use "
        "the selected HitBox row (counted from the character's data). A higher count means an edit reaches more "
        "frames, unless Clone Shared on Edit clones the row first.",
    },
    {
        "hb_slot_note",
        "A note on the selected slot: what it is for and, for a throw box, why it is not counted as an attack.",
    },
    {
        "hb_lift_note",
        "Appears when the game would not read the lift from this frame: it reads it only from the first frame of a "
        "held animation (group 16), and through the low 8 bits of that frame's FrameBox row number.",
    },
    {
        "btn_first",
        "Jump to the first animation frame of the state.",
    },
    {
        "btn_prev_frame",
        "Go back one animation frame (one CG_FRAME row).",
    },
    {
        "btn_prev_tick",
        "Go back one tick (one game frame, 1/60 s) inside the animation.",
    },
    {
        "btn_play",
        "Plays or pauses the animation at the chosen speed.",
    },
    {
        "btn_next_tick",
        "Go forward one tick (one game frame, 1/60 s).",
    },
    {
        "btn_next_frame",
        "Go forward one animation frame (one CG_FRAME row).",
    },
    {
        "btn_last",
        "Jump to the last animation frame of the state.",
    },
    {
        "loop",
        "When on, Play starts again from the first frame after the last one.",
    },
    {
        "speed",
        "Playback speed multiplier (1.0 = 60 ticks per second). The buttons, the number and the slider all set it.",
    },
    {
        "frame_status",
        "Step n/N: the animation frame shown and how many frames the state has. Step tick a/b: the tick inside that"
        " frame and its duration (cg_ctr; HOLD marks a frame stored as 255, which counts to 0 and so lasts 255 tick"
        "s). Total t/T F: the tick since the state began and the state's length in ticks.",
    },
    {
        "timing_summary",
        "Startup, active, recovery and total frames of this state, computed from the frames' boxes and ATK/ATE flag"
        "s (the same rules as the movelist), plus invulnerability when the state has frames without a body box.",
    },
    {
        "fr_flag1_label",
        "flag1 as an attack number: the same value read as an atck_no (see the flag1 field).",
    },
    {
        "btn_dup_frame",
        "Inserts a copy of the selected frame right after it, in this state's animation.",
    },
    {
        "btn_del_frame",
        "Removes the selected frame from the state's animation. The last remaining frame cannot be deleted.",
    },
    {
        "move_timing",
        "The selected Move's states in order with their summed frame counts (effect states are not counted), and ti"
        "mers started by its code.",
    },
    {
        "move_notes",
        "Notes the editor found on the selected Move, such as what it is shared with.",
    },
    {
        "state_speed",
        "Scales the durations (cg_ctr) of the frames of the selected state: -25%, -1F, +1F, +25%. Hold frames (255)"
        " are left alone.",
    },
    {
        "live_st",
        "Startup: ticks before the first active frame, [C] from the data, [M] as measured.",
    },
    {
        "live_act",
        "Active: how many ticks the attack hits, [C] from the data, [M] as measured.",
    },
    {
        "live_rec",
        "Recovery: ticks after the last active frame until the character can act, [C] from the data, [M] as measure"
        "d.",
    },
    {
        "live_hit",
        "Advantage on hit, in frames (+ means the attacker acts first).",
    },
    {
        "live_blk",
        "Advantage on block, in frames (+ means the attacker acts first).",
    },
    {
        "live_row_c",
        "[C]: the move's frame data computed by the editor from the data in memory (your edits included).",
    },
    {
        "live_row_m",
        "[M]: the frame data the headless harness measured in the game (tools/movelist_measured/char_XX.txt). A col"
        "umn that differs from [C] is highlighted.",
    },
    {
        "live_props",
        "Properties of the move computed from its data (guard height, launch, projectile, invulnerability ...).",
    },
    {
        "live_measured",
        "Status of the measured row: OK, not measured, or why it failed; which columns differ from [C]. Then the measured "
        "outcome against an opponent in the air (vs air) and against one lying down (vs downed), where the move was "
        "measured there and touched him; when the data on show gives another outcome the line says which and turns to "
        "the warning colour.",

    },
    {
        "live_recipe",
        "The recipe the harness used to measure the move: setup, input and guard.",
    },
    {
        "hd_summary",
        "A summary of the selected HIT_DATA row as the editor computes it from the row: damage and chip, guard heig"
        "ht, the reaction on hit, bounce, blockstun and pushback on block, and the meter on hit and whiff.",
    },
    {
        "hd_chip_info",
        "Whether and why the attack does chip damage, computed from the row's flags (A_SPECIAL, A_HYPER, class bits"
        ", NO_CHIP).",
    },
    {
        "hd_meter_info",
        "The hyper combo gauge this row gives the attacker and defender on hit, computed from shc, the attack class"
        " and the damage.",
    },
    {
        "hd_guard_time_eff",
        "The blockstun the game will use: the Blockstun number when it is not 0, else the default for the strength "
        "(18, 14 or 11 frames).",
    },
    {
        "hd_dm_desc",
        "What the selected reaction (dm_no) does, as described in the editor's table.",
    },
    {
        "hd_physics_detail",
        "The launch angle and speed, peak height, hang time and distance of the knock-back, the ground slide and bl"
        "ock pushback, all computed by the editor from vector, power and the reaction. They are an estimate of the "
        "game's physics, not a reading of the game.",
    },
    {
        "hd_block_gain",
        "Meter on block: the editor's note about what a blocked hit gives. The row itself only holds the hit gauge "
        "(Hyper Gauge field).",
    },
    {
        "whiff_sp_label",
        "Which pl_gauge_add call the editor matched to this animation, and what its current amount is.",
    },
    {
        "cancel_status",
        "Which cancels the move's rule in cancel_rules[] (src/pl_com.c) grants: jump, special, hyper.",
    },
    {
        "btn_apply_normals",
        "Stores the four numbers as atck_gauge_tbl in src/pl_act.c (written on Save, in the game after Rebuild EXE)"
        ".",
    },
    {
        "btn_apply_whiff",
        "Stages the number as the pl_gauge_add amount of this move's call in src/s_plXX.c (written on Save, in the "
        "game after Rebuild EXE).",
    },
    {
        "btn_apply_preset",
        "Sets Reaction Type and the knockdown flags (BLACK_COMBO, AERIAL_FINISH, ...) of the chosen preset on this "
        "row.",
    },
    {
        "ov_title",
        "Which move of the movelist page the override fields below belong to.",
    },
    {
        "ov_note",
        "A note on the selected move's override: what the automatic value would be, or why a field is disabled.",
    },
    {
        "status",
        "The editor's last message: what was loaded, staged or saved.",
    },
    {
        "btn_job_cancel",
        "Stop the command running in the background. A measurement stops its game and writes nothing (no results, no "
        "page); Rebuild EXE and Test in Game's temporary build stop cmake's build, which is safe to run again, and the "
        "rebuild stays marked as needed. Disabled once the command can no longer stop safely: while cmake installs, "
        "and once the measurement writes its results.",
    },
    {
        "status_way",
        "The last command could not act; the status line says why. This button takes the way it names (for "
        "example, to the Move workspace, or selects what the command needs) and then runs the command again where "
        "that is safe; a command that edits data waits for you to run it again. Enter presses it while it has "
        "the focus. It goes away at the next status line, command or workspace.",
    },
    {
        "output_pane",
        "Click this heading, or press Enter or Space on it, to open or fold the Output pane. It keeps every status "
        "line with its time, the output of Rebuild EXE and Measure & Update Movelist as they run, and the errors "
        "(in the warning colour; an error opens the pane). The same lines go to backups/move_editor/logs/ (one file "
        "a day). Whether the pane is open is remembered between runs.",
    },
    {
        "output_text",
        "The editor's lines, oldest first, each with the time it was written: status lines, the output of the jobs "
        "as they run, and errors in the warning colour. Read-only.",
    },
    {
        "changes_list",
        "Every unsaved change against the saved files, one line per changed field of a record: the place (the move, "
        "frame and box, the attack row, the rule), the field, the saved value and the new one. A box or box set that "
        "several frames share is one line, with the count of its frames. The tab's title counts the lines. Double "
        "click a line, or press Enter on it, to go to its place. Read-only.",
    },
    {
        "sb_char",
        "The character that is loaded (its ID and name).",
    },
    {
        "sb_dirty",
        "How many kinds of edit are waiting for Save: animation and hit data, source edits (assists, timers), bounc"
        "e rules, cancel rules, whiff meter, movelist page. 'No unsaved changes' when none is. 'from a draft of 14:02' "
        "follows while the unsaved edits came back from a draft (File > Discard Draft puts the saved files back).",
    },
    {
        "sb_version",
        "The mod's version (the VERSION file at the root of the repository).",
    },
    {
        "tree_search",
        "Narrows the move tree. It matches names, inputs (236P), raw names, group and animation numbers (grp04, 4:1"
        "2) and hit row numbers (12 or 0x0c). Esc clears it.",
    },
    {
        "move_tree",
        "Every move and animation of this character, grouped in folders. A move lists the animations it plays and t"
        "he hit rows it uses; click one to show it in the viewer. An item marked with a double arrow is listed by a"
        "nother entry too (a shared animation or hit row). The raw column is the name in the source.",
    },
    {
        "tree_status",
        "How many tree entries and items match the search.",
    },
    {
        "char_hint",
        "The Character workspace edits the per-character rows of the shared tables in src/ (chrmove.c, chrdef.c) an"
        "d the plain numbers in the character's own dash and flight code. Edits are staged like the timers: the uns"
        "aved count includes them, Undo / Redo cover them, Save writes src/ after a backup, and Rebuild EXE makes t"
        "he port use them.",
    },
    {
        "char_jump_summary",
        "Peak height (game units, and in dots) and frames in the air, worked out from the rise speed and gravity in"
        " this row the way the game steps a jump: every frame position += speed, then speed += gravity (a super jum"
        "p switches to its own gravity once the rise is spent). It follows the fields as you type, before Enter. An"
        " air jump is measured from the height it starts at.\n"
        "Read by: src/pl_sub.c:pl_jump_move (the stepping), src/pl_sub.c:jump_spd_from (the first speeds).",
    },
    {
        "char_family",
        "Which take-off code reads this character's air dash row: most characters share the default hop back, and R"
        "ogue, Doom, War Machine, Iron Man, Storm, Magneto, Dhalsim and Blackheart read the columns in their own wa"
        "y. Seven characters run a routine of their own.\n"
        "Read by: src/pl_fly.c:pl_fly_start.",
    },
    {
        "char_shared_note",
        "Numbers every character shares: a sped-up character's jump and walk are multiplied by fixed numbers in the"
        " code. Changing them would change every character, so they are not offered here.\n"
        "Read by: src/pl_sub.c:jump_spd_from (lines 787-790), src/pl_sub.c:pl_walk_spd_set (line 825).",
    },
    {
        "gauge_note",
        "The whiff meter of normals (atck_gauge_tbl in src/pl_act.c) is one table shared by every character: the sa"
        "me four numbers for all of them.",
    },
    {
        "whiff_L",
        "Meter the whiff of a Light normal gives: atck_gauge_tbl[0].\n"
        "Read by: src/pl_act.c:pl_atck_gauge_add (atck_gauge_tbl[nml_level]).",
    },
    {
        "whiff_M",
        "Meter the whiff of a Medium normal gives: atck_gauge_tbl[1].\n"
        "Read by: src/pl_act.c:pl_atck_gauge_add (atck_gauge_tbl[nml_level]).",
    },
    {
        "whiff_H",
        "Meter the whiff of a Heavy normal gives: atck_gauge_tbl[2].\n"
        "Read by: src/pl_act.c:pl_atck_gauge_add (atck_gauge_tbl[nml_level]).",
    },
    {
        "whiff_Ex",
        "Meter the whiff of the extra (fourth) normal gives: atck_gauge_tbl[3].\n"
        "Read by: src/pl_act.c:pl_atck_gauge_add (atck_gauge_tbl[nml_level]).",
    },
    {
        "assist_move",
        "The partner's move when this character is called as an assist in this slot (slot 18, pl_sp_assist; the slo"
        "t is the assist type picked at the select screen), and its strength.\n"
        "Read by: src/s_plXX.c:plXX_sp_assist, run for slot 18 of pl_tbl (docs/HOW_THE_GAME_WORKS.md).",
    },
    {
        "assist_move_2",
        "atck_level of the assist's move: L is 0 and H is 1. Disabled when the source gives no level.\n"
        "Read by: src/s_plXX.c:plXX_sp_assist.",
    },
    {
        "assist_type",
        "The assist type label shown on the select screen (for example Anti-air, Projectile): sel_type_name picked "
        "by sel_glow_step_tbl for this character and slot. It is the select screen's label; the move the partner do"
        "es is set by Assist move.\n"
        "Read by: src/sel_light.c (sel_glow_step_tbl), src/sel_label.c (sel_type_name).",
    },
    {
        "assist_offset_label",
        "Entry offset: dots (signed) added to the assist's x position when it is called in, before it slides in fro"
        "m 640 dots away over 21 frames. The sign is mirrored when it faces the other way, and the offset is skippe"
        "d when it is against the wall on that side. One value per character and pl_personal (3 per character).\n"
        "Read by: src/pl_act.c:pl_assist_in_set (change_in_ofs_tbl in src/chrdef.c).",
    },
    {
        "assist_jump",
        "Selects the assist's move in the Action / State dropdown, so its frames, boxes and hit data show.",
    },
    {
        "thc_move",
        "The hyper this partner does in a team hyper combo (both assist buttons together, slot 17, pl_sp_unison), a"
        "nd its strength. Silver Samurai's third slot picks among several by element.\n"
        "Read by: src/s_plXX.c:plXX_sp_unison, called from src/pl_com.c:pl_v_combi_ck.",
    },
    {
        "thc_move_2",
        "atck_level of the team hyper combo move: L is 0 and H is 1. Disabled when the source gives no level.\n"
        "Read by: src/s_plXX.c:plXX_sp_unison.",
    },
    {
        "thc_jump",
        "Selects this team hyper combo move in the Action / State dropdown.",
    },
    {
        "counter_move",
        "The move this partner does as a variable counter (guard, then back, down-back, down and an assist button; "
        "slot 19, pl_sp_zero). Usually the assist's move; when it is not, it has its own fields.\n"
        "Read by: src/s_plXX.c:plXX_sp_zero, called through src/pl_com.c:pl_vcounter_ck.",
    },
    {
        "counter_move_2",
        "atck_level of the variable counter move: L is 0 and H is 1. Disabled when the source gives no level.\n"
        "Read by: src/s_plXX.c:plXX_sp_zero.",
    },
    {
        "counter_note",
        "This slot's variable counter does the assist's move, so editing Assist move changes it too.",
    },
    {
        "assist_props",
        "Properties of the assist's move as the editor computes them from its data: position, damage, guard height,"
        " launch, projectile, invulnerability. A note says when the saved source does not yet match your staged edi"
        "t.",
    },
    {
        "timer_title",
        "Moves of this character that start a timed power-up or install with Timer_Gauge_Set (the gauge keeps a poi"
        "nter to the timer). Each row shows the move, what the timer is, and the source file:line of the call.",
    },
    {
        "timer_row",
        "A move that starts a timer with Timer_Gauge_Set(pl_w, &timer, no) (include/effect.h): the move, the timer,"
        " and the source file:line of the call.",
    },
    {
        "timer_unit",
        "The timer counts in game frames (60 per second).",
    },
    {
        "timer_unpatchable",
        "The source does not hold a single number for this timer (it is computed or has several lengths), so the ed"
        "itor cannot change it.",
    },
    {
        "proj_block",
        "A shot this move spawns: a work made through its shlXX_YY_set or plsXX_YY_set routine. Read only: the shot is "
        "edited from its fx rows in the move tree.",
    },
    {
        "proj_appears",
        "When the shot appears: the steps of the move whose frame has the spawn flag (0x80), the code that sets the "
        "shot, and the tick the move's preview made it on. The tab builds that preview once when it is shown for the "
        "move (or reads the open Preview whole move window of the move).",
    },
    {
        "proj_anim",
        "The shot's animation states, each with its steps and their ticks: its fx rows, then the states the move's "
        "preview showed the shot in, with the steps it showed (\"seen in the preview\" when the shot has fx rows too). "
        "Without a preview of the shot: the states its code sets with pl_char_set and two numbers; a computed number is "
        "named with its line, without frames.",
    },
    {
        "proj_boxes",
        "The attack boxes of the shot's frames, with their HitBox as the Boxes panel shows it: each step of its fx "
        "states (and of the states its code sets with two numbers) that has one, and each step the preview showed of "
        "the other states.",
    },
    {
        "proj_props",
        "The attack row the shot's states use, the rows its code sets in ew->atck_no (a computed one named with its "
        "line), and the fields of its fighter (master_w) that the shot's code writes, each with the file and line that "
        "writes it.",
    },
    {
        "proj_speed",
        "The shot's movement per tick in the move's preview, from its first work's track: in dots as the canvas "
        "places it (x + toward the way the fighter faces, y + down), the game's own units in brackets; one value when "
        "it never changes, else each value with its ticks (1 = the shot's first tick). Then the lines of the shot's "
        "file that write ew->spd.x and ew->spd.y: a number, a table (a value read from a table of the file), or computed. "
        "A line that sets the speed to one plain number gets a field below; the others are read only.",
    },
    {
        "proj_speed_field",
        "Edits C source: the number this line of the shot's file (src/shlXX_YY.c or plsXX_YY.c) sets its speed to, in "
        "the line's own unit (dots inside DOT_X / DOT_Y, else the game's units); beside it the same speed in dots and "
        "game units a tick, before the shot turns to face its way. Enter or leaving the field stages it (one undo step); "
        "the preview and this tab follow at once. Save writes the file; the game uses it only after Rebuild EXE (Test in "
        "Game builds a temporary game with it). A value a float cannot hold is refused.",
    },
    {
        "proj_speed_shared",
        "The moves whose shot runs this line: the number is one for all of them, so an edit changes each one.",
    },
    {
        "proj_goto",
        "Selects the shot's fx row in the move tree, where the shot is edited.",
    },
    {
        "proj_goto_other",
        "The move's entry has no fx row of this shot: selects a row of the move tree, under another entry, that plays "
        "one of the shot's states (found from the move's preview or from the shot's code).",
    },
    {
        "proj_goto_off",
        "Off: no row of the move tree plays this shot. The move's entry has no fx row of it, and no state the move's "
        "preview showed it in (or its code sets with two numbers) has a row anywhere in the tree.",
    },
    {
        "proj_show",
        "Opens Preview whole move for the selected move.",
    },
    {
        "show_shots",
        "Draws on the canvas the shots of the selected move alive on the tick of the selected frame (the first tick the "
        "move's preview shows that frame), with their attack boxes, placed against the fighter; read-only: a click on "
        "one selects the row of the state it shows. What the preview does not know (a position, the frame) is said on "
        "the canvas, never drawn at a guessed place. On a shot row of the move tree, the shot plays on its own ticks.",
    },
    {
        "show_saved",
        "Draws, dashed and under the boxes, the saved place of every box this frame shows somewhere else now (an "
        "unsaved move or resize), so a drag shows where the box was. Only the shown layers; the ghosts take no click.",
    },
    {
        "balance_doc_on_save",
        "Save writes the changes it saves into the character's file in docs/balance/capcom/ or docs/balance/marvel/ "
        "(made when missing), as done "
        "items ending \"(move editor)\" under the character's heading and the move's item (made when missing). A field "
        "saved again rewrites its line; one back at its first value loses it. The modder's own lines are never "
        "touched. A file the Save makes gets its line in the list of docs/balance/README.md, under Capcom or Marvel. "
        "On by default; the same switch is in the Build menu.",
    },
    {
        "spr_pick",
        "Opens the Sprites workspace on this frame's sprite, picked: every sprite of the character as a thumbnail, the "
        "new ones (made by the sprite tools) first. A click previews one with this frame's boxes; a double click, Enter "
        "or Use for Frame sets it here as one undo step. Ctrl+6 opens the workspace too.",
    },
    {
        "spr_grid",
        "Every sprite of the character with its number: the new ones (from the recipe's base_sprites on, "
        "data/sprites/char_XX.txt) under New, then the rest in number order. A click picks a sprite and previews it; it "
        "changes nothing. A double click or Enter sets it on the frame on show in the Move workspace, Escape goes back, "
        "the arrow keys move the pick. Thumbnails are made for the rows on show and follow the palette and form.",
    },
    {
        "spr_goto",
        "Type a sprite number and press Enter (or Go): the grid scrolls to it and picks it.",
    },
    {
        "spr_use",
        "Sets the picked sprite on the frame on show in the Move workspace, through the frame form's Sprite field (its "
        "range check, one undo step named 'set sprite N'), then shows the Move workspace. Only that frame changes, even "
        "with a range of frames selected on the strip and Edit Selected Frames Together on: each frame of an animation "
        "has its own sprite. Double click and Enter do the same.",
    },
    {
        "spr_back",
        "Back to the Move workspace with nothing changed (Escape on the grid does the same).",
    },
    {
        "spr_preview",
        "The picked sprite, large, with the boxes of the frame on show in the Move workspace drawn in the canvas's "
        "colours (the layers the canvas shows), at the largest zoom from 1 to 8 at which all of it fits. It faces as "
        "the canvas does. Nothing is written until Use for Frame.",
    },
    {
        "spr_target",
        "The frame Use for Frame sets: the frame on show in the Move workspace (its state, its place in the state and "
        "the sprite it has now). With no frame on show the grid only browses.",
    },
    {
        "spr_note",
        "Why there is no grid: the character has no sprite archive, or the Move workspace shows a shot (whose frames "
        "are not the fighter's).",
    },
};

const char *const TOOLTIP_FIELD_KEYS[] = {
    "char", "palette", "form", "category", "action", "move", "live_cm", "frame_group", "version", "sync_toggle",
    "atck", "undo", "redo", "discard_action", "test_in_game", "push_edits_to_game", "measure_movelist", "measure_whole", "measure_chain", "update_ml_on_save",
    "zoom",
    "aspect_43", "face_right", "traj", "ai_range", "clone_shared", "hb_slot", "hb_throw_prox", "timeline", "hb_id",
    "hb_throw", "hb_body3", "hb_lift_on", "hb_lift", "hb_x", "hb_w", "hb_y", "hb_h", "hb_push", "fr_ctr", "fr_spr",
    "fr_box", "fr_atk", "fr_ate", "fr_ng", "fr_flag1", "fr_se", "sound_name", "sound_play", "sound_rename", "sound_rename_entry", "sound_rename_save", "fr_zoom", "fr_prio", "fr_shadow", "fr_prm",
    "fr_type", "fr_spawn", "fr_flag1_jump", "fr_flag2", "fr_rival", "hd_comment", "hd_damage", "hd_special",
    "hd_hyper", "hd_cls40", "hd_cls80", "hd_no_chip", "hd_no_scale", "hd_no_combo", "hd_no_ko", "hd_shc",
    "hd_shc_nogauge", "whiff_normal", "whiff_sp", "hd_guard", "hd_strength", "hd_k_low", "hd_k_back_max",
    "hd_element", "hd_hit_stop", "hd_guard_time", "hd_sandbag", "hd_sleep", "hd_catch_ng", "hd_piyo", "hd_hit_cnt",
    "hd_jug", "hd_abyss_jug", "hd_kd_preset", "hd_dm_no", "hd_black_combo", "hd_aerial_fin", "hd_fly_screen",
    "hd_no_vec", "hd_no_zu", "hd_pull", "hd_no_weight", "hd_power", "hd_vector", "hd_bounce_prop", "hd_bounce_air",
    "hd_bounce_nofly", "hd_bounce_height", "hd_air_level", "hd_air_on", "hd_air_down", "hd_air_launch", "hd_air_vector",
    "hd_air_power", "hd_ground_level", "hd_ground_on", "hd_ground_down", "hd_ground_launch", "hd_ground_vector",
    "hd_ground_power", "cancel_jump", "cancel_special", "cancel_hyper", "cancel_separate", "rbeat_default",
    "rbeat_on", "rbeat_pct", "chains_on", "from_src", "rbeat_status", "from_status", "btn_from_add",
    "btn_from_remove",
    "pds_status", "pds_exempt", "pds_group", "pds_free_uses", "btn_pds_share", "btn_pds_split", "pds_install",
    "hd_mark", "hd_se",
    "hd_score", "hd_range", "hd_cpu_ans", "hd_rbox1", "hd_rbox2", "hd_unk13", "hd_unk15", "hd_unk1a0", "hd_unk1a1",
    "assist_panel", "ml_table", "attack_table", "btn_goto_move", "used_by", "btn_attack_scale", "btn_attack_copy",
    "btn_attack_paste", "batch_column", "batch_percent", "batch_set", "batch_preview", "batch_fields", "batch_apply",
    "override_panel", "ov_traits", "ov_name",
    "ov_properties", "ov_input", "ov_distance",
    "ov_setup", "ov_non_attack", "ov_attack", "ov_skip", "assist_offset", "timer_frames", "btn_new_attack",
    "btn_save", "btn_reload", "btn_rebuild", "btn_git", "btn_backups", "btn_center", "canvas", "layer_atk",
    "layer_atk2", "layer_body0", "layer_body1", "layer_body2", "layer_body3", "layer_catch_box", "layer_push_box",
    "hb_add", "hb_remove", "hb_clone", "hb_share_info", "hb_slot_note", "hb_lift_note", "btn_first", "btn_prev_frame",
    "btn_prev_tick", "btn_play", "btn_next_tick", "btn_next_frame", "btn_last", "loop", "speed", "frame_status",
    "timing_summary", "fr_flag1_label", "btn_dup_frame", "btn_del_frame", "move_timing", "move_notes", "state_speed",
    "live_st", "live_act", "live_rec", "live_hit", "live_blk", "live_row_c", "live_row_m", "live_props",
    "live_measured", "live_recipe", "hd_summary", "hd_chip_info", "hd_meter_info", "hd_guard_time_eff", "hd_dm_desc",
    "hd_physics_detail", "hd_block_gain", "whiff_sp_label", "cancel_status", "btn_apply_normals", "btn_apply_whiff",
    "btn_apply_preset", "ov_title", "ov_note", "status", "btn_job_cancel", "status_way", "output_pane", "output_text", "changes_list", "sb_char", "sb_dirty", "sb_version", "tree_search",
    "move_tree", "tree_status", "char_hint", "char_jump_summary", "char_family", "char_shared_note", "gauge_note",
    "whiff_L", "whiff_M", "whiff_H", "whiff_Ex", "assist_move", "assist_move_2", "assist_type", "assist_offset_label",
    "assist_jump", "thc_move", "thc_move_2", "thc_jump", "counter_move", "counter_move_2", "counter_note",
    "assist_props", "timer_title", "timer_row", "timer_unit", "timer_unpatchable",
    "proj_block", "proj_appears", "proj_anim", "proj_boxes", "proj_props", "proj_speed", "proj_speed_field",
    "proj_speed_shared", "proj_goto", "proj_goto_other", "proj_goto_off", "proj_show", "show_shots", "show_saved", "balance_doc_on_save",
    "spr_pick", "spr_grid", "spr_goto", "spr_use", "spr_back", "spr_preview", "spr_target", "spr_note",
};
const size_t TOOLTIP_N_FIELDS = sizeof TOOLTIP_FIELD_KEYS / sizeof *TOOLTIP_FIELD_KEYS;

const TooltipPair TOOLTIP_TEXT_TIPS[] = {
    {"Character:", "char"},
    {"Palette:", "palette"},
    {"Form:", "form"},
    {"Category:", "category"},
    {"Action / State:", "action"},
    {"Move:", "move"},
    {"Version:", "version"},
    {"Move Hit Data (atck_no):", "atck"},
    {"Hit row:", "atck"},
    {"Find:", "tree_search"},
    {"+ New Attack", "btn_new_attack"},
    {"Save (C + BIN + Backup)", "btn_save"},
    {"Save", "btn_save"},
    {"Reload", "btn_reload"},
    {"Rebuild EXE", "btn_rebuild"},
    {"Git Commit...", "btn_git"},
    {"Backups / Restore...", "btn_backups"},
    {"Zoom:", "zoom"},
    {"Center View", "btn_center"},
    {"Slot:", "hb_slot"},
    {"Add Box", "hb_add"},
    {"Remove Box", "hb_remove"},
    {"Clone FrameBox", "hb_clone"},
    {"HitBox ID:", "hb_id"},
    {"Throw Box (0x8000)", "hb_throw"},
    {"Body3 Type:", "hb_body3"},
    {"Turned lift", "hb_lift_on"},
    {"Lift:", "hb_lift"},
    {"X:", "hb_x"},
    {"Half-W:", "hb_w"},
    {"Y:", "hb_y"},
    {"Half-H:", "hb_h"},
    {"Push Stance:", "hb_push"},
    {"|<", "btn_first"},
    {"< Frame", "btn_prev_frame"},
    {"< Tick", "btn_prev_tick"},
    {"Play", "btn_play"},
    {"Pause", "btn_play"},
    {"Tick >", "btn_next_tick"},
    {"Frame >", "btn_next_frame"},
    {">|", "btn_last"},
    {"Loop", "loop"},
    {"Speed:", "speed"},
    {"0.1x", "speed"},
    {"0.25x", "speed"},
    {"0.5x", "speed"},
    {"1.0x", "speed"},
    {"2.0x", "speed"},
    {"Duration (ctr):", "fr_ctr"},
    {"Sprite:", "fr_spr"},
    {"FrameBox:", "fr_box"},
    {"flag1:", "fr_flag1"},
    {"se:", "fr_se"},
    {"zoom:", "fr_zoom"},
    {"prio:", "fr_prio"},
    {"shadow:", "fr_shadow"},
    {"ATK", "fr_atk"},
    {"ATE", "fr_ate"},
    {"NG", "fr_ng"},
    {"prm:", "fr_prm"},
    {"type:", "fr_type"},
    {"flag2:", "fr_flag2"},
    {"rival:", "fr_rival"},
    {"Duplicate Frame", "btn_dup_frame"},
    {"Delete Frame", "btn_del_frame"},
    {"State Speed:", "state_speed"},
    {"st", "live_st"},
    {"act", "live_act"},
    {"rec", "live_rec"},
    {"hit", "live_hit"},
    {"blk", "live_blk"},
    {"[C]", "live_row_c"},
    {"[M]", "live_row_m"},
    {"Name / Note:", "hd_comment"},
    {"L:", "whiff_L"},
    {"M:", "whiff_M"},
    {"H:", "whiff_H"},
    {"Ex:", "whiff_Ex"},
    {"Apply Normals", "btn_apply_normals"},
    {"Go to Move", "btn_goto_move"},
    {"Scale Column...", "btn_attack_scale"},
    {"Copy Row Values", "btn_attack_copy"},
    {"Paste Row Values...", "btn_attack_paste"},
    {"Update pl_gauge_add", "btn_apply_whiff"},
    {"Apply Preset", "btn_apply_preset"},
    {"Add From", "btn_from_add"},
    {"Remove From", "btn_from_remove"},
    {"Share Move Group", "btn_pds_share"},
    {"Split Versions", "btn_pds_split"},
    {"Guard:", "hd_guard"},
    {"Strength:", "hd_strength"},
    {"Element:", "hd_element"},
    {"Knockdown Preset:", "hd_kd_preset"},
    {"Reaction Type:", "hd_dm_no"},
    {"Bounce Property:", "hd_bounce_prop"},
    {"Bounce Height:", "hd_bounce_height"},
    {"Assist move:", "assist_move"},
    {"Type:", "assist_type"},
    {"Entry offset:", "assist_offset_label"},
    {"THC hyper:", "thc_move"},
    {"Counter:", "counter_move"},
    {"Jump to Assist Move", "assist_jump"},
    {"Jump to THC Hyper", "thc_jump"},
    {"same move as the assist (changes with it)", "counter_note"},
    {"(not the assist's move: edited on its own)", "counter_note"},
    {"Timers & installs (Timer_Gauge_Set)", "timer_title"},
    {"frames", "timer_unit"},
    {"no single number to edit in the source", "timer_unpatchable"},
    {"Traits:", "ov_traits"},
    {"Name:", "ov_name"},
    {"Properties:", "ov_properties"},
    {"Measure input:", "ov_input"},
    {"Distance:", "ov_distance"},
    {"Setup:", "ov_setup"},
};
const size_t TOOLTIP_N_TEXT_TIPS = sizeof TOOLTIP_TEXT_TIPS / sizeof *TOOLTIP_TEXT_TIPS;

const TooltipPair TOOLTIP_PREFIX_TIPS[] = {
    {"THC hyper ", "thc_move"},
    {"Props:", "assist_props"},
    {"On Block Gain", "hd_block_gain"},
    {"Chip:", "hd_chip_info"},
    {"Effective:", "hd_guard_time_eff"},
    {"Normal uses ", "whiff_sp_label"},
    {"PDS:", "pds_status"},
    {"Exempt Install", "pds_install"},
};
const size_t TOOLTIP_N_PREFIX_TIPS = sizeof TOOLTIP_PREFIX_TIPS / sizeof *TOOLTIP_PREFIX_TIPS;

const TooltipPair TOOLTIP_VAR_ALIASES[] = {
    {"hb_slot_disp", "hb_slot"},
    {"show_traj", "traj"},
    {"show_range", "ai_range"},
    {"sync_action_hit", "sync_toggle"},
    {"update_ml", "update_ml_on_save"},
    {"balance_doc", "balance_doc_on_save"},
    {"flag1_text", "fr_flag1_jump"},
    {"bounce_prop", "hd_bounce_prop"},
    {"hd_sandbag_time", "hd_sandbag"},
    {"hd_sleep_time", "hd_sleep"},
    {"whiff_sp_amt", "whiff_sp"},
};
const size_t TOOLTIP_N_VAR_ALIASES = sizeof TOOLTIP_VAR_ALIASES / sizeof *TOOLTIP_VAR_ALIASES;

const char *const TOOLTIP_UNKNOWN_FIELDS[] = {
    "hd_unk13", "hd_unk15", "hd_range", "hd_score",
};
const size_t TOOLTIP_N_UNKNOWN_FIELDS = sizeof TOOLTIP_UNKNOWN_FIELDS / sizeof *TOOLTIP_UNKNOWN_FIELDS;

const char *tooltip_field(const char *key)
{
    if (!key) return NULL;
    for (size_t i = 0; i < TOOLTIP_N_FIELDS; i++) {
        if (!strcmp(FIELD_TOOLTIPS[i].key, key)) return FIELD_TOOLTIPS[i].value;
    }
    return NULL;
}

bool tooltip_field_unknown(const char *key)
{
    if (!key) return false;
    for (size_t i = 0; i < TOOLTIP_N_UNKNOWN_FIELDS; i++) {
        if (!strcmp(TOOLTIP_UNKNOWN_FIELDS[i], key)) return true;
    }
    return false;
}
