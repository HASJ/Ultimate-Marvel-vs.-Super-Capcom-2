MVC2ML 1
CHAR	1b	Chun-Li	full
ASSIST	alpha	Kikou Ken (H)	Projectile	Kikoushou	Pos:+80,Dmg:12,Mid,Projectile
ASSIST	beta	Tenshoukyaku (H)	Anti-air	Hazan Tenshoukyaku	Pos:-64,Dmg:5,Mid,Launch,Invuln:4-5F
ASSIST	gamma	Sen'en Shuu (H)	Expansion	Senretsukyaku	Pos:+48,Dmg:16,Overhead,KD
TRAIT	Hyakuretsukyaku (mash K) works on the ground or in the air, once a jump in the air.
TRAIT	Shichisei Ranka (air 236+KK) is a dash that catches the opponent and throws them away.
TRAIT	Kikoushou (236+PP) is a shot held while the kicks are pressed; Senretsukyaku (236+KK) is longer while the buttons are pressed.
TRAIT	Hazan Tenshoukyaku (623+KK) leaps up kicking.
TRAIT	Forward + HP is Reishiki Kikou Ken; Jump HK with the stick down is a head stomp and with the stick forward is Kaku Yoku Da.
MOVE	NORM	Stand LP	5LP	3	3	9	+3	+2	M	
MOVE	NORM	Stand MP	5MP	5	5	13	+1	-4	M	Calc:Act
MOVE	NORM	Stand HP	5HP	8	4	17	-9	-3	M	
MOVE	NORM	Stand LK	5LK	4	4	9	-1	-2	M	
MOVE	NORM	Stand MK	5MK	6	4	14	+1	-4	M	Calc:Act
MOVE	NORM	Stand HK	5HK	8	9	28	Launch	-14	M	Launcher
MOVE	NORM	Crouch LP	2LP	3	4	8	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	6	4	12	+3	-2	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	8	4	17	-9	-3	M	
MOVE	NORM	Crouch LK	2LK	5	4	11	-3	-4	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	18	+1	-4	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	9	4	23	KD	-9	M	Low
MOVE	NORM	Jump LP	j.LP	3	9	4	-1	-2	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	6	11	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	7	4	16	-1	-6	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	8	6	-2	-3	M	Overhead
MOVE	NORM	Jump MK	j.MK	4	10	10	+16	+11	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	14(11)	17	+16	+11	M	
MOVE	CMD	Reishiki Kikou Ken	6+HP	11	1	38	Launch	-14	M	
MOVE	CMD	Down-back + HK	1+HK	34	18	4	Launch	-1	M	Overhead
MOVE	CMD	Head Stomp	j.2HK	1	16	0	+14	+9	M	Overhead
MOVE	CMD	Kaku Yoku Da	j.6HK	9	8	9	+16	+11	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Kikou Ken	41236+P	22	1	37	-6	-13	M	Projectile
MOVE	SPEC	Tenshoukyaku (LK)	623+LK	4	21(15)	36	Launch	-35	M	Invuln:4-5F
MOVE	SPEC	Tenshoukyaku (HK)	623+HK	4	36(25)	37	Launch	-50	M	Invuln:4-5F
MOVE	SPEC	Sen'en Shuu (LK)	63214+LK	41	6	19	KD	-7	M	Overhead
MOVE	SPEC	Sen'en Shuu (HK)	63214+HK	25	10	23	KD	-13	M	Overhead
MOVE	SPEC	Hyakuretsukyaku (LK)	K mash	4	50(22)	21	Launch	-12	M	
MOVE	SPEC	Hyakuretsukyaku (HK)	K mash	8	40(19)	25	Launch	-18	M	
MOVE	SPEC	Hyakuretsukyaku (air)	air K mash	3	51(26)	8	Launch	+7	M	
MOVE	HYPER	Kikoushou	236+PP	27	1	135	KD	-41	M	Projectile,Invuln:87-97F
MOVE	HYPER	Senretsukyaku	236+KK	27	65(31)	40	HKD	-26	M	Calc:Act/Rec
MOVE	HYPER	Hazan Tenshoukyaku	623+KK	5	74(66)	34	KD	-70	M	Invuln:6-7F;31-33F;39-41F;47-49F;55-57F;63-69F;75-79F,Calc:Blk
