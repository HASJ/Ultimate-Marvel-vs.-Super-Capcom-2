# Ryu

- [] He should be able to aim his Shinkuu Hadoken hyper, both grounded and airborne versions.
  - [] From the ground, homing at the opponent and aim forward, up, up/left, up/right and steer for its duration by holding left/right
  - [] While airborne, homing at the opponent and aim at all 8 directions with steering
  - [-] New animations
- [] Should have the best Hadoken of the three (Ryu, Ken, Akuma)
  - LP.Hadoken is now two hits
    - On block, the first hit pushes the opponent just enough so that the projectile persists until its second hit
  - HP.Hadoken is now three hits
    - Unless the opponent pushblocks, Ryu is on enough frame advantage to continue his pressure even after 2lk 2mk 236hp
    - On hit, Ryu has enough time after 236hp to dash into the opponent and continue his combo
- Shin Shoryuken
  - [x] A dash that strikes an object always goes into the rush: before, what was next to the object in memory could make it count as armoured (`shin_shouryu_dash`, `src/s_pl00.c`)
- Jodan Sokuto Geri
  - New move 41236K
  - Animation can be taken from SF3 or SF5 and then adapted to MvC2's artstyle
  - LK causes a wall bounce on hit
  - HK causes a wall splat and the enemy starts sliding down the wall after a few frames, still allowing Ryu to continue his combo
    - Wall splat only against airborne opponents
