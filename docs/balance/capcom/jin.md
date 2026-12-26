# Jin

- [x] Blodia Punch
  - [x] The beam can be guarded by a fighter standing behind an assist it hits: a guard started before it no longer ends between the beam's hits. The hits and their timing did not change (`shl37_02_run`, `src/shl37_02.c`)
- [x] Saotome Shine
  - [x] It starts at 69 vitality or less, 34.7% of the bar as in the original game. It started at 50, a quarter of the 200 bar (`pl37_main`, `src/s_pl37.c`)
- [x] Taunt
  - [x] Its last level, the one with the flame that hits, lasts 60 frames, then the taunt ends even while the player mashes. It went on for as long as the mashing did and hit every 40 frames in the corner (`chouhatsu_charge`, `src/s_pl37.c`)
