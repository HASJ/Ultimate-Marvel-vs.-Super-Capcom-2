MVC2ML 1
CHAR	34	Sentinel	full
ASSIST	alpha	Rocket Punch (L)	Projectile	Hyper Sentinel Force	Pos:-16,Dmg:6,Mid
ASSIST	beta	Standing HK (L)	Launcher	Hyper Sentinel Force	Pos:-48,Dmg:18,Mid,Launch,Launcher
ASSIST	gamma	Sentinel Force (L)	Ground	Hyper Sentinel Force	Pos:+384,Dmg:8,Mid,Projectile
TRAIT	Flight (214+KK) lasts 900 frames; done again, it ends.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 600 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Rocket Punch (236+P) works on the ground and in the air, once a jump; 623+P is the same move at its strongest.
TRAIT	Sentinel Force (236+K) and Hyper Sentinel Force (236+KK) send out drones; he cannot start the hyper while one is out.
TRAIT	Plasma Storm (236+PP) is three shots, one every 30 frames; Hard Drive (air 236+PP) is a rush that hits up to nine times, then a fall.
TRAIT	His heavy kick leaves an effect for a while, and his heavy punch fires a shot.
MOVE	NORM	Stand LP	5LP	9	4	12	-4	+2	M	
MOVE	NORM	Stand MP	5MP	7	12(9)	29	-13	-14	M	Calc:Act
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	
MOVE	NORM	Stand LK	5LK	7	2	17	-7	-1	M	
MOVE	NORM	Stand MK	5MK	10	3	18	-2	-3	M	Calc:Act
MOVE	NORM	Stand HK	5HK	13	6	35	Launch	-15	M	Launcher
MOVE	NORM	Crouch LP	2LP	8	2	16	-6	+0	M	
MOVE	NORM	Crouch MP	2MP	13	9(6)	28	-12	-13	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	
MOVE	NORM	Crouch LK	2LK	9	3	20	-11	-5	M	Low
MOVE	NORM	Crouch MK	2MK	12	13(4)	28	-10	-11	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	12	19(6)	36	KD	-19	M	Low
MOVE	NORM	Jump LP	j.LP	6	4	16	-8	-2	M	Overhead
MOVE	NORM	Jump MP	j.MP	8	3	22	-6	-7	M	Overhead,Calc:Act
MOVE	NORM	Jump HP	j.HP	12	4	34	-	-	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	6	5	21	-7	-1	M	Overhead
MOVE	NORM	Jump MK	j.MK	9	4	28	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	11	5	23	-3	-10	M	Overhead,AirFin
MOVE	SPEC	Rocket Punch (LP)	236+LP	16	1	31	Launch	-4	M	
MOVE	SPEC	Rocket Punch (HP)	236+HP	16	1	32	-	-	M	
MOVE	SPEC	Rocket Punch (air) (LP)	air 236+LP	14	1	31	Launch	-3	M	
MOVE	SPEC	Rocket Punch (air) (HP)	air 236+HP	14	1	57	-	-	M	
MOVE	SPEC	Sentinel Force	236+K	10	1	70	+26	+19	M	Projectile
MOVE	SPEC	Flight	214+KK	-	-	16	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	16	-	-	M	
MOVE	HYPER	Plasma Storm	236+PP	22	1	120	Launch	-16	M	Projectile
MOVE	HYPER	Hyper Sentinel Force	236+KK	10	1	78	KD	+5	M	Projectile
MOVE	HYPER	Hard Drive	air 236+PP	9	32	13	KD	+9	M	
