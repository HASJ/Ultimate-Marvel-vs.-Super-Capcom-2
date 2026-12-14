MVC2ML 1
CHAR	2f	Silver Samurai	full
ASSIST	alpha	Hyakuretsutou (H)	Ground	Hyper Hyakuretsutou	Pos:-48,Dmg:4,Mid,Launch,Projectile
ASSIST	beta	Shuriken (H)	Projectile	Cho-Shuriken	Pos:+80,Dmg:16,Mid,AirFin,Projectile
ASSIST	gamma	Crouching HP (H)	Launcher	Raimeiken / Hyougaken / Homuraken	Pos:-48,Dmg:13,Mid,Launch,Launcher
TRAIT	Toki hyper combos (214+P lightning, 214+LK ice, 214+HK fire) put an element on him for 1152 frames; repeating one raises its level, up to 2.
TRAIT	Each element changes his attack and defence power, ice adds armor, and Raimeiken (236+KK) becomes Hyougaken (ice) or Homuraken (fire).
TRAIT	Shuriken (236+P) works in the air too; Cho-Shuriken (236+PP) works in the air only with the lightning element.
TRAIT	Hyakuretsutou (623+P or mash P) can be followed by Running Hyakuretsutou (6,6+P) while its dash timer runs.
TRAIT	His heavy punch can follow with a lunge, his heavy kick hops, and the crouching light punch chains into a second hit.
MOVE	NORM	Stand LP	5LP	5	3	20	-11	-12	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	8	12(4)	34	-17	-22	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	11	2	45	-22	-29	M	
MOVE	NORM	Stand LK	5LK	4	4	16	-8	-9	M	Calc:Blk
MOVE	NORM	Stand MK	5MK	9	5	22	-8	-13	M	Calc:Act/Blk
MOVE	NORM	Stand HK	5HK	16	1	31	Launch	-14	M	
MOVE	NORM	Crouch LP	2LP	4	3	13	-4	-5	M	Low
MOVE	NORM	Crouch MP	2MP	11	3	24	-8	-13	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	11	2	37	Launch	-21	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	3	12	-3	-4	M	
MOVE	NORM	Crouch MK	2MK	8	2	22	Launch	-10	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	11	3	34	KD	-19	M	Low
MOVE	NORM	Jump LP	j.LP	6	10	16	-14	-15	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	9	12	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	10	2	243	-14	-19	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	5	18	4	+6	+5	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	2	14	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	1	-	+16	+9	M	Overhead,AirFin
MOVE	SPEC	Shuriken	236+P	14	1	49	-11	-4	M	AirFin,Projectile
MOVE	SPEC	Hyakuretsutou	P mash	5	53(23)	17	-3	-11	M	Projectile
MOVE	SPEC	Running Hyakuretsutou	6,6+P	1	43(23)	66	Launch	-48	M	Calc:Rec
MOVE	HYPER	Raimeiken	236+KK	21	1	125	Launch	-3	M	Projectile
MOVE	HYPER	Cho-Shuriken	236+PP	22	1	77	Launch	-42	M	AirFin,Projectile
MOVE	HYPER	Cho-Shuriken (air)	air 236+PP	13	-	35	Launch	-	C	AirFin,Projectile
MOVE	HYPER	Toki-Rai / Toki-Hyo / Toki-En (P / LK / HK)	214+KK/PP	-	-	95	-	-	M	Dur:1152F,Armor
NOTE	Jump HK: start-up or recovery depends on a held button or a code timer
