MVC2ML 1
CHAR	27	Ken	full
ASSIST	alpha	Shouryuuken (H)	Anti-air	Shinryuuken	Pos:-48,Dmg:20,Mid,KD,Invuln:1-34F
ASSIST	beta	Hadouken (H)	Projectile	Shouryuu Reppa	Pos:-16,Dmg:12,Mid,Projectile
ASSIST	gamma	Tatsumaki Senpuukyaku (H)	Expansion	Shouryuu Reppa	Pos:-48,Dmg:4,Mid,KD
TRAIT	Only one ground Hadouken can be on screen at a time; the air Hadouken is separate.
TRAIT	Shouryuuken hits several times; the hits left differ between hit and block.
TRAIT	Tatsumaki Senpuukyaku spins three times and can be done in the air with the same command.
TRAIT	Zenpou Tenshin is a hop forward (longer with the heavy punch) and has no hitbox.
TRAIT	Shippuu Jinraikyaku is a run of kicks, longer for the buttons pressed while it goes on.
MOVE	NORM	Stand LP	5LP	4	3	8	+1	+0	M	
MOVE	NORM	Stand MP	5MP	6	6	16	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	9	3	16	+6	-1	M	
MOVE	NORM	Stand LK	5LK	4	2	12	-2	-3	M	
MOVE	NORM	Stand MK	5MK	7	9	20	-8	-13	M	Calc:Act
MOVE	NORM	Stand HK	5HK	14	4	24	KD	-10	M	WB
MOVE	NORM	Crouch LP	2LP	4	3	9	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	7	4	10	+5	+0	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	10	5	21	Launch	-6	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	2	8	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	7	3	13	+3	-2	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	10	4	33	KD	-19	M	Low
MOVE	NORM	Jump LP	j.LP	5	10	5	+6	+5	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	8	2	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	5	13	+20	+13	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	10	4	+14	+9	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	3	13	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	6	14	-1	-6	M	Overhead,AirFin
MOVE	CMD	Inazuma Kick	6+HK	13	8	12	+3	-2	M	Overhead,GB vs Air
MOVE	CMD	Jump Up MK	j.8MK	7	12	12	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump Up HK	j.8HK	10	6	13	+19	+12	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Hadouken (LP)	236+LP	12	1	40	-11	-18	M	Projectile
MOVE	SPEC	Hadouken (HP)	236+HP	12	1	43	-14	-21	M	Projectile
MOVE	SPEC	Shouryuuken (LP)	623+LP	5	18	32	KD	-32	M	Invuln:1-22F
MOVE	SPEC	Shouryuuken (HP)	623+HP	3	32	55	HKD	-67	M	Soft KD,Invuln:1-34F
MOVE	SPEC	Tatsumaki Senpuukyaku (LK)	214+LK	3	36(10)	32	KD	-36	M	
MOVE	SPEC	Tatsumaki Senpuukyaku (HK)	214+HK	3	36(10)	44	KD	-62	M	
MOVE	SPEC	Tatsumaki Senpuukyaku in the air (LK)	air 214+LK	7	10(4)	18	+17	+16	M	
MOVE	SPEC	Tatsumaki Senpuukyaku in the air (HK)	air 214+HK	7	26(8)	2	+17	+16	M	
MOVE	SPEC	Zenpou Tenshin (LP)	214+LP	-	-	25	-	-	M	
MOVE	SPEC	Zenpou Tenshin (HP)	214+HP	-	-	27	-	-	M	
MOVE	HYPER	Shouryuu Reppa	236+PP	6	62(38)	60	KD	-54	M	Invuln:1-17F,Calc:Rec
MOVE	HYPER	Shinryuuken	236+KK	10	51	57	HKD	-78	M	Invuln:1-70F
MOVE	HYPER	Shippuu Jinraikyaku	214+KK	14	126(43)	38	KD	-24	M	Invuln:1-11F,Calc:Rec
