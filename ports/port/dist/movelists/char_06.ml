MVC2ML 1
CHAR	06	Cyclops	full
ASSIST	alpha	Optic Blast (L)	Projectile	Mega Optic Blast	Pos:+96,Dmg:10,Mid
ASSIST	beta	Gene Splice (H)	Anti-air	Mega Optic Blast	Pos:-48,Dmg:6,Mid,Launch,Invuln:1-7F,Gene Splice: more punches add hits
ASSIST	gamma	Cyclone Kick (H)	Expansion	Mega Optic Blast	Pos:-48,Dmg:6,Mid
TRAIT	Standing and crouching HP fire an optic blast on the animation's mark.
TRAIT	Standing HK goes on into a second kick while the button is still held.
TRAIT	Super Optic Blast is aimed with the stick and turns towards it while it fires.
TRAIT	Mega Optic Blast can be held longer by pressing buttons while it fires.
TRAIT	Gene Splice adds a hit for each punch pressed while it rises.
TRAIT	Rapid Punches carries on to the next stage while a button is pressed; the last punch fires the blast.
MOVE	NORM	Stand LP	5LP	6	2	9	+3	+2	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	10	5	16	Launch	-7	M	Launcher,Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	Projectile
MOVE	NORM	Stand LK	5LK	4	2	10	+0	-1	M	
MOVE	NORM	Stand MK	5MK	5	4	17	+2	-3	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	7	10	15	+2	-5	M	
MOVE	NORM	Crouch LP	2LP	6	2	7	+5	+4	M	
MOVE	NORM	Crouch MP	2MP	7	2	10	+9	+4	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	Projectile
MOVE	NORM	Crouch LK	2LK	6	2	10	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	4	6	18	Launch	-9	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	9	2	29	KD	-13	M	Low
MOVE	NORM	Jump LP	j.LP	5	10	14	+10	+9	M	Overhead
MOVE	NORM	Jump MP	j.MP	4	6	12	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	7	8	18	+18	+13	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	10	12	+9	+8	M	Overhead
MOVE	NORM	Jump MK	j.MK	4	13	6	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	3	15	+17	+12	M	Overhead,AirFin
MOVE	CMD	Jump Down MP	j.2MP	6	10	3	+24	-	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump Down HP	j.2HP	8	9	7	+17	+10	M	Overhead,AirFin
MOVE	CMD	Jump Down LK	j.2LK	5	10	14	-5	-10	M	Overhead
MOVE	CMD	Jump Down MK	j.2MK	7	8	10	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump Down HK	j.2HK	8	7	12	+7	+0	M	Overhead,AirFin
MOVE	CMD	Beam Throw	63214+P	-	-	-	-	-	-	Throw
MOVE	CMD	Crouching Kick Throw	1/3+HK	-	-	-	-	-	-	Throw
MOVE	CMD	Air Beam Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Optic Blast (LP)	236+LP	19	1	44	-11	-18	M	
MOVE	SPEC	Optic Blast (HP)	236+HP	17	1	42	-	-	M	
MOVE	SPEC	Optic Blast (air)	air 236+P	17	1	36	-	-	M	AirFin
MOVE	SPEC	Gene Splice (LP)	623+LP	6	20	26	Launch	-28	M	Invuln:1-7F
MOVE	SPEC	Gene Splice (HP)	623+HP	6	20	34	Launch	-34	M	Invuln:1-7F
MOVE	SPEC	Running Neckbreaker	[4]6+K	-	-	74	-	-	M	Throw
MOVE	SPEC	Cyclone Kick	214+K	11	21(12)	26	-7	-14	M	
MOVE	SPEC	Optic Sweep	632+P	24	1	44	-	-	M	Soft KD
MOVE	SPEC	Rapid Punches	[4]6+P	10	11(5)	21	-5	-6	M	Calc:Hit/Blk
MOVE	HYPER	Super Optic Blast	236+KK	28	1	80	-3	-	M	
MOVE	HYPER	Super Optic Blast (air)	air 236+KK	29	1	77	+0	-7	M	
MOVE	HYPER	Mega Optic Blast	236+PP	35	1	108	KD	-25	M	Soft KD
MOVE	HYPER	Mega Optic Blast (air)	air 236+PP	29	1	92	KD	-9	M	Soft KD
