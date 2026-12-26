MVC2ML 1
CHAR	1e	Akuma	full
ASSIST	alpha	Gou Hadouken (H)	Projectile	Messatsu Gou Hadou	Pos:+80,Dmg:14,Mid,Projectile
ASSIST	beta	Gou Shouryuuken (H)	Anti-air	Messatsu Gou Shouryuu	Pos:-48,Dmg:16,Mid,Launch,Invuln:1-18F
ASSIST	gamma	Tatsumaki Zankuukyaku (H)	Expansion	Messatsu Gou Rasen	Pos:+16,Dmg:5,Mid,KD
TRAIT	Only one ground Gou Hadouken can be on screen at a time; the air Zankuu Hadouken is separate.
TRAIT	Gou Shouryuuken hits several times; the hits left differ between hit and block.
TRAIT	Ashura Senkuu teleports forward (623) or back (421) with LK+HP (the longer slide) or LP+HK; it has no hitbox (both punches or both kicks are the hypers' buttons). Out of the air (cancelled from a Zankuu Hadouken) it glides down in an arc.
TRAIT	Messatsu Gou Hadou lasts longer the more buttons are pressed while the beam is out.
TRAIT	Shun Goku Satsu (LP, LP, 6, LK, HP) glides in and, if it catches, becomes a flurry of hits.
MOVE	NORM	Stand LP	5LP	5	3	3	+6	+5	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	4	7	14	-2	-7	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	6	8	16	+1	-6	M	
MOVE	NORM	Stand LK	5LK	7	10	6	-4	-5	M	
MOVE	NORM	Stand MK	5MK	6	16	8	+5	+0	M	Calc:Act
MOVE	NORM	Stand HK	5HK	10	8	7	+10	+3	M	
MOVE	NORM	Crouch LP	2LP	4	4	4	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	5	4	8	+7	+2	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	5	12	11	Launch	-5	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	6	4	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	6	6	8	+5	+0	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	7	6	26	KD	-14	M	Low
MOVE	NORM	Jump LP	j.LP	6	10	0	+10	+9	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	8	2	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	6	4	+14	+9	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	8	10	0	+8	+7	M	Overhead
MOVE	NORM	Jump MK	j.MK	10	7	9	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	6	8	+11	+6	M	Overhead,AirFin
MOVE	CMD	Zugai Hasatsu	6+HP	17	8	16	-1	-6	M	Overhead
MOVE	CMD	Hop Kick	6+HK	17	2	9	+8	+3	M	
MOVE	CMD	Jump Up MK	j.8MK	5	12	4	+16	+11	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump Up HK	j.8HK	13	6	9	+13	+8	M	Overhead,AirFin
MOVE	CMD	Jigoku Guruma	63214+HK	-	-	-	-	-	-	Throw
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Gou Hadouken (LP)	236+LP	13	1	43	-14	-21	M	Projectile
MOVE	SPEC	Gou Hadouken (HP)	236+HP	12	1	40	-11	-18	M	Projectile
MOVE	SPEC	Gou Shouryuuken (LP)	623+LP	5	14	36	KD	-32	M	Invuln:1-14F
MOVE	SPEC	Gou Shouryuuken (HP)	623+HP	2	25	62	Launch	-66	M	Invuln:1-18F
MOVE	SPEC	Tatsumaki Zankuukyaku (LK)	214+LK	3	18(6)	20	KD	-4	M	
MOVE	SPEC	Tatsumaki Zankuukyaku (HK)	214+HK	3	36(10)	20	KD	-4	M	
MOVE	SPEC	Tatsumaki Zankuukyaku in the air (LK)	air 214+LK	7	15(6)	19	+15	+8	M	
MOVE	SPEC	Tatsumaki Zankuukyaku in the air (HK)	air 214+HK	7	27(9)	7	+15	+8	M	
MOVE	SPEC	Zankuu Hadouken (LP)	air 236+LP	9	1	19	+10	+3	M	AirFin,Projectile
MOVE	SPEC	Zankuu Hadouken (HP)	air 236+HP	9	1	21	+8	+1	M	AirFin,Projectile
MOVE	SPEC	Ashura Senkuu F (LK+HP)	623+LK+HP	-	-	58	-	-	M	Invuln:1-46F;59-88F
MOVE	SPEC	Ashura Senkuu F (LP+HK)	623+LP+HK	-	-	51	-	-	M	Invuln:1-46F;59-88F
MOVE	SPEC	Ashura Senkuu B (LK+HP)	421+LK+HP	-	-	30	-	-	M	Invuln:1-46F;59-88F
MOVE	SPEC	Ashura Senkuu B (LP+HK)	421+LP+HK	-	-	32	-	-	M	Invuln:1-46F;59-88F
MOVE	SPEC	Tenma Kuujinkyaku (LK)	air 236+LK	13	11	12	+1	+0	M	Hard KD vs Air
MOVE	SPEC	Tenma Kuujinkyaku (HK)	air 236+HK	17	11	4	+12	+11	M	
MOVE	HYPER	Tenma Gou Zankuu	air 236+PP	17	1	87	KD	+5	M	Projectile
MOVE	HYPER	Shun Goku Satsu	LP, LP, 6, LK, HP	5	3	167	KD	-	M	Invuln:54-106F
MOVE	HYPER	Messatsu Gou Shouryuu	236+PP	5	58(40)	64	Launch	-54	M	Invuln:1-34F;50-55F,Calc:Rec
MOVE	HYPER	Messatsu Gou Hadou	214+PP	28	1	75	KD	-8	M	Projectile
MOVE	HYPER	Messatsu Gou Rasen	236+KK	25	42(22)	50	HKD	-88	M	
MOVE	HYPER	Messatsu Gou Rasen (air)	air 236+KK	25	9(5)	5	HKD	-88	M	
