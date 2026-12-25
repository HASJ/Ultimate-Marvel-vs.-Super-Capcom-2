MVC2ML 1
CHAR	2e	War Machine	full
ASSIST	alpha	Shoulder Cannon (L)	Projectile	Proton Cannon	Pos:+96,Dmg:4,Mid,Projectile
ASSIST	beta	Repulsor Blast (L)	Anti-air	War Destroyer	Pos:-48,Dmg:12,Mid,KD
ASSIST	gamma	Smart Bomb (L)	Variety	War Destroyer	Pos:-16,Dmg:9,Mid,Projectile
TRAIT	Flight (214+KK) lasts 480 frames and ends if used again; while flying he can attack freely in the air.
TRAIT	Unfly (22+KK, ground or air): takes off in half the time of the normal flight, with unfly on; in a flight it only turns unfly on. While it is on, air normals are not counted, in any jump and after a flight cancel. It takes a gauge level every 300 frames; assist calls cost 25% of a level more. 22+KK again ends it, and so do a hit and an empty gauge.
TRAIT	Shoulder Cannon (236+P) fires three missiles, five with the stronger button, one every four frames; 236+K does it crouching.
TRAIT	Smart Bomb (HP+LK): the stick forward or back (or neither) picks its strength; one at a time, on the ground or in the air.
TRAIT	Stand HP fires a shot and holds the pose for 40 frames; crouch HP is a flash then a beam. They have no hitbox of their own.
TRAIT	Proton Cannon (236+PP) is a beam held for two seconds; War Destroyer (236+KK) rains shots from above.
MOVE	NORM	Stand LP	5LP	3	3	7	+2	+1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	9	7	11	+1	-4	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	
MOVE	NORM	Stand LK	5LK	3	3	10	-1	-2	M	
MOVE	NORM	Stand MK	5MK	-	-	-	-	-	-	
MOVE	NORM	Stand HK	5HK	10	6	35	Launch	-23	M	Launcher
MOVE	NORM	Crouch LP	2LP	4	2	9	+1	+0	M	
MOVE	NORM	Crouch MP	2MP	7	4	14	Launch	-4	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	
MOVE	NORM	Crouch LK	2LK	8	2	13	-3	-4	M	Low
MOVE	NORM	Crouch MK	2MK	-	-	-	-	-	-	Low,Soft KD
MOVE	NORM	Crouch HK	2HK	14	3	34	Launch	-14	M	
MOVE	NORM	Jump LP	j.LP	4	12	11	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	-	-	-	-	-	-	Overhead
MOVE	NORM	Jump HP	j.HP	11	9	18	+18	+13	M	AirFin
MOVE	NORM	Jump LK	j.LK	4	10	9	-7	-8	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	7	12	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	11	6	22	+8	+3	M	Overhead,AirFin
MOVE	CMD	Jump HP (stick up)	j.8HP	9	7	22	+18	+13	M	
MOVE	CMD	Jump HP (stick down)	j.2HP	12	8	24	+17	+12	M	AirFin,Calc:Rec
MOVE	CMD	Dive Kick	j.2HK	9	-	-	-26	-31	M	Overhead
MOVE	CMD	Jump HK (stick up)	j.8HK	9	10	19	Launch	+13	M	Overhead
MOVE	CMD	Smart Bomb	HP+LK	-	-	60	-	-	M	
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Repulsor Blast (LP)	63214+LP	7	68(18)	18	KD	-40	M	
MOVE	SPEC	Repulsor Blast (HP)	63214+HP	11	81(21)	21	KD	-46	M	
MOVE	SPEC	Shoulder Cannon (LP)	236+LP	15	1	37	+1	+3	M	Projectile,Calc:Blk
MOVE	SPEC	Shoulder Cannon (HP)	236+HP	22	1	54	-8	-1	M	Projectile,Calc:Blk
MOVE	SPEC	Shoulder Cannon (air) (LP)	air 236+LP	10	1	45	-8	-	M	Projectile
MOVE	SPEC	Shoulder Cannon (air) (HP)	air 236+HP	21	1	58	-13	-	M	Projectile
MOVE	SPEC	Flight	214+KK	-	-	13	-	-	M	
MOVE	SPEC	Flight (air)	air 214+KK	-	-	13	-	-	M	
MOVE	SPEC	Shoulder Cannon, crouching (LK)	236+LK	14	1	45	-5	-7	M	Projectile
MOVE	SPEC	Shoulder Cannon, crouching (HK)	236+HK	17	1	58	-11	-12	M	Projectile
MOVE	HYPER	Proton Cannon	236+PP	29	1	199	KD	-33	M	Projectile
MOVE	HYPER	War Destroyer	236+KK	20	1	138	KD	-22	M	AirFin,Projectile
NOTE	Dive Kick: recovery continues in a later state, so it is not listed
NOTE	Dive Kick: stays active until it lands, so the active frames are not listed
