MVC2ML 1
CHAR	0e	Venom	full
ASSIST	alpha	Venom Fang (L)	Expansion	Death Bite	Pos:-48,Dmg:5,Mid,Invuln:11F
ASSIST	beta	Venom Rush (L)	Variety	Death Bite	Pos:-48,Dmg:6,Mid,Launch,Projectile
ASSIST	gamma	Launcher (H)	Launcher	Death Bite	Pos:-48,Dmg:10,Mid,Launch
TRAIT	Venom Fang (236+P) works on the ground and in the air; Venom Rush (236+K) is ground only, and he and the symbiote hit along the floor for as long as he stays in the move.
TRAIT	Web Throw (63214+P, ground) catches the opponent and slams him; mashing the buttons gives the slam a record of its own.
TRAIT	Venom Web (236+PP, ground) throws four webs; the first one catches, and he then dives onto the webbed opponent.
TRAIT	Death Bite (236+KK, ground) is a chain of hits, each set ahead of the one before, for as long as he stays in the move and has hits left.
TRAIT	Standing MK and HK each have a second hit.
MOVE	NORM	Stand LP	5LP	4	3	10	-1	-2	M	
MOVE	NORM	Stand MP	5MP	8	4	20	Launch	-10	M	Launcher,Calc:Act
MOVE	NORM	Stand HP	5HP	13	8	33	Launch	-15	M	
MOVE	NORM	Stand LK	5LK	4	3	12	-3	-4	M	
MOVE	NORM	Stand MK	5MK	7	11	20	-5	-10	M	Calc:Act
MOVE	NORM	Stand HK	5HK	12	14	30	-8	-15	M	
MOVE	NORM	Crouch LP	2LP	4	3	10	-1	-2	M	
MOVE	NORM	Crouch MP	2MP	7	5	20	-1	-6	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	12	8	32	Launch	-14	M	
MOVE	NORM	Crouch LK	2LK	6	3	12	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	8	5	18	-4	-9	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	11	4	27	KD	-13	M	Low
MOVE	NORM	Jump LP	j.LP	4	10	8	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	8	8	9	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	12	9	22	+18	+13	M	Overhead,Calc:Rec
MOVE	NORM	Jump LK	j.LK	4	9	8	-5	-6	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	9	16	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	11	12	18	+18	+13	M	Overhead,AirFin,Calc:Rec
MOVE	SPEC	Venom Fang (LP)	236+LP	11	19	23	Launch	-8	M	Invuln:11F
MOVE	SPEC	Venom Fang (HP)	236+HP	15	29	23	Launch	-9	M	Invuln:15F
MOVE	SPEC	Venom Fang (air) (LP)	air 236+LP	11	19	23	Launch	-13	M	
MOVE	SPEC	Venom Fang (air) (HP)	air 236+HP	11	30	-	Launch	-12	M	
MOVE	SPEC	Venom Rush (LK)	236+LK	24	1	56	Launch	-21	M	Projectile
MOVE	SPEC	Venom Rush (HK)	236+HK	24	-	36	Launch	-13	M	Projectile,Calc:St/Rec/Hit/Blk
MOVE	SPEC	Web Throw (LP)	63214+LP	23	1	103	KD	-156	M	Projectile,Invuln:31-106F;140-151F,Calc:Blk
MOVE	SPEC	Web Throw (HP)	63214+HP	23	1	49	KD	-156	M	Projectile,Invuln:31-106F;140-151F,Calc:Hit/Blk
MOVE	HYPER	Venom Web	236+PP	72	59(34)	-	HKD	-36	M	
MOVE	HYPER	Death Bite	236+KK	18	2	84	HKD	-44	M	Invuln:43-44F
NOTE	Venom Fang (air) (HP): recovery continues in a later state, so it is not listed
NOTE	Venom Web: start-up or recovery depends on a held button or a code timer
