MVC2ML 1
CHAR	25	Dhalsim	full
ASSIST	alpha	Yoga Fire	Projectile	Yoga Inferno	Pos:+80,Dmg:14,Mid,AirFin,Projectile
ASSIST	beta	Yoga Flame (L)	Ground	Yoga Inferno	Pos:-32,Dmg:18,Mid,KD,Projectile
ASSIST	gamma	Yoga Blast (L)	Anti-air	Yoga Inferno	Pos:-16,Dmg:18,Mid,KD,Projectile
TRAIT	Yoga Teleport (623 or 421 + PP/KK) goes four ways by the button: it vanishes and comes out by the opponent, in front or behind, near or far.
TRAIT	Yoga Float (214+KK) rises and stays in the air for a while.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal Yoga Float, with unfly on; in a float it only turns unfly on. While it is on, air normals are not counted, in any jump and after Yoga Float. It takes a gauge level every 600 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Yoga Inferno (236+PP) is a long flame the stick turns up and down; the air version is a separate hyper.
TRAIT	Yoga Strike (236+KK) leaps and, if it catches the opponent, slams them down.
TRAIT	The command throw (63214+HP) can be mashed out of until its time runs out.
MOVE	NORM	5LP (near)	5LP	5	2	4	+6	+5	M	
MOVE	NORM	5LP (far)	5LP	3	2	6	+4	+3	M	Calc:Blk
MOVE	NORM	5MP (near)	5MP	5	6	8	Launch	+0	M	Launcher,Calc:Act
MOVE	NORM	5MP (far)	5MP	8	7	13	-1	-6	M	Calc:Act/Blk
MOVE	NORM	5HP (near)	5HP	7	6	20	+5	-2	M	
MOVE	NORM	5HP (far)	5HP	12	4	22	+3	-4	M	Calc:Act/Rec/Hit/Blk
MOVE	NORM	5LK (near)	5LK	5	2	6	+4	+3	M	
MOVE	NORM	5LK (far)	5LK	6	5	8	-1	-2	M	
MOVE	NORM	5MK (near)	5MK	9	4	12	+3	-2	M	Calc:Act
MOVE	NORM	5MK (far)	5MK	8	7	16	-4	-9	M	Calc:Act
MOVE	NORM	5HK (near)	5HK	7	6	20	Launch	-8	M	
MOVE	NORM	5HK (far)	5HK	12	9	19	Launch	-10	M	
MOVE	NORM	2LP (near)	2LP	3	2	4	+6	+5	M	
MOVE	NORM	2LP (far)	2LP	7	2	8	+2	+1	M	
MOVE	NORM	2MP (near)	2MP	5	4	8	+7	+2	M	Calc:Act
MOVE	NORM	2MP (far)	2MP	8	7	11	+1	-4	M	Calc:Act
MOVE	NORM	2HP (near)	2HP	7	6	18	+7	+0	M	Calc:Act/Rec/Hit/Blk
MOVE	NORM	2HP (far)	2HP	9	4	20	+5	-2	M	
MOVE	NORM	2LK (near)	2LK	5	2	6	+4	+3	M	Low
MOVE	NORM	2LK (far)	2LK	5	13	8	+1	-8	M	Low
MOVE	NORM	2MK (near)	2MK	9	4	12	+3	-2	M	Low,Calc:Act
MOVE	NORM	2MK (far)	2MK	-	-	-	-	-	C	Low
MOVE	NORM	2HK (near)	2HK	13	6	18	KD	-6	M	Low
MOVE	NORM	2HK (far)	2HK	5	17	10	KD	-8	M	Low
MOVE	NORM	j.LP (near)	j.LP	9	4	8	+8	+7	M	Overhead
MOVE	NORM	j.LP (far)	j.LP	7	2	8	-	-	M	Overhead
MOVE	NORM	j.MP (near)	j.MP	9	4	8	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	j.MP (far)	j.MP	9	4	16	-	-	C	Overhead
MOVE	NORM	j.HP (near)	j.HP	13	4	8	+15	+10	M	Overhead,AirFin
MOVE	NORM	j.HP (far)	j.HP	13	6	24	+17	+10	M	Overhead,AirFin
MOVE	NORM	j.LK (near)	j.LK	4	2	4	+6	+5	M	Overhead
MOVE	NORM	j.LK (far)	j.LK	8	5	9	+3	+2	M	Overhead
MOVE	NORM	j.MK (near)	j.MK	7	4	8	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	j.MK (far)	j.MK	8	7	15	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	j.HK (near)	j.HK	9	4	8	+16	+11	M	Overhead,AirFin
MOVE	NORM	j.HK (far)	j.HK	10	9	13	+17	+12	M	Overhead,AirFin
MOVE	CMD	Jump HP, stick down	j.2HP	15	37	1	+12	+5	M	Overhead
MOVE	CMD	Jump LK, stick down	j.2LK	15	37	6	+0	-1	M	Overhead
MOVE	CMD	Jump MK, stick down	j.2MK	15	16	6	+9	+4	M	Overhead,Calc:Act
MOVE	CMD	Jump HK, stick down	j.2HK	15	20	6	-2	-7	M	Overhead
MOVE	CMD	Command Throw	63214+HP	-	-	-	-	-	-	Throw
MOVE	CMD	Air Throw	j.2/4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Yoga Fire	236+P	17	1	35	-20	-14	M	AirFin,Projectile
MOVE	SPEC	Yoga Fire (air)	air 236+P	21	1	35	-	-	M	AirFin,Projectile
MOVE	SPEC	Yoga Flame (LP)	63214+LP	25	1	61	KD	-40	M	Projectile
MOVE	SPEC	Yoga Flame (HP)	63214+HP	31	1	107	KD	-35	M	Projectile
MOVE	SPEC	Yoga Blast (LK)	63214+LK	15	1	51	KD	-30	M	Projectile,Calc:Blk
MOVE	SPEC	Yoga Blast (HK)	63214+HK	19	1	100	KD	-22	M	Projectile,Calc:Blk
MOVE	SPEC	Yoga Teleport (L)	623/421+PP/KK	-	-	92	-	-	M	Invuln:1-50F
MOVE	SPEC	Yoga Teleport (H)	623/421+PP/KK	-	-	92	-	-	M	Invuln:1-50F
MOVE	SPEC	Yoga Teleport (air) (L)	air 623/421+PP/KK	-	-	92	-	-	M	Invuln:1-50F
MOVE	SPEC	Yoga Teleport (air) (H)	air 623/421+PP/KK	-	-	92	-	-	M	Invuln:1-50F
MOVE	SPEC	Yoga Float	214+KK	-	-	20	-	-	M	
MOVE	SPEC	Yoga Float (air)	air 214+KK	-	-	20	-	-	M	
MOVE	HYPER	Yoga Inferno	236+PP	34	1	155	HKD	-42	M	AirFin
MOVE	HYPER	Yoga Strike	236+KK	-	-	130	-	-	M	
NOTE	2LK (far): timing depends on the code-controlled slide and follow-up; total timing is unknown
NOTE	2MK (far): timing depends on the code-controlled slide and follow-up; total timing is unknown
NOTE	2HK (far): timing depends on the code-controlled slide and follow-up; total timing is unknown
