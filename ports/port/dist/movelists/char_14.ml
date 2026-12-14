MVC2ML 1
CHAR	14	SonSon	full
ASSIST	alpha	Peach (L)	Heal	En'Ou	Pos:+112,Dmg:3,Mid,Projectile
ASSIST	beta	Shienbu (H)	Projectile	En'Ou	Pos:+80,Dmg:4,Mid,Projectile
ASSIST	gamma	Seiten Rengeki (H)	Anti-air	Tenchi Tsuukan	Pos:-48,Dmg:14,Mid,Launch
TRAIT	En'Ou (214+PP) grows SonSon into a giant monkey for 240 frames; the stick and buttons move it, and its attacks have heavy armor.
TRAIT	Pow (236+KK) sends out an effect, jumps on it and rides it.
TRAIT	Wall Walk (214+K) runs up the wall, across the top of the screen and down the other side; a button press jumps off the wall or dives at the opponent.
TRAIT	Fuusetsu Zan (mash P) lasts longer with every press: each press adds 2 frames during its first 30 frames.
TRAIT	Hofuku Zenshin (41236+K) walks forward for 30 frames (LK) or 40 frames (HK) with no hit of its own; an attack button cancels it into a normal attack.
MOVE	NORM	Stand LP	5LP	5	2	13	-1	-2	M	
MOVE	NORM	Stand MP	5MP	7	12(4)	23	-2	-7	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	10	2	42	-9	-16	M	
MOVE	NORM	Stand LK	5LK	5	2	13	-1	-2	M	
MOVE	NORM	Stand MK	5MK	7	13(4)	27	-8	-13	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	18	4	32	Launch	-18	M	
MOVE	NORM	Crouch LP	2LP	5	2	14	-2	-3	M	
MOVE	NORM	Crouch MP	2MP	7	4	24	-16	-17	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	11	3	28	KD	-13	M	Low
MOVE	NORM	Crouch LK	2LK	4	2	15	-1	-2	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	18	Launch	-4	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	11	2	32	Launch	-11	M	Launcher
MOVE	NORM	Jump LP	j.LP	5	6	14	-6	-7	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	2	17	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	6	17	+14	+9	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	8	14	+8	+7	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	2	18	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	2	21	-9	-10	M	Overhead,AirFin
MOVE	CMD	Forward HP	6+HP	10	2	31	Launch	-9	M	
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Shienbu	236+P	26	1	48	-17	-24	M	Projectile
MOVE	SPEC	Shienbu (air)	air 236+P	33	1	15	+15	+8	M	Projectile
MOVE	SPEC	Fuusetsu Zan	P mash	5	41(17)	26	-16	-17	M	
MOVE	SPEC	Fuusetsu Zan (air)	air P mash	5	41(23)	22	-4	-5	M	
MOVE	SPEC	Seiten Rengeki (LP)	623+LP	5	28	19	Launch	-28	M	
MOVE	SPEC	Seiten Rengeki (HP)	623+HP	5	28	25	Launch	-33	M	
MOVE	SPEC	Seiten Rengeki (air) (LP)	air 623+LP	8	24(20)	23	Launch	-23	M	
MOVE	SPEC	Seiten Rengeki (air) (HP)	air 623+HP	8	24	27	Launch	-	M	Calc:Hit
MOVE	SPEC	Hofuku Zenshin (LK)	41236+LK	-	-	51	-	-	M	
MOVE	SPEC	Hofuku Zenshin (HK)	41236+HK	-	-	61	-	-	M	
MOVE	SPEC	Kingin no Hisago	63214+P	17	44	60	KD	-43	M	
MOVE	SPEC	Wall Walk	214+K	-	-	130	-	-	M	Overhead
MOVE	SPEC	Giant LP (downward punch)	LP	11	7	20	KD	-9	M	Calc:Rec/Blk
MOVE	SPEC	Giant HP (uppercut)	HP	12	4	18	KD	-4	M	Calc:Rec/Blk
MOVE	SPEC	Giant Rush (K)	K	-	-	-	-	-	-	Soft KD
MOVE	HYPER	Tenchi Tsuukan	236+PP	13	1	95	KD	-39	M	Projectile
MOVE	HYPER	Tenchi Tsuukan (air)	air 236+PP	2	1	94	KD	-36	M	Projectile
MOVE	HYPER	Pow (ride the effect)	236+KK	21	1	313	KD	-45	M	Projectile
MOVE	HYPER	En'Ou (giant monkey)	214+PP	48	30	1	KD	-13	M	Invuln:5-54F,Dur:240F
NOTE	Giant Rush (K): the blows are effects that SonSon's rush spawns, not a box of his own, so it is listed without frame data
