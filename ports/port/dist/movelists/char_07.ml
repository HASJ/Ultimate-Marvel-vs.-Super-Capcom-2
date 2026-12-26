MVC2ML 1
CHAR	07	Wolverine	full
ASSIST	alpha	Berserker Barrage (H)	Expansion	Berserker Barrage X	Pos:+16,Dmg:6,Mid,Launch,Projectile
ASSIST	beta	Tornado Claw (H)	Anti-air	Fatal Claw	Pos:-48,Dmg:16,Mid,Launch
ASSIST	gamma	Drill Claw (H)	Dash	Fatal Claw	Pos:-48
TRAIT	Drill Claw (HP+LK with a direction, on the ground and in the air) is a claw dash in the direction of the stick; it has no motion command and so no row of its own.
TRAIT	Tornado Claw (623+P) is kept going by pressing a punch while it spins.
TRAIT	Berserker Barrage (236+P) is a run of slashes; Berserker Barrage X (236+PP, hyper) is its hyper version.
TRAIT	Berserker Charge (236+KK, hyper) makes him faster for 480 frames; Fatal Claw (623+KK) and Weapon X (623+PP) are his other hypers.
TRAIT	Standing MP and MK have a second hit with the button pressed again; the second MP also exists in a super jump.
MOVE	NORM	Stand LP	5LP	3	4	9	+0	-1	M	
MOVE	NORM	Stand MP	5MP	5	2	18	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	7	4	34	Launch	-16	M	
MOVE	NORM	Stand LK	5LK	4	4	6	+2	+1	M	
MOVE	NORM	Stand MK	5MK	6	5	15	+1	-4	M	Calc:Act
MOVE	NORM	Stand HK	5HK	7	4	31	Launch	-17	M	Launcher
MOVE	NORM	Crouch LP	2LP	3	2	12	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	6	3	18	Launch	-7	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	15	6	12	-4	+2	M	
MOVE	NORM	Crouch LK	2LK	5	2	10	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	6	8	16	KD	-10	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	8	20	Launch	-10	M	
MOVE	NORM	Jump LP	j.LP	3	10	10	-7	-8	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	4	18	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	7	4	20	-3	-8	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	13	8	-8	-9	M	Overhead
MOVE	NORM	Jump MK	j.MK	5	2	32	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	28(16)	14	+18	+13	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Crouch Forward HP	3+HP	7	15	22	KD	-19	M	Low
MOVE	CMD	Jump Down HK (high)	j.2HK	8	13	16	+24	+17	M	Overhead
MOVE	SPEC	Tornado Claw (LP)	623+LP	7	23	25	Launch	-26	M	
MOVE	SPEC	Tornado Claw (HP)	623+HP	7	25	39	Launch	-42	M	
MOVE	SPEC	Berserker Barrage (LP)	236+LP	8	1	34	Launch	-3	M	Projectile
MOVE	SPEC	Berserker Barrage (HP)	236+HP	16	1	49	Launch	-15	M	Projectile
MOVE	SPEC	Berserker Slash (LP)	214+LP	19	2	36	Launch	-20	M	Invuln:9-12F
MOVE	SPEC	Berserker Slash (HP)	214+HP	25	2	36	Launch	-20	M	Invuln:15-18F,Calc:Rec
MOVE	HYPER	Weapon X	623+PP	40	12	-	HKD	-9	M	Calc:Act
MOVE	HYPER	Berserker Barrage X	236+PP	74	4	52	HKD	-38	M	Calc:Rec
MOVE	HYPER	Fatal Claw	623+KK	28	1	107	KD	-38	M	Projectile
MOVE	HYPER	Fatal Claw (air)	air 623+KK	38	1	105	KD	-22	M	Projectile
MOVE	HYPER	Berserker Charge	236+KK	13	2	24	Launch	-7	M	Dur:480F
NOTE	Weapon X: recovery continues in a later state, so it is not listed
