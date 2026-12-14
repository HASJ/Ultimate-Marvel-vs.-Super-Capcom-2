MVC2ML 1
CHAR	3a	Servbot	full
ASSIST	alpha	Engo Kougeki (L)	Projectile	Lunch Rush	Pos:+384,Dmg:1,Mid,Wall,Projectile
ASSIST	beta	Kobun Fire (H)	Anti-air	Rushing King Kobun	Pos:-16,Dmg:2,Mid,KD
ASSIST	gamma	Kobun Fire (L)	Balance	Lunch Rush	Pos:-16,Dmg:2,Mid,KD
TRAIT	Kobun Fire (236+P) works in the air too, once a jump, and not while the last shot is still counting down.
TRAIT	Paper Planes (236+Start) throws out a shot and ends with a step back; in the port Start goes with LK, the taunt chord.
TRAIT	Bull Mover (236+K) is a roll along the ground that hits several times; King Kobun (236+KK) is a hyper steered with the stick.
TRAIT	Lunch Rush (236+PP) is different for each partner type picked: the gamma type's is a burst of pieces, the beta type's pieces from above.
TRAIT	His dash can be followed by a second one while time is left; his strong punch works standing or in the air.
MOVE	NORM	Stand LP	5LP	7	4	4	+4	+3	M	Calc:Hit/Blk
MOVE	NORM	Stand MP	5MP	7	4	4	+11	+6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	9	4	36	Launch	-22	M	Launcher
MOVE	NORM	Stand LK	5LK	7	4	4	+4	+3	M	Calc:Hit/Blk
MOVE	NORM	Stand MK	5MK	7	4	4	+11	+6	M	Calc:Act
MOVE	NORM	Stand HK	5HK	9	4	36	Launch	-22	M	Launcher
MOVE	NORM	Crouch LP	2LP	7	6	21	-15	-16	M	Calc:Hit
MOVE	NORM	Crouch MP	2MP	7	6	21	-8	-13	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	13	4	32	KD	-6	M	Low
MOVE	NORM	Crouch LK	2LK	7	6	21	-15	-16	M	Low
MOVE	NORM	Crouch MK	2MK	7	6	21	-8	-13	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	13	4	32	KD	-6	M	Low
MOVE	NORM	Jump LP	j.LP	5	6	12	+1	+0	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	4	20	+13	+8	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	4	40	+14	+7	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	3	4	24	-6	-7	M	Overhead
MOVE	NORM	Jump MK	j.MK	3	8	28	-7	-9	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	4	40	+13	+6	M	Overhead,AirFin,Calc:Rec
MOVE	SPEC	Kobun Fire (LP)	236+LP	18	1	67	-30	-45	M	Soft KD
MOVE	SPEC	Kobun Fire (HP)	236+HP	18	1	67	-30	-43	M	Soft KD
MOVE	SPEC	Kobun Fire (air) (LP)	air 236+LP	18	1	67	-1	-8	M	Soft KD
MOVE	SPEC	Kobun Fire (air) (HP)	air 236+HP	18	1	67	-39	-46	M	Soft KD
MOVE	SPEC	Engo Kougeki, punch	214+P	1	1	69	KD	-5	M	Projectile
MOVE	SPEC	Paper Planes (L)	236+Start	-	-	62	-	-	M	Projectile
MOVE	SPEC	Paper Planes (H)	236+Start	-	-	62	-	-	M	Projectile
MOVE	SPEC	Bull Mover (LK)	236+LK	19	61(33)	79	Launch	-105	M	
MOVE	SPEC	Bull Mover (HK)	236+HK	19	61(33)	79	Launch	-89	M	
MOVE	HYPER	Lunch Rush	236+PP	4	2	343	Launch	-110	M	
MOVE	HYPER	King Kobun	236+KK	52	5	0	KD	+22	M	Dur:600F
