MVC2ML 1
CHAR	32	Colossus	full
ASSIST	alpha	Power Tackle (L)	Dash	Super Dive	Pos:+384,Dmg:25,Mid,Launch
ASSIST	beta	Power Tackle (H)	Anti-air	Super Dive	Pos:-48,Dmg:25,Mid,Launch
ASSIST	gamma	Standing HK (H)	Launcher	Super Dive	Pos:-48,Dmg:16,Mid,Launch,Launcher
TRAIT	Super Armor (214+PP) gives him armor for 600 frames: a hit only slows him down, and a hyper still goes through the special-move armor.
TRAIT	Power Tackle (236+K) and Giant Swing (236+P) have their own armor while they last; the armor ends with the move.
TRAIT	Giant Swing is a rush that grabs the opponent it hits; mashing the buttons makes the throw stronger.
TRAIT	Super Dive (236+PP) goes up off the screen, then down at an angle.
TRAIT	His forward heavy punch is a different attack from the standing one.
MOVE	NORM	Stand LP	5LP	4	4	5	+4	+3	M	
MOVE	NORM	Stand MP	5MP	10	3	17	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	13	3	25	Launch	-10	M	
MOVE	NORM	Stand LK	5LK	5	5	8	-1	-2	M	
MOVE	NORM	Stand MK	5MK	6	4	20	-4	-9	M	Calc:Act
MOVE	NORM	Stand HK	5HK	12	8	23	Launch	-11	M	Launcher
MOVE	NORM	Crouch LP	2LP	5	4	5	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	6	3	16	+0	-5	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	13	3	23	+1	-6	M	
MOVE	NORM	Crouch LK	2LK	5	7	8	-1	-2	M	Low
MOVE	NORM	Crouch MK	2MK	10	3	21	-4	-9	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	8	5	24	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	4	17	8	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	8	5	19	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	10	7	23	+24	+17	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	5	6	16	+11	+10	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	5	23	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	12	5	22	+21	+14	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Jump Forward HP	j.6HP	8	9	15	+24	+17	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Power Tackle (LK)	236+LK	11	26	-	Launch	-19	M	Calc:Act
MOVE	SPEC	Power Tackle (HK)	236+HK	11	26	43	Launch	-19	M	
MOVE	SPEC	Power Tackle (air) (LK)	air 236+LK	11	26	23	Launch	-	M	Calc:Hit
MOVE	SPEC	Power Tackle (air) (HK)	air 236+HK	11	26	29	Launch	-	M	Calc:Hit
MOVE	SPEC	Giant Swing (LP)	236+LP	22	10	17	HKD	-9	M	
MOVE	SPEC	Giant Swing (HP)	236+HP	22	20	17	HKD	-19	M	
MOVE	SPEC	Giant Swing (air) (LP)	air 236+LP	22	10	23	HKD	-8	M	
MOVE	SPEC	Giant Swing (air) (HP)	air 236+HP	22	20	23	HKD	-18	M	
MOVE	HYPER	Super Armor	214+PP	-	-	108	-	-	M	Dur:600F,Armor
MOVE	HYPER	Super Dive	236+PP	7	86	52	HKD	-39	M	
MOVE	HYPER	Super Dive (air)	air 236+PP	7	90	52	HKD	-38	M	
NOTE	Power Tackle (LK): recovery continues in a later state, so it is not listed
