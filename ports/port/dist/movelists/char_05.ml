MVC2ML 1
CHAR	05	Strider Hiryu	full
ASSIST	alpha	Ame no Murakumo (H)	Ground	Legion	Pos:+64,Dmg:14,Mid,KD,GB,Slash that dashes in
ASSIST	beta	Vajra (H)	Variety	Legion	Pos:+80,Dmg:17,Mid,KD,GB,Invuln:8-13F,Vanishes first and drops in from above
ASSIST	gamma	Formation A (H)	Projectile	Legion	Pos:+80,Dmg:16,Mid,KD,Projectile,Tiger or bird is the projectile
TRAIT	Kabe Hari Tsuki leaps to the wall and clings to it for 300F; from the wall he can punch, kick off, slide down with a kick, dash to the other wall (twice at most) or let go.
TRAIT	Formation A summons a running tiger with LK (a launch) or a flying bird with HK (a launch that ends in a soft knockdown); Formation B calls the robot, whose launch cancels into Kabe Hari Tsuki toward the wall he faces; Formation C drops the bomb (a hard knockdown), and with HK the bird flies over the opponent to drop it.
TRAIT	Warp has no hitbox: he vanishes for 20F and reappears at the left screen edge (LP, LK) or 448 dots to its right (HP, HK), 128 dots up with a punch and 32 with a kick, then falls like a super jump (he steers, attacks and uses specials).
TRAIT	Homing Warp (2, 2 + any attack) costs half a gauge level and does not come out with less: on the ground or in the air he vanishes for 12F and reappears beside the opponent (LP up-left, HP up-right, LK down-left, HK down-right), then falls like a super jump facing him.
TRAIT	Vajra vanishes at the top of a leap and drops on the opponent from above; both kicks reappear at his x, the LK following his height up to a normal jump's and the HK any height. A blocked LK cancels into a low jump when up is held.
TRAIT	Ouroboros lasts 240F.
MOVE	NORM	Stand LP	5LP	3	4	8	+0	-1	M	
MOVE	NORM	Stand MP	5MP	6	6	16	+5	+0	M	Calc:Act/Rec
MOVE	NORM	Stand HP	5HP	9	5	22	Launch	-2	M	
MOVE	NORM	Stand LK	5LK	4	3	9	+0	-1	M	
MOVE	NORM	Stand MK	5MK	7	4	18	-4	-5	M	Calc:Act/Rec
MOVE	NORM	Stand HK	5HK	11	5	23	+4	-3	M	
MOVE	NORM	Crouch LP	2LP	3	4	9	-1	-2	M	
MOVE	NORM	Crouch MP	2MP	6	5	18	+3	-2	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	11	4	27	Launch	-7	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	3	9	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	6	5	16	+3	-2	M	Low,Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	9	4	25	KD	-5	M	Low
MOVE	NORM	Jump LP	j.LP	3	8	10	+9	+8	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	5	20	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	9	5	31	+12	+7	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	4	8	12	+0	-1	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	5	16	+16	+11	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	10	5	27	+15	+10	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Slide	3+HK	18	16	16	KD	-14	M	Low
MOVE	CMD	Air Throw	j.4/6+HP	-	-	-	-	-	-	Throw
MOVE	SPEC	Ame no Murakumo (LP)	236+LP	24	4	31	KD	-17	M	GB
MOVE	SPEC	Ame no Murakumo (HP)	236+HP	35	4	31	KD	-17	M	GB,Calc:Rec
MOVE	SPEC	Warp (Teleport) (LP)	421+LP	-	-	23	-	-	M	Invuln:18-32F
MOVE	SPEC	Warp (Teleport) (HP)	421+HP	-	-	23	-	-	M	Invuln:18-32F
MOVE	SPEC	Warp (Teleport) (LK)	421+LK	-	-	23	-	-	M	Invuln:18-32F
MOVE	SPEC	Warp (Teleport) (HK)	421+HK	-	-	23	-	-	M	Invuln:18-32F
MOVE	SPEC	Gram (LP)	623+LP	22	4	35	KD	-13	M	Calc:Act/Rec/Blk
MOVE	SPEC	Gram (HP)	623+HP	22	4	35	KD	-13	M	Calc:Act/Rec/Blk
MOVE	SPEC	Low Gram (LK)	623+LK	20	4	35	KD	-13	M	Calc:Act/Rec/Blk
MOVE	SPEC	Low Gram (HK)	623+HK	20	4	35	KD	-13	M	WB,Calc:Act/Rec/Blk
MOVE	SPEC	Air Gram (LP)	air 623+LP	19	4	36	KD	-13	M	
MOVE	SPEC	Air Gram (HP)	air 623+HP	19	4	36	KD	-13	M	WB
MOVE	SPEC	Kabe Hari Tsuki (LP)	214+LP	-	-	52	-	-	M	Stance,Dur:300F
MOVE	SPEC	Kabe Hari Tsuki (HP)	214+HP	-	-	52	-	-	M	Stance,Dur:300F
MOVE	SPEC	  > Wall Punch	[Wall] P	7	4	20	Launch	-2	M	Calc:Hit/Blk
MOVE	SPEC	  > Wall Kick (LK)	[Wall] LK	17	4	20	Launch	-	M	Calc:Hit
MOVE	SPEC	  > Wall Kick (HK)	[Wall] HK	17	4	20	KD	-	M	GB,Calc:Hit
MOVE	SPEC	  > Wall Slide Kick	[Wall] 2+K	9	20	14	Launch	-	M	Calc:Hit
MOVE	SPEC	  > Wall Dash	[Wall] 4,6	-	-	65	-	-	M	Dur:240F
MOVE	SPEC	  > Wall Release	[Wall] 6	-	-	26	-	-	M	
MOVE	SPEC	  > Wall Climb Up/Down	[Wall] 8 / 2	-	-	40	-	-	C	
MOVE	SPEC	Formation A (Tiger / Bird) (LK)	236+LK	14	1	18	Launch	+10	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Formation A (Tiger / Bird) (HK)	236+HK	14	1	18	KD	+10	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Excalibur (LP)	air 236+LP	17	32	57	KD	-47	M	
MOVE	SPEC	Excalibur (HP)	air 236+HP	17	24	34	Launch	-4	M	
MOVE	SPEC	Excalibur (LK)	air 236+LK	17	9	5	KD	-1	M	
MOVE	SPEC	Excalibur (HK)	air 236+HK	17	24	23	Launch	-5	M	
MOVE	SPEC	Vajra	214+K	32	17	-	KD	-7	M	GB,Invuln:8-13F
MOVE	SPEC	Formation C (Bomb) (LK)	[4]6+LK	50	1	18	HKD	-44	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Formation C (Bomb) (HK)	[4]6+HK	17	-	21	HKD	-44	C	Projectile
MOVE	SPEC	Formation B (Robot) (LP)	[4]6+LP	-	-	24	-	-	M	Projectile
MOVE	SPEC	Formation B (Robot) (HP)	[4]6+HP	-	-	24	-	-	M	Projectile
MOVE	SPEC	Homing Warp (LP)	2,2+LP	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (HP)	2,2+HP	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (LK)	2,2+LK	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (HK)	2,2+HK	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (air) (LP)	air 2,2+LP	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (air) (HP)	air 2,2+HP	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (air) (LK)	air 2,2+LK	-	-	15	-	-	M	Invuln:18-32F
MOVE	SPEC	Homing Warp (air) (HK)	air 2,2+HK	-	-	15	-	-	M	Invuln:18-32F
MOVE	HYPER	Ouroboros	236+PP	29	1	23	+232	+237	M	Projectile,Dur:240F
MOVE	HYPER	Legion	236+KK	24	1	44	KD	+65	M	Projectile
MOVE	HYPER	Ragnarok	623+PP	33	24	24	KD	-7	M	
NOTE	Vajra: recovery continues in a later state, so it is not listed
