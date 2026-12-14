MVC2ML 1
CHAR	00	Ryu	full
ASSIST	alpha	Shoryuken (H)	Anti-air	Shinkuu Hadouken	Pos:-48,Dmg:18,Mid,Launch,Invuln:1-14F,Shoryuken as the partner hits several times
ASSIST	beta	Hadouken (H)	Projectile	Shinkuu Hadouken	Pos:+80,Dmg:14,Mid,Projectile,One Hadouken; no second fireball while it is out
ASSIST	gamma	Tatsumaki Senpuukyaku (H)	Expansion	Shinkuu Tatsumaki Senpuukyaku	Pos:+16,Dmg:16,Mid,Launch
TRAIT	Only one ground Hadouken can be on screen at a time; the air Hadouken is separate.
TRAIT	Shoryuken hits several times; the number of hits left differs between hit and block.
TRAIT	Shinkuu Hadouken lasts longer the more buttons are mashed while it is out.
TRAIT	Shin Shoryuken dashes first; if the dash hits, it turns into the rush and the rising uppercut, otherwise it ends in a jump.
TRAIT	6+HP is a stepping punch with a second hit on the animation's mark.
MOVE	NORM	Stand LP	5LP	4	3	8	+4	+3	M	
MOVE	NORM	Stand MP	5MP	6	6	16	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	9	3	16	+6	-1	M	
MOVE	NORM	Stand LK	5LK	4	2	12	+0	-1	M	
MOVE	NORM	Stand MK	5MK	9	10	24	-5	-10	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	9	8	18	-1	-8	M	
MOVE	NORM	Crouch LP	2LP	4	3	9	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	7	4	10	+5	+0	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	10	5	21	Launch	-6	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	2	8	+4	+3	M	Low
MOVE	NORM	Crouch MK	2MK	7	3	13	+3	-2	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	10	4	33	KD	-19	M	Low
MOVE	NORM	Jump LP	j.LP	5	10	5	+6	+5	M	Overhead
MOVE	NORM	Jump MP	j.MP	10	11	-	+11	-	M	Overhead,Calc:Act
MOVE	NORM	Jump HP	j.HP	9	5	13	+11	+6	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	8	10	0	+7	+6	M	Overhead
MOVE	NORM	Jump MK	j.MK	10	7	9	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	6	8	+11	+6	M	Overhead,AirFin
MOVE	CMD	Collarbone Breaker	6+HP	23	8	20	+1	-6	M	Overhead
MOVE	CMD	Jumping Kick	6+HK	19	2	14	-4	-5	M	
MOVE	CMD	Jump Up MK	j.8MK	7	4	12	+17	+12	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump Up HK	j.8HK	8	6	13	+5	+4	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Hadouken (LP)	236+LP	7	1	41	-10	-17	M	Projectile
MOVE	SPEC	Hadouken (HP)	236+HP	7	1	43	-12	-19	M	Projectile
MOVE	SPEC	Shoryuken (LP)	623+LP	4	14	38	Launch	-34	M	Invuln:1-13F
MOVE	SPEC	Shoryuken (HP)	623+HP	5	22	59	Launch	-63	M	Invuln:1-14F
MOVE	SPEC	Tatsumaki Senpuukyaku (LK)	214+LK	12	3	25	Launch	-10	M	
MOVE	SPEC	Tatsumaki Senpuukyaku (HK)	214+HK	12	27(9)	25	Launch	-10	M	
MOVE	SPEC	Air Tatsumaki Senpuukyaku (LK)	air 214+LK	7	3	31	Launch	+8	M	AirFin
MOVE	SPEC	Air Tatsumaki Senpuukyaku (HK)	air 214+HK	7	27(9)	7	Launch	+8	M	AirFin
MOVE	SPEC	Air Hadouken (LP)	air 236+LP	11	1	49	-18	-25	M	AirFin,Projectile
MOVE	SPEC	Air Hadouken (HP)	air 236+HP	11	1	55	-24	-31	M	AirFin,Projectile
MOVE	HYPER	Shinkuu Hadouken	236+PP	27	1	111	KD	-16	M	Projectile
MOVE	HYPER	Shinkuu Hadouken (air)	air 236+PP	15	1	131	KD	-36	M	Projectile
MOVE	HYPER	Shinkuu Tatsumaki Senpuukyaku	214+KK	29	108	11	KD	-4	M	
MOVE	HYPER	Shin Shoryuken	623+PP	16	42	43	KD	-56	M	Invuln:1-25F
NOTE	Jump MP: recovery continues in a later state, so it is not listed
