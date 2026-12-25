MVC2ML 1
CHAR	38	Captain Commando	full
ASSIST	alpha	Captain Fire (H)	Ground	Captain Sword	Pos:+96,Dmg:16,Mid,KD
ASSIST	beta	Captain Corridor (H)	Anti-air	Captain Sword	Pos:-48,Dmg:22,Mid,Launch,Invuln:1-9F
ASSIST	gamma	Hoover Missile (H)	Projectile	Captain Sword	Pos:-48,Dmg:22; Projectile; one homing missile; Hoover can be hit until it ends
TRAIT	Captain Fire is a flame shot; the air version is a separate shot, and he cannot throw another until a short timer runs out.
TRAIT	Captain Corridor is invulnerable at the start: 1-7F with the light punch, 1-9F with the heavy one. Once it hits (not on guard) a super jump input cancels it into a super jump, and up alone into a jump.
TRAIT	Commando Strike calls a helper as an assist is called: Sho with 236LK, Genity with 236HK, and Hoover, who fires a homing missile, with 22K: slow with LK, fast with HK.
TRAIT	Commando Strike frees Commando at once (it cancels the normal it cuts into) and he poses only if he stands still; every call flashes his whole body white. In the air Sho and Genity are 896 in place of 236. Every call costs 50% of a gauge level, and each helper comes only once until all of them have left.
TRAIT	Called in the air, Sho dives from above and slashes as he nears the opponent, even at super jump height (during a special move he starts closer so Captain Kick combos into 896LK) and Genity comes spinning down from the top of the screen right onto the opponent; on the ground Genity crosses the screen fast. Hoover's slow missile takes three hits to stop.
TRAIT	Captain Squad shares the Commando Strike chain. With 22LP, Sho jumps in from the rear screen edge and throws from the rear corner on a ground call or from directly below Commando on an air call. His spinning shuriken is aimed at the opponent when thrown and flies in a straight line, without homing. It holds on hit, then explodes for a soft knockdown. With 22HP, Genity comes in spinning from the rear screen edge and homes in from the rear corner in a rising arc that hits only airborne opponents. With 22LP+HP, Hoover fires upward for up to 30 frames or until the third hit.
TRAIT	Sho's slash causes a high ground bounce, which each of its three hits keeps. Captain Storm is a rush that hits up to five times; Captain Sword's blade holds the opponent it has hit as it swings down, and its last hit, which also lifts an opponent lying down, sends them off the screen into a hard knockdown.
TRAIT	In the air, 6+HP aims his heavy electric punch forward and 8+HP or 9+HP aims it diagonally up; both share jumping HP's startup.
TRAIT	In the air, 214P is Captain Fire aimed down: 25 degrees with LP and 35 with HP, his body turned with the flame. It shares the air Captain Fire's one use a jump.
TRAIT	Captain Kick leaves him free in the air when it ends: after HK, which goes higher, he can attack on the way down; after LK he can only guard until he lands. In the air, 214K is a diving Captain Kick, once a jump and never after the ground one: with LK he is free as soon as its last hit lands; with HK the last hit bounces the opponent off the wall and he lands in a longer recovery.
TRAIT	The second hit of ground 214HK passes over a grounded opponent the first hit has not touched if he crouches, or if he stands and is not large (Zangief, Hulk, Juggernaut, Colossus, Sentinel, Blackheart, Thanos). In the air anyone is hit.
TRAIT	His gamma assist calls Hoover, who lands behind him and fires the fast homing missile; Commando stays until it is out. Hitting Hoover, before or after he fires, stops the missile.
TRAIT	5HP steps forward and 5HK hops forward.
MOVE	NORM	Stand LP	5LP	3	4	6	+2	+1	M	
MOVE	NORM	Stand MP	5MP	6	2	21	-4	-9	M	Calc:Act
MOVE	NORM	Stand HP	5HP	12	8	28	Launch	-18	M	
MOVE	NORM	Stand LK	5LK	4	2	12	-2	-3	M	
MOVE	NORM	Stand MK	5MK	7	6	21	-2	-7	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	11	4	39	Launch	-25	M	
MOVE	NORM	Crouch LP	2LP	4	3	9	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	7	4	23	Launch	-11	M	Launcher,Calc:Act
MOVE	NORM	Crouch HP	2HP	9	8	25	-8	-15	M	
MOVE	NORM	Crouch LK	2LK	6	2	12	-2	-3	M	Low
MOVE	NORM	Crouch MK	2MK	8	6	12	+3	-2	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	10	4	22	KD	-4	M	Low
MOVE	NORM	Jump LP	j.LP	3	10	12	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	11	8	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	8	18	+18	+13	M	Overhead
MOVE	NORM	Jump LK	j.LK	3	10	4	+10	+9	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	9	10	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	9	10	+23	+16	M	Overhead,AirFin
MOVE	CMD	Jump Forward HP	j.6HP	9	8	18	+18	+13	M	Overhead
MOVE	CMD	Jump Up / Up-Forward HP	j.8HP	9	8	18	+18	+13	M	Overhead
MOVE	SPEC	Captain Fire (LP)	236+LP	16	1	25	Launch	+0	M	Projectile
MOVE	SPEC	Captain Fire (HP)	236+HP	16	1	25	KD	+0	M	Soft KD,Projectile
MOVE	SPEC	Captain Fire (air) (LP)	air 236+LP	16	1	25	Launch	-	M	Projectile
MOVE	SPEC	Captain Fire (air) (HP)	air 236+HP	16	1	25	Launch	-	M	Projectile
MOVE	SPEC	Captain Corridor (LP)	214+LP	12	1	51	Launch	-34	M	Invuln:1-7F
MOVE	SPEC	Captain Corridor (HP)	214+HP	14	1	59	Launch	-42	M	Invuln:1-9F
MOVE	SPEC	Commando Strike: Sho or Genity	236+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike: Hoover	22+K	-	-	-	-	-	-	
MOVE	SPEC	Captain Squad: Sho (Shurikens) or Genity (Rising Arc)	22+P	-	-	-	-	-	-	
MOVE	SPEC	Captain Squad: Hoover (Flamethrower)	22+LP+HP	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Sho or Genity	air 896+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Hoover	air 22+K	-	-	-	-	-	-	
MOVE	SPEC	Captain Squad (air): Sho (Shurikens) or Genity (Rising Arc)	air 22+P	-	-	-	-	-	-	
MOVE	SPEC	Captain Squad (air): Hoover (Flamethrower)	air 22+LP+HP	-	-	-	-	-	-	
MOVE	SPEC	Captain Fire (air, aimed down) (LP)	air 214+LP	-	-	-	-	-	-	Projectile
MOVE	SPEC	Captain Fire (air, aimed down) (HP)	air 214+HP	-	-	-	-	-	-	Projectile
MOVE	SPEC	Captain Kick (air) (LK)	air 214+LK	3	18(11)	3	KD	+10	M	
MOVE	SPEC	Captain Kick (air) (HK)	air 214+HK	3	22(13)	21	KD	-3	M	
MOVE	SPEC	Captain Kick (LK)	214+LK	7	22(13)	4	KD	+6	M	
MOVE	SPEC	Captain Kick (HK)	214+HK	7	24(15)	4	KD	+4	M	
MOVE	HYPER	Captain Sword	236+PP	22	-	-	HKD	-33	M	
MOVE	HYPER	Captain Storm	236+KK	17	10	39	HKD	-31	M	Calc:Rec
