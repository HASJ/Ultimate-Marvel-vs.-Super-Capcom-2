MVC2ML 1
CHAR	0c	Spider-Man	full
ASSIST	alpha	Web Ball (H)	Capture	Crawler Assault	Pos:+80,Dmg:12,Mid,Projectile
ASSIST	beta	Web Swing (H)	Expansion	Crawler Assault	Pos:+16,Dmg:22,Mid,KD,Invuln:1-10F
ASSIST	gamma	Spider Sting (H)	Anti-air	Crawler Assault	Pos:-48,Dmg:16,Mid,KD,Invuln:1-5F
TRAIT	Web Ball (236+P) and Web Swing (214+K) can be done on the ground and in the air.
TRAIT	Web Throw (63214+P, ground) is a web that swings a caught opponent over him; Ultimate Web Throw (214+PP) is the hyper grab.
TRAIT	Spider Sting (623+P) is a ground rising attack that is invulnerable on its first frames.
TRAIT	Maximum Spider (236+PP) works anywhere; Crawler Assault (236+KK) is ground only.
MOVE	NORM	Stand LP	5LP	3	2	11	-1	-2	M	
MOVE	NORM	Stand MP	5MP	5	3	30	Launch	-19	M	Launcher,Calc:Act
MOVE	NORM	Stand HP	5HP	9	4	33	Launch	-19	M	
MOVE	NORM	Stand LK	5LK	4	3	17	-8	-9	M	
MOVE	NORM	Stand MK	5MK	7	6	8	+5	+0	M	Calc:Act/Blk
MOVE	NORM	Stand HK	5HK	8	9	20	-4	-11	M	
MOVE	NORM	Crouch LP	2LP	3	3	10	-1	-2	M	
MOVE	NORM	Crouch MP	2MP	6	2	17	+3	-2	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	9	4	25	+0	-7	M	
MOVE	NORM	Crouch LK	2LK	5	2	10	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	6	2	25	Launch	-11	M	Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	10	4	35	KD	-17	M	Low
MOVE	NORM	Jump LP	j.LP	3	10	9	-7	-8	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	10	24	+8	+7	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	8	5	25	+12	+7	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	8	11	-7	-8	M	Overhead
MOVE	NORM	Jump MK	j.MK	5	6	21	+11	+10	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	8	6	35	-20	-25	M	Overhead,AirFin,Calc:Rec
MOVE	SPEC	Spider Sting (LP)	623+LP	5	17	27	KD	-36	M	Invuln:1-3F
MOVE	SPEC	Spider Sting (HP)	623+HP	8	24	45	KD	-51	M	Invuln:1-5F
MOVE	SPEC	Web Ball (LP)	236+LP	14	1	31	-8	-14	M	Projectile
MOVE	SPEC	Web Ball (HP)	236+HP	29	1	37	+30	-20	M	Projectile
MOVE	SPEC	Web Ball (air) (LP)	air 236+LP	19	1	19	-	-	M	Projectile
MOVE	SPEC	Web Ball (air) (HP)	air 236+HP	29	1	37	+54	+4	M	Projectile,Calc:Rec
MOVE	SPEC	Web Swing (LK)	214+LK	11	24	-	KD	-24	M	Invuln:1-8F
MOVE	SPEC	Web Swing (HK)	214+HK	15	26	-	KD	-19	M	Invuln:1-10F
MOVE	SPEC	Web Swing (air) (LK)	air 214+LK	11	24	61	KD	-32	M	Invuln:1-10F
MOVE	SPEC	Web Swing (air) (HK)	air 214+HK	15	26	61	KD	-33	M	Invuln:1-14F
MOVE	SPEC	Web Throw (LP)	63214+LP	25	1	103	KD	-8	M	Projectile,Invuln:29-56F;81-190F
MOVE	SPEC	Web Throw (HP)	63214+HP	20	1	40	KD	-191	M	Projectile,Invuln:24-51F;76-185F,Calc:Blk
MOVE	HYPER	Maximum Spider	236+PP	45	-	-	HKD	-44	M	Soft KD
MOVE	HYPER	Maximum Spider (air)	air 236+PP	45	-	-	HKD	-54	M	Soft KD
MOVE	HYPER	Crawler Assault	236+KK	32	61(20)	37	KD	-23	M	Calc:Rec
MOVE	HYPER	Ultimate Web Throw	214+PP	49	1	71	KD	-54	M	Projectile,Invuln:57-88F;115-138F
NOTE	Web Swing (LK): recovery continues in a later state, so it is not listed
NOTE	Web Swing (HK): recovery continues in a later state, so it is not listed
