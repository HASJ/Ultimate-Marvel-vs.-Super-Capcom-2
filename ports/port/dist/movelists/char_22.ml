MVC2ML 1
CHAR	22	Sakura	full
ASSIST	alpha	Shououken (H)	Dash	Haru Ichiban	Pos:+384,Dmg:1,Mid
ASSIST	beta	Hadouken (H)	Projectile	Shinkuu Hadouken	Pos:+80,Dmg:14,Mid,Launch,Projectile
ASSIST	gamma	Shunpukyaku (H)	Expansion	Midare Zakura / Haru Ichiban / Shinkuu Hadouken	Pos:-16,Dmg:15,Mid,Launch
TRAIT	Dark Sakura (421+LK, a level 3 hyper) changes to the dark form and back.
TRAIT	In the dark form the commands turn round: Hadouken 214+P becomes 236+P, Shououken 236+P becomes 623+P, and Shinkuu Hadouken 214+PP becomes 236+PP.
TRAIT	Shunpukyaku and Hadouken in the air work once a jump unless she super jumps; the air Shououken is started by the computer only.
TRAIT	Ashura Senkuu goes forward with 623+PP or 623+KK and back with 421+PP or 421+KK: both buttons of the pair together, so a single button gives the Shououken.
TRAIT	Shun Goku Satsu (LP, LP, 6, LK) is a level 3 throwing hyper.
MOVE	NORM	Stand LP	5LP	5	2	6	+4	+3	M	
MOVE	NORM	Stand MP	5MP	7	1	16	+3	-2	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	11	5	22	-2	-9	M	
MOVE	NORM	Stand LK	5LK	6	4	7	+1	+0	M	
MOVE	NORM	Stand MK	5MK	8	6	14	Launch	-3	M	Launcher,Calc:Act
MOVE	NORM	Stand HK	5HK	11	9	14	+3	-4	M	
MOVE	NORM	Crouch LP	2LP	5	3	6	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	9	2	14	+3	-2	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	8	11	20	Launch	-12	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	3	9	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	7	6	15	-2	-7	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	11	8	20	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	5	8	10	-6	-7	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	10	14	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	5	18	+16	+11	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	8	10	-6	-7	M	Overhead
MOVE	NORM	Jump MK	j.MK	4	8	5	+18	+11	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	12	20	+11	+6	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Forward + HK standing	6+HK	29	6	19	-3	-8	M	Overhead
MOVE	SPEC	Shunpukyaku (LK)	214+LK	22	8	16	Launch	-6	M	
MOVE	SPEC	Shunpukyaku (HK)	214+HK	16	39(12)	16	Launch	-1	M	
MOVE	SPEC	Air Shunpukyaku (LK)	air 214+LK	8	15(6)	9	+16	+9	M	
MOVE	SPEC	Air Shunpukyaku (HK)	air 214+HK	10	25(7)	6	+13	+6	M	
MOVE	SPEC	Shououken (LP)	236+LP	5	16	27	Launch	-21	M	
MOVE	SPEC	Shououken (HP)	236+HP	9	24	-	Launch	-42	M	Calc:Act
MOVE	SPEC	Hadouken (LP)	214+LP	9	1	53	Launch	-26	M	Projectile,Calc:Blk
MOVE	SPEC	Hadouken (HP)	214+HP	9	1	69	Launch	-42	M	Projectile,Calc:Blk
MOVE	SPEC	Air Hadouken (LP)	air 214+LP	12	1	38	-12	-13	M	Projectile
MOVE	SPEC	Air Hadouken (HP)	air 214+HP	16	1	48	-22	-23	M	Projectile
MOVE	SPEC	Air Shououken (LP)	air 236+LP	9	12	-	Launch	-	C	
MOVE	SPEC	Air Shououken (HP)	air 236+HP	21	12	-	Launch	-	C	
MOVE	SPEC	Dark Shououken (LP)	623+LP	5	50	24	Launch	-21	M	
MOVE	SPEC	Dark Shououken (HP)	623+HP	9	24	-	Launch	-42	M	Calc:Act
MOVE	SPEC	Dark Hadouken (LP)	236+LP	9	1	53	-19	-26	M	Projectile
MOVE	SPEC	Dark Hadouken (HP)	236+HP	9	1	63	-29	-36	M	Projectile
MOVE	SPEC	Dark Air Hadouken (LP)	air 236+LP	5	1	45	-11	-18	M	AirFin,Projectile
MOVE	SPEC	Dark Air Hadouken (HP)	air 236+HP	9	1	41	-7	-14	M	AirFin,Projectile
MOVE	SPEC	Dark Air Shououken (LP)	air 623+LP	9	12	-	Launch	-	C	
MOVE	SPEC	Dark Air Shououken (HP)	air 623+HP	21	12	-	Launch	-	C	
MOVE	SPEC	Ashura Senkuu F (PP)	623+PP	-	-	64	-	-	M	Invuln:1-46F
MOVE	SPEC	Ashura Senkuu F (KK)	623+KK	-	-	57	-	-	M	Invuln:1-46F
MOVE	HYPER	Haru Ichiban	214+KK	16	54(28)	47	HKD	-83	M	
MOVE	HYPER	Dark Sakura Change	421+LK	-	-	81	-	-	M	Invuln:1-24F
MOVE	HYPER	Midare Zakura	236+PP	26	25	37	KD	-33	M	
MOVE	HYPER	Shinkuu Hadouken	214+PP	15	1	127	Launch	-60	M	
MOVE	HYPER	Dark Midare Zakura	236+KK	26	25	37	KD	-33	M	
MOVE	HYPER	Dark Shinkuu Hadouken	236+PP	17	1	82	KD	-5	M	Projectile
MOVE	HYPER	Shun Goku Satsu	LP, LP, 6, LK	-	-	104	-	-	C	Invuln:25-104F,Throw
NOTE	Shououken (HP): recovery continues in a later state, so it is not listed
NOTE	Dark Shououken (HP): recovery continues in a later state, so it is not listed
NOTE	Air Shououken (LP): recovery continues in a later state, so it is not listed
NOTE	Air Shououken (HP): recovery continues in a later state, so it is not listed
NOTE	Dark Air Shououken (LP): recovery continues in a later state, so it is not listed
NOTE	Dark Air Shououken (HP): recovery continues in a later state, so it is not listed
