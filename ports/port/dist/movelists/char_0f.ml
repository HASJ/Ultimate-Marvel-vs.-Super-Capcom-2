MVC2ML 1
CHAR	0f	Doctor Doom	full
ASSIST	alpha	Photon Shot (L)	Variety	Photon Array	Pos:-48,Dmg:6,Mid
ASSIST	beta	Molecular Shield (L)	Anti-air	Sphere Flame	Pos:+16,Dmg:3,Mid,Launch
ASSIST	gamma	Plasma Beam (L)	Projectile	Electric Cage	Pos:+96,Dmg:14,Mid,Launch,Projectile,Invuln:65-88F
TRAIT	Flight (214+KK, ground or air) lets him fly for 480 frames; while he flies he can jump-attack freely instead of using up his air attacks.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 600 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Jumping HP fires a beam from his hands (shl0f_04) that keeps going until he stops it.
TRAIT	Plasma Beam (236+P) and Photon Shot (63214+P) work on the ground and in the air; Molecular Shield (63214+K) is ground only and circles rocks around him that then fly off in random directions.
TRAIT	Photon Array (63214+PP) is a fan of Photon Shots; Electric Cage (236+PP) and Sphere Flame (236+KK) are ground hypers that hold the opponent with a hit every 8 frames.
TRAIT	Standing HK has a second hit.
MOVE	NORM	Stand LP	5LP	5	4	8	+0	-1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	9	10	16	-7	-12	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	13	4	24	Launch	-10	M	
MOVE	NORM	Stand LK	5LK	6	4	14	-6	-7	M	
MOVE	NORM	Stand MK	5MK	7	6	26	Launch	-16	M	Launcher,Calc:Act
MOVE	NORM	Stand HK	5HK	13	10(8)	20	+1	-6	M	
MOVE	NORM	Crouch LP	2LP	5	3	8	+1	+0	M	
MOVE	NORM	Crouch MP	2MP	7	4	16	-1	-6	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	14	4	32	Launch	-18	M	Launcher
MOVE	NORM	Crouch LK	2LK	5	3	14	-5	-6	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	15	+0	-5	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	4	25	KD	-11	M	Low
MOVE	NORM	Jump LP	j.LP	5	16	8	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	9	6	24	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	-	-	-	-	-	-	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	12	10	+9	+8	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	4	16	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	-	-	KD	-19	M	Overhead,AirFin
MOVE	CMD	Jump Down HK (high)	j.2HK	13	-	-	KD	-19	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP/HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Plasma Beam (LP)	236+LP	20	1	43	Launch	-16	M	Projectile,Invuln:65-88F
MOVE	SPEC	Plasma Beam (HP)	236+HP	20	1	43	Launch	-16	M	Projectile,Invuln:65-88F
MOVE	SPEC	Plasma Beam (air) (LP)	air 236+LP	24	1	43	KD	-16	M	Projectile
MOVE	SPEC	Plasma Beam (air) (HP)	air 236+HP	24	1	43	KD	-16	M	Projectile
MOVE	SPEC	Photon Shot	63214+P	28	4	52	Launch	-31	M	
MOVE	SPEC	Photon Shot (air)	air 63214+P	-	-	-	-	-	-	
MOVE	SPEC	Molecular Shield	63214+K	2	1	129	Launch	-16	M	
MOVE	SPEC	Flight	214+KK	-	-	14	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	14	-	-	M	
MOVE	HYPER	Photon Array	63214+PP	28	89(81)	21	HKD	-38	M	
MOVE	HYPER	Photon Array (air)	air 63214+PP	-	-	-	-	-	-	Hard KD
MOVE	HYPER	Electric Cage	236+PP	25	-	47	Launch	-32	M	Projectile,Calc:Rec
MOVE	HYPER	Sphere Flame	236+KK	15	3	70	Launch	-51	M	
NOTE	Jump HK: recovery continues in a later state, so it is not listed
NOTE	Jump Down HK (high): recovery continues in a later state, so it is not listed
NOTE	Jump HK: stays active until it lands, so the active frames are not listed
NOTE	Jump Down HK (high): stays active until it lands, so the active frames are not listed
