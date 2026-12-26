MVC2ML 1
CHAR	29	Juggernaut	full
ASSIST	alpha	Earthquake Punch (L)	Ground	Juggernaut Headcrush	Pos:-32,Dmg:8,Mid
ASSIST	beta	Juggernaut Punch (H)	Dash	Juggernaut Headcrush	Pos:+384,Dmg:28,Mid,KD
ASSIST	gamma	Juggernaut Body Press (H)	Variety	Juggernaut Headcrush	Pos:-48,Dmg:22,Overhead,KD
TRAIT	Super armor: pl29_main refills his timed armor every frame, so he takes hits without flinching.
TRAIT	Cytorrak Power-up (623+PP) is a 50 frame pose after which his attacks do 1.5 times the damage until a hit uses it up.
TRAIT	Earthquake Punch (632+P) throws out three pieces of ground, five with HP; Juggernaut Punch (41236+P) dashes forward with HP.
TRAIT	Juggernaut Body Press (41236+K) is a jump that comes down on the opponent, and can be done in the air.
TRAIT	Juggernaut Headcrush (236+PP) is a charge that hits again and again; pressing the buttons adds hits, from 3 up to 7.
MOVE	NORM	Stand LP	5LP	10	3	20	-11	-12	M	
MOVE	NORM	Stand MP	5MP	11	6	29	-16	-21	M	Calc:Act
MOVE	NORM	Stand HP	5HP	9	8	41	-24	-31	M	
MOVE	NORM	Stand LK	5LK	7	1	21	-9	-10	M	
MOVE	NORM	Stand MK	5MK	7	24	22	-19	-24	M	Calc:Act
MOVE	NORM	Stand HK	5HK	15	3	40	-16	-23	M	
MOVE	NORM	Crouch LP	2LP	10	3	11	-2	-3	M	
MOVE	NORM	Crouch MP	2MP	14	6	32	-17	-22	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	13	6	39	Launch	-27	M	Launcher
MOVE	NORM	Crouch LK	2LK	7	6	14	-6	-7	M	Low
MOVE	NORM	Crouch MK	2MK	11	3	35	KD	-21	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	15	5	44	-23	-30	M	
MOVE	NORM	Jump LP	j.LP	7	14	8	-	-	M	Overhead
MOVE	NORM	Jump MP	j.MP	10	5	24	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	13	5	32	-	+17	M	Overhead,AirFin,GB vs Air,Calc:Rec
MOVE	NORM	Jump LK	j.LK	7	12	8	+6	+5	M	Overhead
MOVE	NORM	Jump MK	j.MK	12	5	16	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	6	18	KD	+17	M	Overhead,WB,Calc:Rec
MOVE	CMD	Forward HP	6+HP	13	10	44	Launch	-36	M	
MOVE	SPEC	Earthquake Punch (LP)	632+LP	14	8	46	+6	-27	M	
MOVE	SPEC	Earthquake Punch (HP)	632+HP	18	6	56	-20	-37	M	
MOVE	SPEC	Cytorrak Power-up	623+PP	-	-	50	-	-	M	
MOVE	SPEC	Juggernaut Punch (LP)	41236+LP	14	12	40	HKD	-26	M	
MOVE	SPEC	Juggernaut Punch (HP)	41236+HP	23	9	62	HKD	-48	M	Calc:Act/Rec
MOVE	SPEC	Juggernaut Body Press (LK)	41236+LK	11	24	46	KD	-18	M	Overhead
MOVE	SPEC	Juggernaut Body Press (HK)	41236+HK	15	31	59	KD	-25	M	Overhead
MOVE	SPEC	Juggernaut Body Press (air) (LK)	air 41236+LK	-	-	-	-	-	-	Overhead,Soft KD
MOVE	SPEC	Juggernaut Body Press (air) (HK)	air 41236+HK	-	-	-	-	-	-	Overhead,Soft KD
MOVE	HYPER	Juggernaut Headcrush	236+PP	6	39	44	HKD	-46	M	
