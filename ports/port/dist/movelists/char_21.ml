MVC2ML 1
CHAR	21	Charlie	full
ASSIST	alpha	Sonic Boom (H)	Projectile	Sonic Break	Pos:+80,Dmg:12,Mid,Projectile
ASSIST	beta	Somersault Shell (H)	Anti-air	Somersault Justice	Pos:-48,Dmg:10,Mid,Launch,Invuln:1-6F
ASSIST	gamma	Sonic Boom (H)	Balance	Sonic Break	Pos:+80,Dmg:12,Mid,Projectile,Same Sonic Boom as Alpha; classed as a Balance assist
TRAIT	Sonic Boom and Somersault Shell are charge moves: hold back (or down), then press forward (or up) with the button.
TRAIT	6+HK slides forward and 4+HK hops; the hop is an overhead.
TRAIT	Sonic Break throws a run of Sonic Booms, more of them for each button pressed.
TRAIT	Somersault Justice is a rush of hits that ends in a Somersault Shell.
TRAIT	Crossfire Blitz is a dash that grabs the opponent.
MOVE	NORM	Stand LP	5LP	5	3	4	+5	+4	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	6	10	9	+2	-3	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	8	11	9	+5	-2	M	
MOVE	NORM	Stand LK	5LK	5	3	12	-3	-4	M	
MOVE	NORM	Stand MK	5MK	8	2	14	+3	-2	M	Calc:Act
MOVE	NORM	Stand HK	5HK	9	4	22	-1	-8	M	
MOVE	NORM	Crouch LP	2LP	4	2	8	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	6	2	12	+5	+0	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	9	4	21	Launch	-5	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	6	6	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	6	2	20	-3	-8	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	8	4	24	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	5	10	5	-3	-4	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	2	11	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	8	4	16	+16	+11	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	8	6	+11	+10	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	2	12	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	11	11	+16	+11	M	Overhead,AirFin
MOVE	CMD	Forward Heavy Punch	6+HP	13	4	20	+1	-6	M	Calc:Blk
MOVE	CMD	Forward HK (slide)	6+HK	10	8	11	+6	-1	M	
MOVE	CMD	Back Heavy Kick (hop)	4+HK	23	10	17	-8	-13	M	Overhead
MOVE	CMD	Down + LK in the air	j.2LK	5	10	6	+8	+7	M	Overhead
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Sonic Boom	[4]6+P	9	1	29	-1	-8	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Somersault Shell (LK)	[2]8+LK	7	15	42	Launch	-24	M	Invuln:1-6F
MOVE	SPEC	Somersault Shell (HK)	[2]8+HK	7	18(15)	55	Launch	-43	M	Invuln:1-6F,Calc:Blk
MOVE	SPEC	Moonsault Slash (LK)	air 896+LK	16	7	4	KD	+12	M	AirFin
MOVE	SPEC	Moonsault Slash (HK)	air 896+HK	18	7	4	KD	+12	M	AirFin
MOVE	HYPER	Sonic Break	236+PP	33	1	55	+8	+9	M	Projectile
MOVE	HYPER	Somersault Justice	214+KK	9	77(52)	49	KD	-61	M	Invuln:6-15F
MOVE	HYPER	Crossfire Blitz	236+KK	23	15	20	HKD	-3	M	
