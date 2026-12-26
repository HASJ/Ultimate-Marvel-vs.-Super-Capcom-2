MVC2ML 1
CHAR	02	Guile	full
ASSIST	alpha	Somersault Kick (H)	Anti-air	Somersault Strike	Pos:-48,Dmg:18,Mid,Launch,Invuln:1-8F
ASSIST	beta	Sonic Boom (H)	Projectile	Sonic Hurricane	Pos:+80,Dmg:12,Mid,Projectile
ASSIST	gamma	Sonic Boom (H)	Balance	Sonic Hurricane	Pos:+80,Dmg:12,Mid,Projectile
TRAIT	Sonic Boom ([4]6+P) and Somersault Kick ([2]8+K) are charge moves; Somersault Kick can also be done in the air (28+K).
TRAIT	Somersault Kick is invulnerable from its first frame (1-8F on the ground, 1-8F or 1-10F in the air depending on the kick).
TRAIT	Somersault Strike (214+KK) is a run of kicks that ends with a Somersault Kick crescent; Crossfire Assault (air 236+KK) also leaves a crescent.
TRAIT	Sonic Hurricane (236+PP) is a long stream of Sonic Booms; most of its six-frame hits come from the shots.
TRAIT	His kick air throw has a second hit when he lands.
MOVE	NORM	Stand LP	5LP	4	2	9	+1	+0	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	6	4	16	+1	-4	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	9	4	21	+4	-3	M	
MOVE	NORM	Stand LK	5LK	5	4	8	+0	-1	M	
MOVE	NORM	Stand MK	5MK	8	4	12	+3	-2	M	Calc:Act
MOVE	NORM	Stand HK	5HK	9	3	26	-4	-11	M	
MOVE	NORM	Crouch LP	2LP	4	1	7	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	6	4	13	+2	-3	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	8	16	12	Launch	-10	M	Launcher
MOVE	NORM	Crouch LK	2LK	7	2	10	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	8	5	20	-6	-11	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	8	38(10)	12	KD	+1	M	Low
MOVE	NORM	Jump LP	j.LP	3	10	10	-8	-9	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	8	6	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	4	10	+13	+8	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	10	6	+5	+4	M	Overhead
MOVE	NORM	Jump MK	j.MK	10	5	15	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	5	13	+15	+10	M	Overhead,AirFin
MOVE	CMD	Forward Heavy Punch	6+HP	8	6	25	-6	-13	M	
MOVE	CMD	Back Heavy Punch	4+HP	10	6	14	+5	-2	M	
MOVE	CMD	Back Light Kick	4+LK	6	7	20	-2	-9	M	
MOVE	CMD	Back Heavy Kick	4+HK	12	6	16	-3	-8	M	
MOVE	CMD	Forward Heavy Kick	6+HK	16	6	18	+1	-6	M	
MOVE	CMD	Jump HP, stick up	j.8HP	9	4	10	+16	+11	M	Overhead,AirFin
MOVE	CMD	Jump Up LK	j.8LK	5	10	10	+10	+9	M	Overhead
MOVE	CMD	Jump MK, stick up	j.8MK	6	2	14	-	-	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump HK, stick up	j.8HK	8	5	13	+16	+11	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.2/4/6+HP/HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Sonic Boom (LP)	[4]6+LP	12	1	22	+0	-7	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Sonic Boom (HP)	[4]6+HP	12	1	22	+27	+21	M	Projectile
MOVE	SPEC	Somersault Kick (LK)	[2]8+LK	7	5(4)	42	Launch	-18	M	Invuln:1-8F
MOVE	SPEC	Somersault Kick (HK)	[2]8+HK	7	7(6)	56	Launch	-45	M	Invuln:1-8F
MOVE	SPEC	Somersault Kick (air) (LK)	air 28+LK	9	5(4)	11	Launch	-	M	Invuln:1-10F,Calc:Hit
MOVE	SPEC	Somersault Kick (air) (HK)	air 28+HK	7	7(6)	19	Launch	-	M	Invuln:1-8F,Calc:Hit
MOVE	HYPER	Somersault Strike	214+KK	9	77(55)	49	HKD	-61	M	Invuln:6-15F
MOVE	HYPER	Sonic Hurricane	236+PP	11	1	150	KD	-18	M	Projectile
MOVE	HYPER	Crossfire Assault (air)	air 236+KK	24	10	24	HKD	-20	M	
