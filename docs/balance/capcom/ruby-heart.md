# Ruby Heart

- [] Gamma assist
  - [x] The power-up meets fighters only: a team-mate's effect with a body no longer takes it (`hit_ck_side`, `src/hit.c`)
  - [] Make it buff the characteristic that the active character lacks the most, which can be buffed up to three times and lasts 10 seconds but the timer does not restart once the buff reaches level 3, having to start at level 0 once its timer is up
    - [] Speed boost
      - Zangief, Hulk, Juggernaut, Colossus and other slow chars
      - Level 1 buff = 0f startup + -1f recovery + 15% movement speed
      - Level 2 buff = -1f startup + -2f recovery + 25% movement speed
      - Level 3 buff = -2f startup + -3f recovery + 35% movement speed
    - [] Defense boost
      - Zoners or low health characters, such as Blackheart, Strider, Magneto, Dhalsim, etc.
    - [] Damage boost
      - Everyone else
      - Level 1 = +10% damage
      - Level 2 = +25% damage
      - Level 3 = +40% damage
- [] Beta assist
  - [] Make it function more consistently in the corner
