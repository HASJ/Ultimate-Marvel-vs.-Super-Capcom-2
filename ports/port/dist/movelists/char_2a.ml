MVC2ML 1
CHAR	2a	Storm	full
ASSIST	alpha	Typhoon (H)	Projectile	Lightning Storm	Pos:+80,Dmg:5,Mid,AirFin,Projectile
ASSIST	beta	Lightning Attack (L)	Expansion	Lightning Storm	Pos:+384
ASSIST	gamma	Double Typhoon (H)	Variety	Hail Storm	Pos:+80,Dmg:5,Mid,Launch,Projectile
TRAIT	Typhoon (236+K) works on the ground and in the air, once a jump; in the air she slows to a near stop. Double Typhoon (63214+K) is the same move with its own attack.
TRAIT	Flight (214+KK) lasts 900 frames. Lightning Attack (HP+LK) is a dash in any of eight directions that can be followed by one more.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 300 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Lightning Sphere (air 214+P) can only be used in the air: LP fires a bolt down and forward, HP straight ahead. Storm keeps the pose until the animation ends, even after she lands. Its Hit and Blk are from a low jump next to the opponent, where the bolt appears on top of them; a bolt that has further to travel hits later and leaves her less minus. From those jumps the HP bolt misses an opponent who blocks, so its Blk is not measured.
TRAIT	Lightning Storm (41236+PP) and Hail Storm (214+PP) are hypers kept going by pressing the buttons; Hail Storm rises first and is then kept going.
TRAIT	Her jump MP changes with the stick: up or down gives a different attack.
MOVE	NORM	Stand LP	5LP	4	2	6	+4	+3	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	7	4	14	+5	+0	M	Calc:Act/Rec/Blk
MOVE	NORM	Stand HP	5HP	11	12	10	Launch	-4	M	
MOVE	NORM	Stand LK	5LK	5	3	8	+1	+0	M	
MOVE	NORM	Stand MK	5MK	8	4	13	+6	+1	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	11	8	16	Launch	-6	M	Launcher
MOVE	NORM	Crouch LP	2LP	4	2	7	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	7	6	16	+3	-2	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	11	5	16	Launch	-3	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	2	8	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	7	6	30	KD	-22	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	4	24	Launch	-10	M	Launcher
MOVE	NORM	Jump LP	j.LP	5	6	5	+9	+8	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	4	37	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	6	18	+22	+15	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	7	8	-3	-4	M	Overhead
MOVE	NORM	Jump MK	j.MK	9	2	15	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	4	22	+21	+14	M	Overhead,AirFin
MOVE	CMD	Jump MP (stick up)	j.8MP	11	4	33	+18	-	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump MP (stick down)	j.2MP	11	4	39	-	-	M	Overhead,Calc:Act/Rec
MOVE	CMD	Lightning Attack	HP+LK	11	32	-	Launch	-15	M	
MOVE	SPEC	Typhoon (LK)	236+LK	14	1	63	-20	-27	M	AirFin,Projectile
MOVE	SPEC	Typhoon (HK)	236+HK	26	1	67	-24	-31	M	AirFin,Projectile
MOVE	SPEC	Typhoon (air) (LK)	air 236+LK	14	1	63	-28	-35	M	AirFin,Projectile
MOVE	SPEC	Typhoon (air) (HK)	air 236+HK	26	1	67	-32	-39	M	AirFin,Projectile
MOVE	SPEC	Flight	214+KK	-	-	37	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	37	-	-	M	
MOVE	SPEC	Double Typhoon	63214+K	73	1	13	Launch	+16	M	Projectile
MOVE	SPEC	Double Typhoon (air)	air 63214+K	73	1	13	Launch	+14	M	Projectile
MOVE	SPEC	Lightning Sphere (LP)	air 214+LP	19	1	42	-14	-15	M	Projectile
MOVE	SPEC	Lightning Sphere (HP)	air 214+HP	19	1	36	-8	-	M	Projectile
MOVE	HYPER	Lightning Storm	41236+PP	38	1	101	KD	-44	M	Soft KD,Invuln:1-6F
MOVE	HYPER	Lightning Storm (air)	air 41236+PP	38	1	101	KD	-44	M	Soft KD,Invuln:1-6F
MOVE	HYPER	Hail Storm	214+PP	49	1	39	KD	+32	M	Soft KD
