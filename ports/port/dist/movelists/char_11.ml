MVC2ML 1
CHAR	11	Jill	full
ASSIST	alpha	Heal (H)	Heal	Rocket Launcher	Pos:+112
ASSIST	beta	Charging Stars (H)	Dash	Hyper Charging Stars	Pos:+384,Dmg:8,Mid,Launch
ASSIST	gamma	Grenade Launcher (H)	Projectile	Rocket Launcher	Pos:+16,Dmg:16,Mid,KD,Projectile
TRAIT	Return Fire (63214+P, ground) is a counter: she flashes while it waits, and a hit she takes then throws the opponent with a run of hits.
TRAIT	Cerberus Escape (236+LK) and Crow Escape (236+HK) call a dog along the ground and crows from above; Zombie Escape (214+K) sends a zombie that takes hold of whoever it touches and carries him off.
TRAIT	Charging Stars (236+P) works in the air as well as on the ground, with a finishing hit when the rush ends; Grenade Launcher (623+P) is ground only.
TRAIT	Tyrant Escape (214+KK) reaches out a hand that holds the opponent through a run of hits, then asks for a second command that finishes it with a rocket.
TRAIT	Hyper Charging Stars (236+PP) rushes on the ground and in the air; Rocket Launcher (236+KK) fires rockets.
MOVE	NORM	Stand LP	5LP	4	2	7	+5	+4	M	
MOVE	NORM	Stand MP	5MP	4	2	15	+4	-1	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	7	2	18	+7	+0	M	
MOVE	NORM	Stand LK	5LK	4	2	11	+1	+0	M	
MOVE	NORM	Stand MK	5MK	6	5	15	+4	-1	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	10	5	15	+5	-2	M	
MOVE	NORM	Crouch LP	2LP	4	2	8	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	4	2	15	+4	-1	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	5	2	18	Launch	+1	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	2	8	+4	+3	M	Low
MOVE	NORM	Crouch MK	2MK	7	2	15	+4	-1	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	10	9	18	KD	-9	M	Low
MOVE	NORM	Jump LP	j.LP	6	10	14	+6	+5	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	8	14	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	4	24	+17	+10	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	6	10	14	-12	-13	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	8	14	+18	+11	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	14	9	15	+18	+11	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Cerberus Escape	236+LK	2	1	42	Launch	+11	M	Projectile
MOVE	SPEC	Crow Escape	236+HK	2	1	51	+8	+1	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Zombie Escape (LK)	214+LK	37	1	7	+23	+16	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Zombie Escape (HK)	214+HK	37	1	7	Launch	+21	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Return Fire	63214+P	-	-	60	-	-	M	Invuln:61-86F,Counter
MOVE	SPEC	Charging Stars (LP)	236+LP	9	17	23	KD	-7	M	
MOVE	SPEC	Charging Stars (HP)	236+HP	20	32	23	KD	-7	M	
MOVE	SPEC	Charging Stars (air) (LP)	air 236+LP	9	19	24	Launch	-4	M	
MOVE	SPEC	Charging Stars (air) (HP)	air 236+HP	17	34	25	Launch	-5	M	
MOVE	SPEC	Grenade Launcher (LP)	623+LP	28	1	49	KD	-17	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Grenade Launcher (HP)	623+HP	28	1	49	KD	-17	M	Projectile,Calc:Hit/Blk
MOVE	HYPER	Hyper Charging Stars	236+PP	17	33	32	Launch	-17	M	
MOVE	HYPER	Hyper Charging Stars (air)	air 236+PP	17	34	24	Launch	-4	M	
MOVE	HYPER	Tyrant Escape	214+KK	44	1	104	KD	-77	M	Projectile,Invuln:33-221F
MOVE	HYPER	Rocket Launcher	236+KK	9	4	261	KD	-64	M	
