MVC2ML 1
CHAR	33	Iron Man	full
ASSIST	alpha	Unibeam (L)	Projectile	Proton Cannon	Pos:+96,Dmg:4,Mid,Projectile
ASSIST	beta	Repulsor Blast (H)	Anti-air	Proton Cannon	Pos:-48,Dmg:12,Mid,KD
ASSIST	gamma	Standing HK (H)	Launcher	Proton Cannon	Pos:-48,Dmg:12,Mid,Launch,Launcher
TRAIT	Flight (214+KK) lasts as long as his fly timer runs; used again it ends, and while flying he can attack freely in the air.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 600 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Repulsor Blast (63214+P) is a burst of shots; Unibeam (236+P) is a beam held for the frames its animation gives, on the ground or in the air.
TRAIT	Smart Bomb (HP+LK): the stick forward or back (or neither) picks its strength; one at a time, on the ground or in the air.
TRAIT	Stand HP is held for 40 frames; the jump HP aims up or down with the stick, and jump HK with the stick down, high enough, is a dive.
TRAIT	Proton Cannon (236+PP) is a beam held for two seconds.
MOVE	NORM	Stand LP	5LP	4	4	6	+2	+1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	7	4	9	+6	+1	M	Calc:Act
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	
MOVE	NORM	Stand LK	5LK	4	4	9	-1	-2	M	
MOVE	NORM	Stand MK	5MK	-	-	-	-	-	-	
MOVE	NORM	Stand HK	5HK	4	13	30	Launch	-25	M	Launcher
MOVE	NORM	Crouch LP	2LP	5	3	7	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	5	4	17	Launch	-7	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	
MOVE	NORM	Crouch LK	2LK	4	4	9	-1	-2	M	Low
MOVE	NORM	Crouch MK	2MK	-	-	-	-	-	-	Low,Soft KD
MOVE	NORM	Crouch HK	2HK	11	3	36	Launch	-16	M	
MOVE	NORM	Jump LP	j.LP	4	7	6	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	-	-	-	-	-	-	Overhead
MOVE	NORM	Jump HP	j.HP	9	9	26	+18	+13	M	AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	3	9	7	-4	-5	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	7	12	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	6	16	+10	+5	M	Overhead,AirFin
MOVE	CMD	Jump HP (stick up)	j.8HP	9	7	28	+18	+13	M	Calc:Rec
MOVE	CMD	Jump HP (stick down)	j.2HP	9	7	28	+17	+12	M	AirFin,Calc:Rec
MOVE	CMD	Dive Kick	j.2HK	12	-	-	-26	-31	M	Overhead
MOVE	CMD	Jump HK (stick up)	j.8HK	9	8	10	Launch	+13	M	Overhead
MOVE	CMD	Smart Bomb	HP+LK	-	-	65	-	-	M	
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Repulsor Blast (LP)	63214+LP	7	68(18)	8	KD	-28	M	
MOVE	SPEC	Repulsor Blast (HP)	63214+HP	11	81(21)	11	KD	-36	M	
MOVE	SPEC	Unibeam (LP)	236+LP	18	1	41	-5	+1	M	Projectile
MOVE	SPEC	Unibeam (HP)	236+HP	25	1	58	-6	+0	M	Projectile
MOVE	SPEC	Unibeam (air) (LP)	air 236+LP	18	1	47	-11	-5	M	Projectile
MOVE	SPEC	Unibeam (air) (HP)	air 236+HP	24	1	60	-8	-2	M	Projectile
MOVE	SPEC	Flight	214+KK	-	-	10	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	10	-	-	M	
MOVE	HYPER	Proton Cannon	236+PP	14	1	199	KD	-31	M	Projectile
NOTE	Dive Kick: recovery continues in a later state, so it is not listed
NOTE	Dive Kick: stays active until it lands, so the active frames are not listed
