MVC2ML 1
CHAR	38	Captain Commando	full
ASSIST	alpha	Captain Fire (H)	Ground	Captain Sword	Pos:+96,Dmg:16,Mid,KD
ASSIST	beta	Captain Corridor (H)	Anti-air	Captain Sword	Pos:-48,Dmg:22,Mid,Launch,Invuln:1-9F
ASSIST	gamma	Captain Kick (H)	Expansion	Captain Sword	Pos:+80,Dmg:6,Mid,Launch
TRAIT	Captain Fire is a flame shot; the air version is a separate shot, and he cannot throw another until a short timer runs out.
TRAIT	Captain Corridor is invulnerable at the start: 1-7F with the light punch, 1-9F with the heavy one. Once it hits (not on guard) a super jump input cancels it into a super jump, and up alone into a jump.
TRAIT	Commando Strike calls a helper as an assist is called: Sho with 236LK, Genity with 236HK, and Hoover, who fires a homing missile, with 22K: slow with LK, fast with HK.
TRAIT	Commando Strike frees Commando at once (it cancels the normal it cuts into) and he poses only if he stands still; every call flashes his whole body white. In the air Sho and Genity are 896 in place of 236. Once a helper is out he can call another for a quarter of a gauge level, but each helper only once until all of them have left; the air Genity (896HK) costs a quarter more, and another quarter during a special move.
TRAIT	Called in the air, Sho drops from the top of the screen (during a special move from close over the opponent, so Captain Kick, 896LK combos) and Genity comes spinning down from the top of the screen right onto the opponent; on the ground Genity crosses the screen fast. Hoover's slow missile takes three hits to stop.
TRAIT	22LP calls Sho from the ground (even when used in the air) to throw a shuriken aimed at the opponent that holds them in place briefly while shurikens stick in, then explodes into a soft knockdown; 22HP calls Genity from the ground under the opponent with imperfect homing before rising in a three-hit spin; 22LP+HP calls Hoover behind Commando to aim upward and fire an anti-air flamethrower; all three share the Commando Strike chain.
TRAIT	Sho's slash causes a high ground bounce, which each of its three hits keeps. Captain Storm is a rush that hits up to five times; Captain Sword's blade holds the opponent it has hit as it swings down, and its last hit, which also lifts an opponent lying down, sends them off the screen into a hard knockdown.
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
MOVE	NORM	Jump HP	j.HP	9	8	18	+18	+13	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	10	4	+10	+9	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	9	10	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	9	10	+23	+16	M	Overhead,AirFin
MOVE	SPEC	Captain Fire (LP)	236+LP	16	1	48	Launch	-23	M	Projectile
MOVE	SPEC	Captain Fire (HP)	236+HP	16	1	48	KD	-23	M	Soft KD,Projectile
MOVE	SPEC	Captain Fire (air) (LP)	air 236+LP	-	-	-	-	-	-	Projectile
MOVE	SPEC	Captain Fire (air) (HP)	air 236+HP	-	-	-	-	-	-	Projectile
MOVE	SPEC	Captain Corridor (LP)	214+LP	12	1	51	Launch	-34	M	Invuln:1-7F
MOVE	SPEC	Captain Corridor (HP)	214+HP	14	1	59	Launch	-42	M	Invuln:1-9F
MOVE	SPEC	Commando Strike: Sho or Genity	236+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike: Hoover	22+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike: Sho (Shurikens) or Genity (Rising)	22+P	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike: Hoover (Flamethrower)	22+LP+HP	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Sho or Genity	air 896+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Hoover	air 22+K	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Sho (Shurikens) or Genity (Rising)	air 22+P	-	-	-	-	-	-	
MOVE	SPEC	Commando Strike (air): Hoover (Flamethrower)	air 22+LP+HP	-	-	-	-	-	-	
MOVE	SPEC	Captain Kick (LK)	214+LK	7	22(13)	31	KD	-21	M	
MOVE	SPEC	Captain Kick (HK)	214+HK	7	24(15)	37	KD	-29	M	
MOVE	HYPER	Captain Sword	236+PP	22	-	-	HKD	-33	M	
MOVE	HYPER	Captain Storm	236+KK	37	10	39	HKD	-31	M	Calc:Rec
