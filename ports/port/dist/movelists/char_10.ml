MVC2ML 1
CHAR	10	Tron Bonne	full
ASSIST	alpha	Throw	Throw	Lunch Rush	Pos:-48
ASSIST	beta	Kick	Anti-air	King Kobun	Pos:-48,Dmg:20,Mid
ASSIST	gamma	Gustaff Fire	Projectile	King Kobun	Pos:-48,Dmg:15,Mid
TRAIT	Bonne Strike (236+K, ground or air) is a run of rolling hits; mashing the button speeds them up, and it has a last hit of its own on the ground and in the air.
TRAIT	Beacon Bomb (236+P, ground) has Tron and a claw that catches the opponent.
TRAIT	Kobun Launch (623+P, ground) launches a Servbot; King Kobun (214+PP, ground) grows a big Servbot that rushes with later hits.
TRAIT	Lunch Rush (236+PP, ground) is a short beam.
TRAIT	Standing LK has a second hit; her assist moves (throw, kick and Gustaff's fire) are not on the move list.
MOVE	NORM	Stand LP	5LP	5	6	4	+2	+1	M	
MOVE	NORM	Stand MP	5MP	7	12	17	+2	-3	M	Calc:Act
MOVE	NORM	Stand HP	5HP	11	34(14)	47	Launch	-54	M	
MOVE	NORM	Stand LK	5LK	7	12	28	KD	-17	M	
MOVE	NORM	Stand MK	5MK	9	32	16	-13	-18	M	Calc:Act
MOVE	NORM	Stand HK	5HK	13	2	46	Launch	+7	M	
MOVE	NORM	Crouch LP	2LP	5	6	4	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	-	-	-	-	-	-	
MOVE	NORM	Crouch HP	2HP	11	4	38	Launch	-24	M	Launcher
MOVE	NORM	Crouch LK	2LK	6	16	16	-8	-9	M	Low
MOVE	NORM	Crouch MK	2MK	11	16	44	Launch	-30	M	Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	9	14	14	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	5	12	4	-4	-5	M	Overhead
MOVE	NORM	Jump MP	j.MP	9	20	8	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	34(14)	47	+23	+16	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	7	12	16	+6	+7	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	6	10	+10	+5	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	10	2	20	+3	-4	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.2/4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Bonne Strike	236+K	7	18	33	Launch	-16	M	
MOVE	SPEC	Bonne Strike (air)	air 236+K	11	18	20	-20	-14	M	
MOVE	SPEC	Beacon Bomb (LP)	236+LP	44	1	33	+149	-16	M	Projectile
MOVE	SPEC	Beacon Bomb (HP)	236+HP	44	1	33	+149	-16	M	Projectile,Calc:Blk
MOVE	SPEC	Kobun Launch	623+P	20	1	35	-7	-8	M	Projectile,Calc:Hit/Blk
MOVE	HYPER	King Kobun	214+PP	12	1	138	Launch	-88	M	
MOVE	HYPER	Lunch Rush	236+PP	23	4	96	HKD	-82	M	
