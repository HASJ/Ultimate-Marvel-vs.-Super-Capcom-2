MVC2ML 1
CHAR	39	Wolverine (Bone)	full
ASSIST	alpha	Standing HP (H)	Ground	Berserker Barrage X	Pos:-48,Dmg:20,Mid,Launch
ASSIST	beta	Standing HK (H)	Launcher	Berserker Barrage X	Pos:-48,Dmg:20,Mid,Launch
ASSIST	gamma	Sliding Claw (H)	Variety	Berserker Barrage X	Pos:-48,Dmg:20,Low,KD
TRAIT	Tornado Claw (623+P) is a spinning slash kept going with the buttons; Berserker Slash (214+P) is a lunging slash along the ground.
TRAIT	Berserker Barrage (236+P) is a flurry of slashes kept going with the buttons.
TRAIT	Drill Claw (HP+LK) is a dash in one of eight directions picked by the stick; landing or hitting a wall lets a stick direction and a button chain another dash.
TRAIT	Weapon X (623+PP) is a rush that catches the opponent and carries them up; Berserker Barrage X (236+PP) is a rush of slashes along the ground.
TRAIT	Fatal Claw (623+KK) and Berserker Charge (236+KK) have their commands defined but never checked, so they cannot be used.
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
MOVE	NORM	Crouch MK	2MK	6	8	16	-5	-10	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	8	20	Launch	-10	M	
MOVE	NORM	Jump LP	j.LP	3	10	10	-7	-8	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	4	18	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	7	4	20	-3	-8	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	13	8	-8	-9	M	Overhead
MOVE	NORM	Jump MK	j.MK	5	2	32	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	28(16)	14	+18	+13	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Crouch Forward HP	3+HP	7	15	22	KD	-19	M	Low
MOVE	CMD	Jump Down HK (high)	j.2HK	13	9	16	+24	+17	M	Overhead
MOVE	CMD	Drill Claw	HP+LK	13	24	-	Launch	-30	M	AirFin
MOVE	SPEC	Tornado Claw (LP)	623+LP	7	23	25	Launch	-26	M	
MOVE	SPEC	Tornado Claw (HP)	623+HP	7	25	39	Launch	-42	M	
MOVE	SPEC	Tornado Claw (air) (LP)	air 623+LP	7	23	33	Launch	-35	M	
MOVE	SPEC	Tornado Claw (air) (HP)	air 623+HP	7	25	46	Launch	-49	M	
MOVE	SPEC	Berserker Barrage (LP)	236+LP	8	1	34	Launch	-3	M	Projectile
MOVE	SPEC	Berserker Barrage (HP)	236+HP	8	1	40	Launch	-6	M	Projectile
MOVE	HYPER	Weapon X	623+PP	40	12	-	HKD	-9	M	Calc:Act
MOVE	HYPER	Berserker Barrage X	236+PP	74	4	52	HKD	-38	M	Calc:Rec
NOTE	Weapon X: recovery continues in a later state, so it is not listed
