MVC2ML 1
CHAR	36	Thanos	full
ASSIST	alpha	Death Sphere (L)	Capture	Power Gem	Pos:+80,Dmg:15,Mid,Projectile
ASSIST	beta	Titan Crush (H)	Dash	Gauntlet Reality	Pos:+384,Dmg:18,Mid,Launch,AirFin
ASSIST	gamma	Uppercut (H)	Launcher	Gauntlet Space	Pos:-48,Dmg:8,Mid,Launch
TRAIT	Titan Crush (236+P) is a charge forward that slows down; it also works in the air, once a jump, and not again too soon after one.
TRAIT	Death Sphere (236+K) is a ground projectile.
TRAIT	The four Infinity Gauntlet hypers are Gauntlet Reality (214+PP), Gauntlet Space (236+KK), Power Gem (236+PP) and Soul Gem (214+KK), all on the ground.
TRAIT	He floats: his dash is a float forward for as long as the stick is held, and his back dash a float back.
TRAIT	Heavy kick held down in a high jump is a stomp that bounces off; his throw works only standing, with a strong button.
MOVE	NORM	Stand LP	5LP	7	2	13	-1	-2	M	
MOVE	NORM	Stand MP	5MP	11	17(4)	20	-1	-6	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	18	8	34	Launch	-9	M	Calc:Blk
MOVE	NORM	Stand LK	5LK	5	4	12	-4	-5	M	
MOVE	NORM	Stand MK	5MK	7	6	18	-5	-10	M	Calc:Act
MOVE	NORM	Stand HK	5HK	8	4	33	-18	-23	M	
MOVE	NORM	Crouch LP	2LP	5	2	15	-5	-6	M	
MOVE	NORM	Crouch MP	2MP	8	4	20	Launch	-4	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	11	1	17	Launch	+0	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	2	12	-2	-3	M	Low
MOVE	NORM	Crouch MK	2MK	7	2	17	KD	-5	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	10	2	27	Launch	-11	M	Calc:Blk
MOVE	NORM	Jump LP	j.LP	4	10	8	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	8	8	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	15	8	27	+24	+17	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	5	8	9	-5	-6	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	8	12	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	10	6	22	-3	-10	M	Overhead,AirFin
MOVE	CMD	Back + standing HK	4+HK	9	6	23	-4	-11	M	Calc:Blk
MOVE	CMD	Jump Down HK (high)	j.2HK	11	-	-	-26	-33	M	Overhead,AirFin
MOVE	SPEC	Titan Crush (LP)	236+LP	9	16	35	Launch	-33	M	AirFin
MOVE	SPEC	Titan Crush (HP)	236+HP	11	24	36	Launch	-42	M	AirFin,Calc:Rec
MOVE	SPEC	Titan Crush (air) (LP)	air 236+LP	9	16	19	Launch	-17	M	AirFin
MOVE	SPEC	Titan Crush (air) (HP)	air 236+HP	11	24	16	Launch	-22	M	AirFin
MOVE	SPEC	Death Sphere (LK)	236+LK	20	1	29	+72	-1	M	Projectile
MOVE	SPEC	Death Sphere (HK)	236+HK	23	1	35	+66	-7	M	Projectile
MOVE	HYPER	Gauntlet Reality	214+PP	16	1	176	KD	-112	M	Projectile
MOVE	HYPER	Gauntlet Space	236+KK	27	1	172	HKD	-40	M	Projectile
MOVE	HYPER	Power Gem	236+PP	13	1	70	Launch	+13	M	Projectile
MOVE	HYPER	Soul Gem	214+KK	13	1	210	HKD	-57	M	Projectile
NOTE	Jump Down HK (high): recovery continues in a later state, so it is not listed
NOTE	Jump Down HK (high): stays active until it lands, so the active frames are not listed
