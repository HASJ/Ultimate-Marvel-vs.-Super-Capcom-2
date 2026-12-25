MVC2ML 1
CHAR	35	Blackheart	full
ASSIST	alpha	Dark Thunder (L)	Ground	Judgement Day	Pos:+384,Dmg:6,Mid,Projectile
ASSIST	beta	Inferno (H)	Anti-air	Armageddon	Pos:+80,Dmg:6,Mid
ASSIST	gamma	Launcher (H)	Launcher	Heart of Darkness	Pos:-48,Dmg:15,Mid,Launch
TRAIT	Dark Thunder (41236+P) is a ground projectile; Inferno (63214+P) is a ground move that sets off an effect in front of him.
TRAIT	Heart of Darkness (236+PP) and Armageddon (236+KK) are ground hypers; Armageddon rises off the screen.
TRAIT	Judgement Day (214+PP) works on the ground and in the air, once a jump.
TRAIT	His heavy and middle attacks set off their effects as the animation says.
TRAIT	His dash moves in steps the animation gives; he rises out of the floor when he appears.
MOVE	NORM	Stand LP	5LP	6	4	4	+4	+3	M	
MOVE	NORM	Stand MP	5MP	13	6	28	Launch	-20	M	Launcher,Calc:Act
MOVE	NORM	Stand HP	5HP	17	2	38	Launch	+12	M	
MOVE	NORM	Stand LK	5LK	6	2	6	+4	+3	M	
MOVE	NORM	Stand MK	5MK	10	8	12	-1	-6	M	Calc:Act
MOVE	NORM	Stand HK	5HK	11	14	44	Freeze	+6	M	
MOVE	NORM	Crouch LP	2LP	3	3	6	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	-	-	-	-	-	-	
MOVE	NORM	Crouch HP	2HP	13	26(14)	23	Launch	+15	M	
MOVE	NORM	Crouch LK	2LK	5	3	8	+1	+0	M	Low
MOVE	NORM	Crouch MK	2MK	8	12	6	+1	-4	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	-	-	-	-	-	-	
MOVE	NORM	Jump LP	j.LP	3	10	3	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	-	-	-	-	-	-	
MOVE	NORM	Jump HP	j.HP	-	-	-	-	-	-	
MOVE	NORM	Jump LK	j.LK	5	10	10	+11	+10	M	Overhead
MOVE	NORM	Jump MK	j.MK	8	8	6	+18	-	M	Overhead,AirFin,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	-	-	-	-	-	-	
MOVE	SPEC	Dark Thunder (LP)	41236+LP	18	1	86	KD	-55	M	Projectile
MOVE	SPEC	Dark Thunder (HP)	41236+HP	18	1	86	KD	-61	M	Projectile,Calc:Blk
MOVE	SPEC	Inferno (LP)	63214+LP	33	1	79	KD	-59	M	
MOVE	SPEC	Inferno (HP)	63214+HP	33	1	79	KD	-59	M	
MOVE	HYPER	Heart of Darkness	236+PP	19	1	155	Launch	-4	M	Projectile
MOVE	HYPER	Armageddon	236+KK	32	1	97	HKD	+20	M	
MOVE	HYPER	Judgement Day	214+PP	20	1	119	Launch	-28	M	Projectile,Calc:Blk
MOVE	HYPER	Judgement Day (air)	air 214+PP	31	1	119	-21	-44	M	Projectile
