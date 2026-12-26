MVC2ML 1
CHAR	2d	Shuma-Gorath	full
ASSIST	alpha	Mystic Stare (H)	Projectile	Hyper Mystic Smash	Pos:+80,Dmg:2,Mid,Projectile
ASSIST	beta	Mystic Smash	Expansion	Hyper Mystic Smash	Pos:+48,Dmg:4,Mid,Launch
ASSIST	gamma	Mystic Ray	Balance	Hyper Mystic Ray	Pos:+80,Dmg:4,Mid
TRAIT	Mystic Stare ([4]6+P) and Mystic Smash ([4]6+K) are charge moves; only one Stare eye can be out at a time, and Smash homes in on the nearest enemy. Stare with LP+HP sends the eyes on to the edge of the screen.
TRAIT	Devitalization (63214+K) is a grab: he rises carrying the opponent, throws them, and the opponent falls.
TRAIT	Chaos Dimension (236+PP, 3 gauge levels) is a 500 frame power state: no specials or hypers meanwhile, and a hit with his heavy attacks becomes a grab.
TRAIT	Hyper Mystic Smash (236+KK) is the one hyper that costs a single level.
TRAIT	Jump HP with the stick up is a different attack, and jump HK with the stick down, high enough, is a dive.
MOVE	NORM	Stand LP	5LP	2	6	5	+1	+0	M	
MOVE	NORM	Stand MP	5MP	6	2	21	-4	-9	M	Calc:Act
MOVE	NORM	Stand HP	5HP	13	6	23	Launch	-5	M	
MOVE	NORM	Stand LK	5LK	4	3	7	+2	+1	M	
MOVE	NORM	Stand MK	5MK	5	10	21	Launch	-17	M	Launcher,Calc:Act
MOVE	NORM	Stand HK	5HK	9	27	30	Launch	-27	M	
MOVE	NORM	Crouch LP	2LP	4	4	3	+5	+4	M	
MOVE	NORM	Crouch MP	2MP	8	16	10	-4	-9	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	15	6(5)	26	Launch	-8	M	
MOVE	NORM	Crouch LK	2LK	3	5	3	+4	+3	M	Low
MOVE	NORM	Crouch MK	2MK	8	6	26	Launch	-18	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	6	2	22	Launch	-6	M	
MOVE	NORM	Jump LP	j.LP	3	8	4	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	3	8	16	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	8	4(3)	22	Launch	-3	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	3	9	8	-5	-6	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	14	11	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	11	8	19	+24	+17	M	Overhead,AirFin
MOVE	CMD	Jump HP (stick up)	j.8HP	8	4(3)	22	Launch	-	M	Overhead,Calc:Hit
MOVE	CMD	Dive Kick	j.2HK	3	15	34	KD	-23	M	Overhead
MOVE	SPEC	Mystic Stare (LP)	[4]6+LP	12	1	43	-6	-3	M	Projectile
MOVE	SPEC	Mystic Stare (HP)	[4]6+HP	16	1	47	-8	-4	M	Projectile
MOVE	SPEC	Mystic Smash (LK)	236+LK	25	13	24	Launch	-22	M	
MOVE	SPEC	Mystic Smash (HK)	236+HK	41	15	-	Launch	-	M	Calc:Hit
MOVE	SPEC	Mystic Smash (air) (LK)	air 236+LK	5	10	-	Launch	-	C	
MOVE	SPEC	Mystic Smash (air) (HK)	air 236+HK	5	10	-	Launch	-	M	Calc:St/Act/Hit
MOVE	SPEC	Devitalization	63214+K	-	-	33	-	-	M	Invuln:34-87F,Throw
MOVE	SPEC	Mystic Ray	[2]8+P	-	-	-	-	-	-	
MOVE	SPEC	Mystic Sniper	[LP] release	-	-	-	-	-	-	
MOVE	HYPER	Chaos Dimension	236+PP	8	13	8	Launch	-10	M	Overhead,Dur:500F,Calc:Hit/Blk
MOVE	HYPER	Hyper Mystic Smash	236+KK	21	1	135	KD	-36	M	Projectile
MOVE	HYPER	Hyper Mystic Ray	214+PP	-	-	-	-	-	-	Hard KD
NOTE	Mystic Smash (HK): recovery continues in a later state, so it is not listed
NOTE	Mystic Smash (air) (LK): recovery continues in a later state, so it is not listed
NOTE	Mystic Smash (air) (HK): recovery continues in a later state, so it is not listed
