MVC2ML 1
CHAR	12	Hayato	full
ASSIST	alpha	Shiden (H)	Expansion	Rasetsu Zan	Pos:+384,Dmg:10,Mid
ASSIST	beta	Guren (H)	Anti-air	Engetsu	Pos:+64,Dmg:8,Mid,Launch
ASSIST	gamma	Shiden (H)	Balance	Engetsu	Pos:+384,Dmg:10,Mid
TRAIT	His normals chain: 4+LP and 4+HP open his target combos (the Plasma Combos), up to six hits.
TRAIT	Shiden (236+P) is a two-stage slash that dashes in and then dashes again; Guren (623+P) is a rising slash.
TRAIT	Byakkou Hou (4,6+PP, ground) is a slash that throws the opponent when it connects.
TRAIT	Black Hayato (LP, HP, 4, LK, HK, ground) is a lunging grab that ends with a last hit on the held opponent.
TRAIT	Plasma Field (214+KK) is a field that lasts 600 frames; Rasetsu Zan (236+PP) is a run of slashes and Engetsu (236+KK) sends waves.
MOVE	NORM	Stand LP	5LP	8	3	12	+3	+2	M	
MOVE	NORM	Stand MP	5MP	8	4	38	-19	-24	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	14	3	22	+3	-4	M	
MOVE	NORM	Stand LK	5LK	5	2	18	-6	-7	M	
MOVE	NORM	Stand MK	5MK	7	2	20	-1	-6	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	13	22(5)	36	-12	-19	M	
MOVE	NORM	Crouch LP	2LP	8	3	16	-7	-8	M	
MOVE	NORM	Crouch MP	2MP	9	3	47	-28	-33	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	11	4	28	Launch	-14	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	6	4	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	6	4	16	-1	-6	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	14	4	37	KD	-11	M	Low
MOVE	NORM	Jump LP	j.LP	6	10	8	+9	+8	M	Overhead
MOVE	NORM	Jump MP	j.MP	10	4	14	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	14	6	12	+22	+15	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	10	6	-4	-5	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	8	11	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	4	14	+21	+14	M	Overhead,AirFin
MOVE	CMD	Back + standing LP	4+LP	13	2	22	-5	-10	M	
MOVE	CMD	Back + standing HP	4+HP	7	3	12	+10	+5	M	
MOVE	CMD	Forward + standing HP	6+HP	17	3	12	+10	+3	M	
MOVE	CMD	Jumping down + HK	j.2HK	17	9	12	-26	-33	M	Overhead
MOVE	CMD	Plasma Combo (4 hits)	4LP, LP, LP, LP	16	4	22	Launch	-12	C	Chain
MOVE	CMD	Plasma Combo (6 hits)	4LP, LP, LP, HK, LP, LP	47	4	48	Launch	-34	C	Overhead,Chain
MOVE	CMD	Plasma Combo (6 hits)	4LP, LP, HP, HK, LP, LP	47	4	48	Launch	-34	C	Overhead,Chain
MOVE	CMD	Plasma Combo (5 hits)	4HP, LP, HP, HP, HP	17	6	27	Launch	-15	C	Chain
MOVE	CMD	Plasma Combo (5 hits)	4HP, LP, HP, LK, HP	17	6	27	Launch	-15	C	Chain
MOVE	CMD	Air Throw	j.4/6+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Shiden (LP)	236+LP	8	25(6)	32	Launch	-17	M	Calc:Rec
MOVE	SPEC	Shiden (HP)	236+HP	11	25(6)	32	Launch	-17	M	Calc:Rec
MOVE	SPEC	Guren (LP)	623+LP	13	19	27	Launch	-26	M	
MOVE	SPEC	Guren (HP)	623+HP	16	35	40	Launch	-55	M	
MOVE	SPEC	Guren (air) (LP)	air 623+LP	13	19	32	Launch	-27	M	
MOVE	SPEC	Guren (air) (HP)	air 623+HP	16	35	45	Launch	-59	M	
MOVE	SPEC	Byakkou Hou	4,6+PP	-	-	36	-	-	M	Throw
MOVE	HYPER	Engetsu	236+KK	19	1	107	KD	-93	M	
MOVE	HYPER	Rasetsu Zan	236+PP	28	83(13)	40	Launch	-24	M	Calc:Rec
MOVE	HYPER	Plasma Field	214+KK	23	1	48	Launch	-25	M	Projectile,Dur:600F
MOVE	HYPER	Plasma Field (air)	air 214+KK	23	1	71	Launch	-41	M	Projectile,Dur:600F
MOVE	HYPER	Black Hayato	LP, HP, 4, LK, HK	21	1	24	KD	-6	M	
