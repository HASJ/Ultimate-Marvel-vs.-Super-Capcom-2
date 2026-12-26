MVC2ML 1
CHAR	24	Cammy	full
ASSIST	alpha	Cannon Spike (H)	Anti-air	Spin Drive Smasher	Pos:-48,Dmg:20,Mid,Launch,Invuln:1-21F
ASSIST	beta	Spiral Arrow (H)	Dash	Spin Drive Smasher	Pos:+384,Dmg:16,Mid,KD
ASSIST	gamma	Axle Spin Knuckle (H)	Expansion	Killer Bee Assault	Pos:+48,Dmg:8,Mid
TRAIT	Cannon Revenge (63214+P) is a flashing counter stance that ends in a kick or, at its higher level, in Cannon Spike's rise.
TRAIT	Hooligan Combination (214+K) is a jump that throws or kicks down from the top of its arc.
TRAIT	Cannon Strike and Cannon Drill are air specials, once a jump unless it is a super jump.
TRAIT	Killer Bee Assault (214+PP) dives at the opponent from wall to wall, then throws; the next dive aims at the opponent or bounces off the wall when right above them.
TRAIT	Spin Drive Smasher (236+KK) is a dash, a hit that lifts and a rising kick; Reverse Shaft Breaker (214+KK) is a rising spin that hits again and again.
MOVE	NORM	Stand LP	5LP	4	2	6	+6	+5	M	
MOVE	NORM	Stand MP	5MP	6	3	15	+4	-1	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	9	3	20	+4	-3	M	
MOVE	NORM	Stand LK	5LK	4	2	8	+4	+3	M	Calc:Hit
MOVE	NORM	Stand MK	5MK	7	2	18	+1	-4	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	9	4	26	Launch	-9	M	Launcher
MOVE	NORM	Crouch LP	2LP	4	2	8	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	6	4	14	+3	-2	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	9	4	22	Launch	-6	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	2	10	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	6	4	15	+2	-3	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	6	30	KD	-18	M	Low
MOVE	NORM	Jump LP	j.LP	4	10	10	-8	-9	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	4	6	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	6	17	+16	+11	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	10	8	-6	-7	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	6	16	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	6	18	+15	+10	M	Overhead,AirFin
MOVE	CMD	Back HK	4+HK	10	7	24	-5	-12	M	
MOVE	CMD	Air Throw	j.4/6+HP/HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Cannon Spike (LK)	623+LK	5	22	35	Launch	-43	M	Invuln:1-21F
MOVE	SPEC	Cannon Spike (HK)	623+HK	5	36	49	Launch	-43	M	Invuln:1-21F
MOVE	SPEC	Spiral Arrow (LK)	236+LK	13	12	31	KD	-25	M	
MOVE	SPEC	Spiral Arrow (HK)	236+HK	13	24	30	KD	-36	M	Calc:Rec
MOVE	SPEC	Axle Spin Knuckle (LP)	236+LP	25	19	12	Launch	+0	M	
MOVE	SPEC	Axle Spin Knuckle (HP)	236+HP	33	20	12	Launch	+0	M	
MOVE	SPEC	Hooligan Combination (LK)	214+LK	67	12	22	KD	-16	M	Low
MOVE	SPEC	Hooligan Combination (HK)	214+HK	58	11	-	KD	-15	M	Low
MOVE	SPEC	Cannon Revenge (LP)	63214+LP	-	-	66	-	-	M	Invuln:67-87F,Counter
MOVE	SPEC	Cannon Revenge (HP)	63214+HP	-	-	56	-	-	M	Invuln:57-90F,Counter
MOVE	SPEC	Cannon Strike (LK)	air 214+LK	19	12	10	Launch	-2	M	AirFin
MOVE	SPEC	Cannon Strike (HK)	air 214+HK	21	9	10	Launch	+0	M	AirFin
MOVE	SPEC	Cannon Drill (LK)	air 236+LK	11	12	31	KD	-17	M	AirFin
MOVE	SPEC	Cannon Drill (HK)	air 236+HK	11	24	30	KD	-29	M	AirFin
MOVE	HYPER	Spin Drive Smasher	236+KK	19	64(60)	51	KD	-61	M	Calc:Rec
MOVE	HYPER	Killer Bee Assault	214+PP	41	-	-	KD	-45	M	Soft KD,Invuln:9-16F;21-81F
MOVE	HYPER	Killer Bee Assault (air)	air 214+PP	41	-	-	KD	-49	M	Soft KD,Invuln:9-16F;21-81F
MOVE	HYPER	Reverse Shaft Breaker	214+KK	14	48	76	HKD	-101	M	
NOTE	Hooligan Combination (HK): recovery continues in a later state, so it is not listed
