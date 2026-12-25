MVC2ML 1
CHAR	26	M. Bison	full
ASSIST	alpha	Psycho Shot (H)	Projectile	Psycho Crusher	Pos:+80,Dmg:15,Mid,Projectile
ASSIST	beta	Psycho Field (H)	Variety	Psycho Crusher	Pos:+80,Dmg:5,Mid,Projectile
ASSIST	gamma	Double Knee Press (H)	Expansion	Knee Press Nightmare	Pos:-48,Dmg:10,Mid
TRAIT	Head Press and Somersault Skull Diver are charge moves (hold down, press up with the button).
TRAIT	Somersault Skull Diver jumps at the opponent and dives when a punch is pressed in the air.
TRAIT	Warp (623+punch or kick) has no hitbox and is invulnerable while it lasts; Flight (214+KK) is a non-attack too.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 300 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Knee Press Nightmare is two jumping kicks that end in a Psycho Crusher; buttons pressed add hits to the Psycho Crusher.
TRAIT	5MP fires a shot; 5HP steps forward once its hit lands; 5HK hits twice.
MOVE	NORM	Stand LP	5LP	4	2	10	+2	+1	M	
MOVE	NORM	Stand MP	5MP	7	2	14	+5	+0	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	11	4	16	+7	+0	M	
MOVE	NORM	Stand LK	5LK	4	2	9	+1	+0	M	
MOVE	NORM	Stand MK	5MK	11	4	12	-4	-5	M	Calc:Act
MOVE	NORM	Stand HK	5HK	10	8	18	+1	-6	M	
MOVE	NORM	Crouch LP	2LP	3	2	7	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	6	4	10	+5	+0	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	9	6	14	Launch	+0	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	4	8	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	9	+6	+1	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	20	26	KD	-28	M	Low
MOVE	NORM	Jump LP	j.LP	4	10	8	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	2	12	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	10	6	15	+23	+16	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	12	4	+9	+8	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	6	12	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	10	8	18	+22	+15	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Psycho Shot (LP)	41236+LP	22	1	23	+6	-1	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Psycho Shot (HP)	41236+HP	22	1	23	+18	+11	M	Projectile
MOVE	SPEC	Double Knee Press (LK)	41236+LK	10	6	22	KD	-7	M	
MOVE	SPEC	Double Knee Press (HK)	41236+HK	10	12	22	KD	-13	M	
MOVE	SPEC	Double Knee Press (air)	air 41236+K	13	15	28	KD	-14	M	
MOVE	SPEC	Warp (L)	623+any	-	-	73	-	-	M	Invuln:6-34F
MOVE	SPEC	Warp (H)	623+any	-	-	73	-	-	M	Invuln:6-34F
MOVE	SPEC	Warp (air) (L)	air 623+any	-	-	73	-	-	M	Invuln:6-34F
MOVE	SPEC	Warp (air) (H)	air 623+any	-	-	73	-	-	M	Invuln:6-34F
MOVE	SPEC	Head Press	[2]8+K	21	11	-	-77	-71	M	
MOVE	SPEC	Head Press (air)	air [2]8+K	21	11	-	-	-	M	
MOVE	SPEC	Somersault Skull Diver	[2]8+P	41	22	22	KD	-12	M	Overhead
MOVE	SPEC	Somersault Skull Diver (air)	air [2]8+P	41	22	22	KD	-	M	Overhead,Calc:Hit
MOVE	SPEC	Psycho Field	63214+P	45	1	5	+27	+33	M	Projectile
MOVE	SPEC	Flight	214+KK	-	-	20	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	20	-	-	M	
MOVE	HYPER	Knee Press Nightmare	236+KK	31	65(61)	22	KD	-34	M	Invuln:2-8F,Calc:Rec
MOVE	HYPER	Psycho Crusher	236+PP	34	9(6)	-	KD	-27	M	Invuln:38-40F,Calc:Act
MOVE	HYPER	Psycho Crusher (air)	air 236+PP	22	39	6	KD	-2	M	
MOVE	HYPER	Psycho Explosion	63214+PP	27	-	37	KD	-9	M	Projectile,Calc:Rec
NOTE	Head Press: recovery continues in a later state, so it is not listed
NOTE	Head Press (air): recovery continues in a later state, so it is not listed
NOTE	Psycho Crusher: recovery continues in a later state, so it is not listed
