MVC2ML 1
CHAR	1d	Roll	full
ASSIST	alpha	Roll Buster	Projectile	Hyper Roll	Pos:+80,Dmg:8,Mid
ASSIST	beta	Flowers (H)	Variety	Hyper Roll	Pos:+384,Dmg:4,Mid
ASSIST	gamma	Flowers (H)	Balance	Hyper Roll	Pos:+384,Dmg:4,Mid
TRAIT	Roll Buster (236+P) is a shot standing or in the air; Flowers (623+P) is a thrown shot, not while one is out on the ground and no more than two in the air.
TRAIT	Special Weapon Change (236, 623 or 214 + LK/HK) picks one of three items; Weapon Activation (214+P) uses the chosen one, on the ground only while nothing else is out and in the air once a jump.
TRAIT	Rush Drill (236+KK) is a hyper where Roll grows huge and is steered about for 180 frames.
TRAIT	Beat Plane (214+KK) is a hyper where Roll flies about, steered by the stick, for 180 frames.
TRAIT	Hyper Roll (236+PP) hits faster while the hits connect.
MOVE	NORM	Stand LP	5LP	2	2	8	+4	+3	M	
MOVE	NORM	Stand MP	5MP	5	2	18	+1	-4	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	7	2	18	+5	-2	M	
MOVE	NORM	Stand LK	5LK	3	10	8	-4	-5	M	
MOVE	NORM	Stand MK	5MK	5	6	20	-5	-10	M	Calc:Act
MOVE	NORM	Stand HK	5HK	11	9	22	Launch	-9	M	Launcher
MOVE	NORM	Crouch LP	2LP	2	2	13	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	4	2	19	Launch	-4	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	6	2	21	+5	-2	M	Calc:Hit/Blk
MOVE	NORM	Crouch LK	2LK	5	2	18	-6	-7	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	16	+3	-2	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	11	12	18	KD	-12	M	Low
MOVE	NORM	Jump LP	j.LP	3	19	6	+3	+2	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	11	8	+16	+11	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	2	18	+6	+1	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	13	8	+2	+1	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	5	10	+15	+10	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	4	12	+8	+3	M	Overhead,AirFin
MOVE	CMD	Jump HK, stick up	j.8HK	7	14	8	+7	+2	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.2/4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Roll Buster	236+P	14	1	49	-19	-26	M	
MOVE	SPEC	Roll Buster (air)	air 236+P	14	1	51	KD	-30	M	Soft KD
MOVE	SPEC	Flowers	623+P	6	1	43	+7	-	M	
MOVE	SPEC	Flowers (air)	air 623+P	6	1	43	+4	+3	M	
MOVE	SPEC	Weapon Activation (LP)	214+LP	-	-	41	-	-	M	Projectile
MOVE	SPEC	Weapon Activation (HP)	214+HP	-	-	41	-	-	M	Projectile
MOVE	SPEC	Weapon Activation (air) (LP)	air 214+LP	-	-	27	-	-	M	Projectile
MOVE	SPEC	Weapon Activation (air) (HP)	air 214+HP	-	-	28	-	-	M	Projectile
MOVE	SPEC	Special Weapon Change: Rock Ball (LK)	236+LK	-	-	37	-	-	M	
MOVE	SPEC	Special Weapon Change: Rock Ball (HK)	236+HK	-	-	37	-	-	M	
MOVE	SPEC	Special Weapon Change: Tornado Hold (LK)	623+LK	-	-	37	-	-	M	
MOVE	SPEC	Special Weapon Change: Tornado Hold (HK)	623+HK	-	-	37	-	-	M	
MOVE	SPEC	Special Weapon Change: Leaf Shield (LK)	214+LK	-	-	37	-	-	M	
MOVE	SPEC	Special Weapon Change: Leaf Shield (HK)	214+HK	-	-	37	-	-	M	
MOVE	HYPER	Rush Drill	236+KK	67	1	0	+20	+18	M	Invuln:25-37F,Dur:180F
MOVE	HYPER	Beat Plane	214+KK	-	-	113	-	-	M	Projectile,Invuln:25-37F,Dur:180F
MOVE	HYPER	Hyper Roll	236+PP	24	40	133	KD	-31	M	Invuln:19-41F
MOVE	HYPER	Hyper Roll (air)	air 236+PP	25	40	124	KD	-23	M	Invuln:19-42F
