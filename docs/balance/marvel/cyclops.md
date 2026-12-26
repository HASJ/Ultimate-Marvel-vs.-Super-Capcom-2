# Cyclops

- Super Optic Blast (236KK)
  - [x] The beam opens on the nearest of its 16 directions to the opponent, the same from both sides. From the right side it used to open one step (22.5 degrees) lower than from the left on most opponents who were not level with it (`super_start`, `src/s_pl06.c`)
    - It changes the opening of a known combo (GameFAQs 8167, o7): from the right side the beam used to open two steps down on a lying opponent close by and hit him on the floor; now it opens one step down, as it always did from the left, and passes over him. The stick still turns it down, from both sides alike
    - Done in the air, the opening aim changes on both sides. From the right side it can now pass over a standing opponent at mid distance where it used to hit him (seen 150 to 180 units away, early in the jump), and from the left side it now hits in places where it used to pass over him
