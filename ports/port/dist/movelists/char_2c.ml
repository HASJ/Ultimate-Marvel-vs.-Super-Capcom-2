MVC2ML 1
CHAR	2c	Magneto	full
ASSIST	alpha	EM Disruptor (H)	Projectile	Magnetic Shockwave	Pos:+96,Dmg:18,Mid,Launch
ASSIST	beta	Hyper Grav (H)	Capture	Magnetic Tempest	Pos:-16,Dmg:4,Mid,Projectile
ASSIST	gamma	Crouching HP (H)	Launcher	Magnetic Tempest	Pos:-48,Dmg:15,Mid,Launch
TRAIT	Flight (214+KK) lets him fly for up to 600F; his jump attacks are not limited while he flies, and pressing it again ends the flight.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 300 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Hyper Grav cannot be used again while one is still out.
TRAIT	Magnetic Forcefield is a grab: if the opponent hits it, he catches and throws him.
TRAIT	5MP fires a shot; crouching HK slides and standing HK hits twice.
TRAIT	Magnetic Blast shoots from the air; the air light kick with down held is a dive.
MOVE	NORM	Stand LP	5LP	3	3	9	+2	+1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	10	11	11	Launch	-8	M	Launcher,Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	6	7	24	Launch	-10	M	WB vs Air,Calc:Blk
MOVE	NORM	Stand LK	5LK	7	6	10	-4	-5	M	
MOVE	NORM	Stand MK	5MK	7	7	19	+0	-5	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	7	20(18)	16	Launch	-12	M	
MOVE	NORM	Crouch LP	2LP	4	3	11	+0	-1	M	
MOVE	NORM	Crouch MP	2MP	-	-	-	-	-	-	
MOVE	NORM	Crouch HP	2HP	7	8	25	Launch	-15	M	Launcher
MOVE	NORM	Crouch LK	2LK	2	4	9	-1	-2	M	Low
MOVE	NORM	Crouch MK	2MK	3	8	21	-2	-7	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	7	35	8	KD	-25	M	Low
MOVE	NORM	Jump LP	j.LP	3	8	12	+9	+8	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	6	12	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	13	8	+17	+12	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	10	11	+9	+8	M	Overhead
MOVE	NORM	Jump MK	j.MK	3	8	23	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	7	6	15	+11	+6	M	Overhead,AirFin
MOVE	CMD	Jump Down LK	j.2LK	3	11	9	+10	+9	M	Overhead
MOVE	SPEC	EM Disruptor (LP)	41236+LP	5	-	-	Launch	-13	M	Projectile
MOVE	SPEC	EM Disruptor (HP)	41236+HP	12	-	-	Launch	-19	M	Projectile
MOVE	SPEC	EM Disruptor (air) (LP)	air 41236+LP	5	1	52	Launch	-17	M	Projectile
MOVE	SPEC	EM Disruptor (air) (HP)	air 41236+HP	12	1	58	Launch	-27	M	Projectile
MOVE	SPEC	Hyper Grav	63214+K	25	1	45	Launch	-26	M	Projectile
MOVE	SPEC	Hyper Grav (air)	air 63214+K	25	1	45	Launch	-26	M	Projectile
MOVE	SPEC	Flight	214+KK	-	-	24	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	24	-	-	M	
MOVE	SPEC	Magnetic Blast	air 896+P	14	1	40	-6	-13	M	Projectile
MOVE	SPEC	Magnetic Forcefield (LK)	41236+LK	-	-	61	-	-	M	
MOVE	SPEC	Magnetic Forcefield (HK)	41236+HK	-	-	57	-	-	M	
MOVE	HYPER	Magnetic Shockwave	236+PP	24	1	87	HKD	-51	M	Projectile
MOVE	HYPER	Magnetic Tempest	236+KK	36	1	119	KD	+11	M	Projectile
MOVE	HYPER	Magnetic Tempest (air)	air 236+KK	36	1	119	KD	+11	M	Projectile
