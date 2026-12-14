MVC2ML 1
CHAR	28	Gambit	full
ASSIST	alpha	Kinetic Card (H)	Projectile	Royal Flush	Pos:+384,Dmg:15,Mid,KD,AirFin,Projectile
ASSIST	beta	Cajun Slash (L)	Expansion	Royal Flush	Pos:-48,Dmg:18,Mid,KD
ASSIST	gamma	Crouching HP (H)	Launcher	Royal Flush	Pos:-48,Dmg:13,Mid,Launch,Launcher
TRAIT	Kinetic Card and Trick Card are thrown on the ground or in the air.
TRAIT	Cajun Strike and Cajun Escape (charge down, press up) jump to the edge of the screen and off it; with the attack held and bounces left, he jumps off the edge again.
TRAIT	Cajun Escape ends in a dive at the opponent, which only starts when the punch is held after he reaches the edge.
TRAIT	Royal Flush is a stream of cards; Cajun Explosion jumps off the edge of the screen and dives back.
TRAIT	5MP hits again on its animation's mark.
MOVE	NORM	Stand LP	5LP	3	4	6	+2	+1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	7	5	20	-1	-6	M	Calc:Act/Rec/Blk
MOVE	NORM	Stand HP	5HP	11	5	33	Launch	-13	M	Calc:Blk
MOVE	NORM	Stand LK	5LK	3	3	8	+4	+3	M	
MOVE	NORM	Stand MK	5MK	7	4	10	+5	+0	M	Calc:Act
MOVE	NORM	Stand HK	5HK	10	5	13	+8	+1	M	
MOVE	NORM	Crouch LP	2LP	3	2	8	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	8	4	17	+2	-3	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	10	6	21	Launch	-3	M	Launcher
MOVE	NORM	Crouch LK	2LK	6	4	11	+1	+0	M	Low
MOVE	NORM	Crouch MK	2MK	7	4	21	-6	-11	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	12	4	28	KD	-14	M	Low
MOVE	NORM	Jump LP	j.LP	4	7	10	+10	+9	M	Overhead
MOVE	NORM	Jump MP	j.MP	9	6	20	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	13	5	21	+16	+11	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	4	8	12	+8	+7	M	Overhead
MOVE	NORM	Jump MK	j.MK	8	5	18	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	8	14	+15	+10	M	Overhead,AirFin
MOVE	CMD	Air Throw	j.4/6+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Kinetic Card (LP)	236+LP	23	1	26	KD	-6	M	Projectile
MOVE	SPEC	Kinetic Card (HP)	236+HP	31	1	26	KD	-6	M	Projectile
MOVE	SPEC	Kinetic Card (air) (LP)	air 236+LP	26	1	33	KD	-11	M	Projectile
MOVE	SPEC	Kinetic Card (air) (HP)	air 236+HP	32	1	33	KD	-11	M	Projectile
MOVE	SPEC	Trick Card (LP)	214+LP	29	1	29	KD	-11	M	Projectile,Calc:Blk
MOVE	SPEC	Trick Card (HP)	214+HP	37	1	31	KD	-13	M	Projectile,Calc:Blk
MOVE	SPEC	Cajun Slash (LP)	623+LP	8	2	32	KD	-14	M	
MOVE	SPEC	Cajun Slash (HP)	623+HP	20	34(14)	6	KD	+1	M	Calc:Rec
MOVE	SPEC	Cajun Strike	[2]8+K	40	5	-	KD	-	M	Calc:Hit
MOVE	SPEC	Cajun Escape	[2]8+P	38	6	46	KD	+3	M	Calc:Hit/Blk
MOVE	HYPER	Royal Flush	236+PP	5	1	164	KD	-50	M	Projectile
MOVE	HYPER	Cajun Explosion	214+KK	50	1	34	KD	+11	M	Projectile
NOTE	Cajun Strike: recovery continues in a later state, so it is not listed
