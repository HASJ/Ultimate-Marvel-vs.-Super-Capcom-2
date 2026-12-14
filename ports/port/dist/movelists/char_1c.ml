MVC2ML 1
CHAR	1c	Mega Man	full
ASSIST	alpha	Mega Buster	Projectile	Hyper Mega Man	Pos:+80,Dmg:6,Mid,Projectile
ASSIST	beta	Mega Uppercut (H)	Anti-air	Hyper Mega Man	Pos:-48,Dmg:16,Mid,Launch
ASSIST	gamma	Mega Buster	Balance	Hyper Mega Man	Pos:+80,Dmg:6,Mid,Projectile
TRAIT	Mega Buster is a charge shot: hold a P button and let go; in the air it works once a jump.
TRAIT	Special Weapon Change (236, 623 or 214 + LK/HK) picks one of three items; Weapon Activation (236+P) uses the chosen one, on the ground only while nothing else is out and in the air once a jump.
TRAIT	Rush Drill (236+KK) is a hyper where Mega Man grows huge and is steered about for 180 frames.
TRAIT	Beat Plane (214+KK) is a hyper where Mega Man flies about, steered by the stick, for 180 frames.
TRAIT	Hyper Mega Man (236+PP) hits faster while the hits connect.
MOVE	NORM	Stand LP	5LP	2	2	9	+1	+0	M	
MOVE	NORM	Stand MP	5MP	7	3	24	-5	-10	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	
MOVE	NORM	Stand LK	5LK	2	2	10	+0	-1	M	
MOVE	NORM	Stand MK	5MK	11	2	19	+0	-5	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	9	6	19	Launch	-5	M	Launcher
MOVE	NORM	Crouch LP	2LP	2	2	9	+1	+0	M	
MOVE	NORM	Crouch MP	2MP	6	3	24	-5	-10	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	
MOVE	NORM	Crouch LK	2LK	5	2	14	-4	-5	M	Low
MOVE	NORM	Crouch MK	2MK	7	8	12	+1	-4	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	10	16	20	KD	-18	M	Low
MOVE	NORM	Jump LP	j.LP	2	16	6	-10	-11	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	13	9	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	-	-	-	-	-	-	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	16	8	+7	+6	M	Overhead
MOVE	NORM	Jump MK	j.MK	5	13	8	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	11	10	+12	+7	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.2/4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Mega Buster (charged)	[HP] release	9	1	37	+0	-7	M	Projectile
MOVE	SPEC	Mega Buster (charged) (air)	air [HP] release	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Mega Uppercut (LP)	623+LP	12	15	27	Launch	-24	M	
MOVE	SPEC	Mega Uppercut (HP)	623+HP	9	29	29	Launch	-40	M	
MOVE	SPEC	Mega Uppercut (air) (LP)	air 623+LP	5	15	41	Launch	-35	M	
MOVE	SPEC	Mega Uppercut (air) (HP)	air 623+HP	5	29	35	Launch	-43	M	
MOVE	SPEC	Weapon Activation	236+P	26	1	39	Launch	+1	M	Projectile
MOVE	SPEC	Weapon Activation (air)	air 236+P	2	16	6	+8	+7	M	Projectile
MOVE	SPEC	Special Weapon Change: Rock Ball (LK)	236+LK	-	-	27	-	-	M	
MOVE	SPEC	Special Weapon Change: Rock Ball (HK)	236+HK	-	-	27	-	-	M	
MOVE	SPEC	Special Weapon Change: Tornado Hold (LK)	623+LK	-	-	27	-	-	M	
MOVE	SPEC	Special Weapon Change: Tornado Hold (HK)	623+HK	-	-	27	-	-	M	
MOVE	SPEC	Special Weapon Change: Leaf Shield (LK)	214+LK	-	-	27	-	-	M	
MOVE	SPEC	Special Weapon Change: Leaf Shield (HK)	214+HK	-	-	27	-	-	M	
MOVE	HYPER	Rush Drill	236+KK	51	1	0	+20	+26	M	Dur:180F
MOVE	HYPER	Beat Plane	214+KK	-	-	92	-	-	M	Projectile,Dur:180F
MOVE	HYPER	Beat Plane (air)	air 214+KK	-	-	92	-	-	M	Projectile,Dur:180F
MOVE	HYPER	Hyper Mega Man	236+PP	20	36	136	KD	-30	M	Invuln:10-33F
MOVE	HYPER	Hyper Mega Man (air)	air 236+PP	21	36	128	KD	-23	M	Invuln:10-34F
NOTE	Mega Uppercut (LP): start-up or recovery depends on a held button or a code timer
NOTE	Mega Uppercut (HP): start-up or recovery depends on a held button or a code timer
NOTE	Mega Uppercut (air) (LP): start-up or recovery depends on a held button or a code timer
NOTE	Mega Uppercut (air) (HP): start-up or recovery depends on a held button or a code timer
NOTE	Beat Plane: start-up or recovery depends on a held button or a code timer
NOTE	Beat Plane (air): start-up or recovery depends on a held button or a code timer
