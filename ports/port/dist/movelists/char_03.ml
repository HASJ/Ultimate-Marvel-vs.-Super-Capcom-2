MVC2ML 1
CHAR	03	Morrigan	full
ASSIST	alpha	Shadow Blade (H)	Anti-air	Silhouette Blade	Pos:-48,Dmg:12,Mid,KD
ASSIST	beta	Soul Fist (H)	Projectile	Finishing Shower	Pos:+80,Dmg:15,Mid,Projectile
ASSIST	gamma	Soul Fist (H)	Balance	Silhouette Blade	Pos:+80,Dmg:15,Mid,Projectile
TRAIT	Soul Fist (236+P) and Shadow Blade (623+P) use the same command in the air; each air version has a row of its own.
TRAIT	Vector Drain (63214+P) is a command throw that catches the opponent with a drain of its own.
TRAIT	Shell Kick (air 214+K) is a dive with an overhead hit.
TRAIT	Shell Pierce (j.2HK) bounces off the opponent; after it her air normals are not counted until she lands.
TRAIT	Darkness Illusion (236+KK) is a dash that hits on the ground and in the air; in the air its last hit is a separate hit.
TRAIT	Finishing Shower (236+PP) throws a stream of shots; each one's head and tail hit separately.
MOVE	NORM	Stand LP	5LP	3	3	5	+4	+3	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	7	6	15	-2	-7	M	Calc:Act
MOVE	NORM	Stand HP	5HP	9	6	22	+26	-8	M	
MOVE	NORM	Stand LK	5LK	3	2	7	+3	+2	M	
MOVE	NORM	Stand MK	5MK	6	3	21	-2	-7	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	8	6	27	Launch	-15	M	WB vs Air
MOVE	NORM	Crouch LP	2LP	4	4	4	+6	+5	M	
MOVE	NORM	Crouch MP	2MP	4	3	16	+3	-2	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	7	6	24	Launch	-12	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	3	11	-2	-3	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	17	+2	-3	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	11	4	24	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	3	8	16	-6	-7	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	6	16	+11	+10	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	12	4	19	+13	+8	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	11	10	+5	+4	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	4	13	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	4	21	+13	+8	M	Overhead,AirFin
MOVE	CMD	Hop Kick	6+HK	14	21	22	KD	-11	M	
MOVE	CMD	Down-back Heavy Punch	1+HP	7	4	22	+3	-4	M	
MOVE	CMD	Jump Down HK (stop)	j.2HK	13	7	12	+18	+13	M	Overhead,AirFin
MOVE	SPEC	Soul Fist (LP)	236+LP	16	1	35	+0	-7	M	Projectile
MOVE	SPEC	Soul Fist (HP)	236+HP	16	1	35	+0	-7	M	Projectile
MOVE	SPEC	Soul Fist (air) (LP)	air 236+LP	11	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Soul Fist (air) (HP)	air 236+HP	11	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Shadow Blade (LP)	623+LP	4	12	32	KD	-26	M	
MOVE	SPEC	Shadow Blade (HP)	623+HP	4	26	48	KD	-54	M	
MOVE	SPEC	Shadow Blade (air) (LP)	air 623+LP	7	12	43	KD	-	M	Calc:Hit
MOVE	SPEC	Shadow Blade (air) (HP)	air 623+HP	4	18	50	KD	-	M	Calc:Hit
MOVE	SPEC	Vector Drain	63214+P	-	-	32	-	-	M	Throw
MOVE	SPEC	Diagonal Soul Fist (LP)	214+LP	16	1	35	+2	-7	M	Projectile,Calc:Blk
MOVE	SPEC	Diagonal Soul Fist (HP)	214+HP	16	1	35	+0	-7	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Horizontal Aerial Soul Fist (LP)	air 214+LP	11	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Horizontal Aerial Soul Fist (HP)	air 214+HP	11	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Soul Drain	236+K	26	1	35	+0	-7	M	Projectile
MOVE	SPEC	Aerial Soul Drain (LK)	air 236+LK	21	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Aerial Soul Drain (HK)	air 236+HK	21	1	44	-	-	M	AirFin,Projectile
MOVE	SPEC	Shell Kick (air)	air 214+K	13	-	-	+21	+14	M	Overhead
MOVE	HYPER	Darkness Illusion	236+KK	30	38	20	KD	-39	M	Calc:Act/Rec
MOVE	HYPER	Darkness Illusion (air)	air 236+KK	22	28	34	KD	-44	M	
MOVE	HYPER	Finishing Shower	236+PP	33	1	128	KD	-40	M	Projectile
MOVE	HYPER	Silhouette Blade	623+PP	19	1	74	KD	-39	M	Projectile
MOVE	HYPER	Mirror Image	2,2+PP	-	-	81	-	-	M	
NOTE	Shell Kick (air): recovery continues in a later state, so it is not listed
NOTE	Shell Kick (air): stays active until it lands, so the active frames are not listed
