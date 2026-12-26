MVC2ML 1
CHAR	0d	Hulk	full
ASSIST	alpha	Gamma Slam (L)	Ground	Gamma Wave	Pos:-48,Dmg:8,Mid,Projectile
ASSIST	beta	Gamma Charge (L)	Dash	Gamma Crush	Pos:+16,Dmg:21,Mid,Launch,Invuln:11F
ASSIST	gamma	Gamma Charge (L)	Anti-air	Gamma Quake	Pos:-48,Dmg:21,Mid,Launch,Invuln:11F
TRAIT	Super armor: pl0d_main refills his timed armor every frame, so he takes hits without flinching.
TRAIT	Gamma Charge is a charge move: [4]6+K goes forward and [2]8+K goes up; the kick and the stick steer it while it is charged.
TRAIT	Gamma Slam (236+P) and Gamma Wave (236+PP) send a wave along the ground that throws up a column of rock every few frames.
TRAIT	Gamma Tornado (63214+P) is a grabbing spin that ends in a throw; Gamma Crush (214+PP) rises and comes down on the opponent.
TRAIT	Gamma Quake (236+KK) is a pose that drops rocks from the top of the screen.
MOVE	NORM	Stand LP	5LP	8	5	31	-17	-18	M	
MOVE	NORM	Stand MP	5MP	12	7	31	Launch	-20	M	Calc:Act
MOVE	NORM	Stand HP	5HP	14	2	50	Launch	-32	M	
MOVE	NORM	Stand LK	5LK	5	4	22	-14	-8	M	
MOVE	NORM	Stand MK	5MK	11	4	31	Launch	-13	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	18	6	45	Launch	-23	M	
MOVE	NORM	Crouch LP	2LP	8	2	30	-11	-12	M	
MOVE	NORM	Crouch MP	2MP	12	4	40	-19	-26	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	11	4	47	Launch	-31	M	
MOVE	NORM	Crouch LK	2LK	7	4	28	-20	-14	M	Low
MOVE	NORM	Crouch MK	2MK	11	6	32	-13	-20	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	10	4	41	Launch	-23	M	
MOVE	NORM	Jump LP	j.LP	7	12	4	+11	+17	M	Overhead
MOVE	NORM	Jump MP	j.MP	11	6	14	-	-	M	Overhead,AirFin,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	15	9	20	-3	-4	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	6	10	9	-7	-1	M	Overhead
MOVE	NORM	Jump MK	j.MK	9	10	10	+16	+15	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	16	8	10	+17	+16	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Gamma Charge (LK)	[4]6+LK	11	15	30	Launch	-27	M	Invuln:11F
MOVE	SPEC	Gamma Charge (HK)	[4]6+HK	11	35	42	KD	-59	M	Invuln:11F,Calc:Rec
MOVE	SPEC	Gamma Slam (LP)	236+LP	16	1	51	-9	-16	M	Projectile
MOVE	SPEC	Gamma Slam (HP)	236+HP	26	1	73	-31	-38	M	Projectile
MOVE	SPEC	Gamma Tornado (LP)	63214+LP	17	2	23	KD	-7	M	Calc:Blk
MOVE	SPEC	Gamma Tornado (HP)	63214+HP	21	2	37	KD	-21	M	Calc:Blk
MOVE	SPEC	Gamma Charge (upward) (LK)	[2]8+LK	4	16	38	Launch	-36	M	Calc:Hit/Blk
MOVE	SPEC	Gamma Charge (upward) (HK)	[2]8+HK	4	32	57	Launch	-71	M	Calc:Hit/Blk
MOVE	HYPER	Gamma Crush	214+PP	14	35	-	HKD	-48	M	
MOVE	HYPER	Gamma Wave	236+PP	24	1	59	HKD	-26	M	Projectile
MOVE	HYPER	Gamma Quake	236+KK	7	14(5)	80	KD	+0	M	
NOTE	Gamma Crush: recovery continues in a later state, so it is not listed
