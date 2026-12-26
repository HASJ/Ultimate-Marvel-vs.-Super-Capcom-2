MVC2ML 1
CHAR	16	Marrow	full
ASSIST	alpha	Bone-merang (H)	Projectile	Bone Burst	Pos:+80,Dmg:5,Mid,Projectile
ASSIST	beta	Towering Spine (H)	Anti-air	Bone Burst	Pos:-48,Dmg:4,Mid,Launch
ASSIST	gamma	Ricochet Slash (H)	Expansion	Stinger Bones	Pos:+16,Dmg:5,Mid
TRAIT	Bone-merang (236+P) also works in the air, once a jump unless super jumping, and not while one is already out.
TRAIT	Ricochet Slash (214+K) is a leap to the far side of the screen.
TRAIT	Ride and Slash (63214+P) is a leap that throws the opponent if it catches them, from the ground or the air.
TRAIT	Bone Burst (214+PP) is a hyper that works from the ground or the air.
MOVE	NORM	Stand LP	5LP	4	4	10	+2	+1	M	
MOVE	NORM	Stand MP	5MP	7	2	16	+5	+0	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	11	3	32	Launch	-22	M	
MOVE	NORM	Stand LK	5LK	4	2	9	+3	+2	M	
MOVE	NORM	Stand MK	5MK	6	2	19	+2	-3	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	18	3	20	+4	-3	M	
MOVE	NORM	Crouch LP	2LP	4	2	12	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	7	4	15	+2	-3	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	9	4	32	Launch	-14	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	2	10	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	6	2	18	Launch	+0	M	Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	8	3	24	KD	-7	M	Low
MOVE	NORM	Jump LP	j.LP	4	3	14	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	7	2	9	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	6	16	+17	+12	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	8	10	+9	+8	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	2	15	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	4	17	+10	+9	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Bone-merang (LP)	236+LP	37	1	13	+0	-7	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Bone-merang (HP)	236+HP	37	1	13	+0	-7	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Bone-merang (air) (LP)	air 236+LP	36	1	2	-	-	M	Projectile
MOVE	SPEC	Bone-merang (air) (HP)	air 236+HP	36	1	2	-	-	M	Projectile
MOVE	SPEC	Towering Spine	623+P	16	24	30	Launch	-36	M	
MOVE	SPEC	Ricochet Slash (LK)	214+LK	40	21	16	-	-	M	
MOVE	SPEC	Ricochet Slash (HK)	214+HK	48	4	-	KD	-35	M	Calc:Act
MOVE	SPEC	Ride and Slash	63214+P	30	15	16	KD	-30	M	
MOVE	SPEC	Ride and Slash (air)	air 63214+P	30	24	16	KD	-28	M	Projectile
MOVE	HYPER	Stinger Bones	236+PP	28	-	80	HKD	-37	M	Projectile,Calc:Rec
MOVE	HYPER	Bone Burst	214+PP	29	1	50	Launch	-6	M	
MOVE	HYPER	Bone Burst (air)	air 214+PP	29	1	60	Launch	-15	M	
NOTE	Ricochet Slash (HK): recovery continues in a later state, so it is not listed
