MVC2ML 1
CHAR	09	Iceman	full
ASSIST	alpha	Ice Beam (L)	Projectile	Arctic Attack	Pos:+96,Dmg:3,Mid,Launch
ASSIST	beta	Ice Avalanche (L)	Variety	Arctic Attack	Pos:+80,Dmg:20,Mid,Launch,Projectile
ASSIST	gamma	Ice Beam (L)	Balance	Arctic Attack	Pos:+96,Dmg:3,Mid,Launch
TRAIT	Ice Fist (214+P) puts an ice arm on him: while it is on, his punches hit through the ice effect instead of their own hit, and the ice breaks after 3 hits. He cannot cast it again while it is on.
TRAIT	Ice Beam (236+P) works on the ground and in the air (jbeam); the punch button picks the version.
TRAIT	Ice Avalanche (236+K) drops a block of ice from above him; it breaks into shards when it lands or is hit. Arctic Attack (236+PP) is his hyper.
TRAIT	Most of his moves are wrapped in an ice effect that hits with him and goes when the animation changes.
MOVE	NORM	Stand LP	5LP	5	2	10	+0	-1	M	
MOVE	NORM	Stand MP	5MP	7	2	18	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	-	-	-	-	-	-	
MOVE	NORM	Stand LK	5LK	5	4	8	+0	-1	M	
MOVE	NORM	Stand MK	5MK	7	6	10	+3	-2	M	Calc:Act
MOVE	NORM	Stand HK	5HK	-	-	-	-	-	-	
MOVE	NORM	Crouch LP	2LP	5	4	4	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	7	6	10	+3	-2	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	-	-	-	-	-	-	Low,Soft KD
MOVE	NORM	Crouch LK	2LK	5	4	6	+2	+1	M	Low
MOVE	NORM	Crouch MK	2MK	7	6	10	+3	-2	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	7	8	16	Launch	-6	M	Launcher
MOVE	NORM	Jump LP	j.LP	-	-	-	-	-	-	Overhead
MOVE	NORM	Jump MP	j.MP	8	4	17	+18	-	M	Overhead,Calc:St/Act/Rec
MOVE	NORM	Jump HP	j.HP	9	2	24	+14	+9	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	10	6	-4	-5	M	Overhead
MOVE	NORM	Jump MK	j.MK	8	3	18	+18	+12	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	10	4	16	+9	+8	M	Overhead,AirFin
MOVE	CMD	Jump HP, stick down	j.2HP	19	1	-	+24	+21	M	AirFin
MOVE	CMD	Jump HK, stick down	j.2HK	11	8	10	+10	+9	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Ice Avalanche (LK)	236+LK	31	1	72	Launch	-41	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Ice Avalanche (HK)	236+HK	31	1	72	Launch	-41	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Ice Avalanche (air) (LK)	air 236+LK	31	1	72	Launch	-	M	Projectile,Calc:Hit
MOVE	SPEC	Ice Avalanche (air) (HK)	air 236+HK	31	1	72	Launch	-	M	Projectile,Calc:Hit
MOVE	SPEC	Ice Beam (LP)	236+LP	20	1	47	Launch	-18	M	
MOVE	SPEC	Ice Beam (HP)	236+HP	16	1	48	-	-	M	
MOVE	SPEC	Ice Fist (buff) (LP)	214+LP	-	-	44	-	-	M	Projectile
MOVE	SPEC	Ice Fist (buff) (HP)	214+HP	-	-	44	-	-	M	Projectile
MOVE	SPEC	Ice Beam (air) (LP)	air 236+LP	20	1	47	Launch	-8	M	
MOVE	SPEC	Ice Beam (air) (HP)	air 236+HP	20	1	52	Launch	-26	M	
MOVE	HYPER	Arctic Attack	236+PP	16	1	153	KD	-35	M	Projectile
MOVE	HYPER	Arctic Attack (air)	air 236+PP	14	1	153	KD	-35	M	Projectile
