MVC2ML 1
CHAR	0b	Captain America	full
ASSIST	alpha	Shield Slash (L)	Projectile	Hyper Charging Star	Pos:+384,Dmg:10,Mid
ASSIST	beta	Stars & Stripes (H)	Anti-air	Hyper Stars & Stripes	Pos:-48,Dmg:18,Mid,Launch
ASSIST	gamma	Charging Star (H)	Dash	Hyper Charging Star	Pos:+384,Dmg:7,Mid,Launch
TRAIT	Shield Slash (236+P) throws the shield; while it is away he cannot Shield Slash again, and his standing and crouching punches, the jump HP and the crouching launcher use their shield-less hit records.
TRAIT	The shield guards him during a Charging Star dash (236+K), and during the dash of Hyper Charging Star (236+KK).
TRAIT	Stars & Stripes (623+P) and Hyper Stars & Stripes (623+PP) are ground-only; Shield Slash works in the air too, once per jump unless he super jumps.
TRAIT	Final Justice (236+PP, ground) is a dash that catches the opponent, hits him, tosses him up and slams him down.
TRAIT	Roll (63214+P) is a cartwheel; Standing MK has a second kick if the button is pressed again.
MOVE	NORM	Stand LP	5LP	4	2	11	-1	-2	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	8	3	19	-3	-8	M	Calc:Act/Blk
MOVE	NORM	Stand HP	5HP	14	2	32	Launch	-16	M	
MOVE	NORM	Stand LK	5LK	3	2	10	+0	-1	M	
MOVE	NORM	Stand MK	5MK	8	6	18	-5	-10	M	Calc:Act
MOVE	NORM	Stand HK	5HK	14	4	30	-8	-15	M	
MOVE	NORM	Crouch LP	2LP	4	2	11	+1	+0	M	
MOVE	NORM	Crouch MP	2MP	7	2	21	-1	-6	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	10	2	29	Launch	-11	M	Launcher
MOVE	NORM	Crouch LK	2LK	6	2	11	-1	-2	M	Low
MOVE	NORM	Crouch MK	2MK	7	2	20	-3	-8	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	11	8	28	KD	-18	M	Low
MOVE	NORM	Jump LP	j.LP	4	6	10	+2	+1	M	Overhead
MOVE	NORM	Jump MP	j.MP	8	4	14	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	13	2	27	+12	+7	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	5	9	5	+10	+9	M	Overhead
MOVE	NORM	Jump MK	j.MK	8	7	12	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	9	6	18	+17	+12	M	Overhead,AirFin
MOVE	CMD	Jump HK, stick down	j.2HK	10	5	18	-4	-9	M	Overhead,AirFin
MOVE	CMD	Jump HK, stick up	j.8HK	11	16	11	+16	+11	M	Overhead,AirFin,Calc:Rec
MOVE	SPEC	Shield Slash (LP)	236+LP	20	5	32	-12	-19	M	
MOVE	SPEC	Shield Slash (HP)	236+HP	14	1	31	+1	-6	M	
MOVE	SPEC	Shield Slash (air) (LP)	air 236+LP	13	2	36	-13	-20	M	
MOVE	SPEC	Shield Slash (air) (HP)	air 236+HP	13	2	32	-9	-16	M	
MOVE	SPEC	Stars & Stripes (LP)	623+LP	3	16	30	Launch	-28	M	
MOVE	SPEC	Stars & Stripes (HP)	623+HP	3	24	47	Launch	-53	M	
MOVE	SPEC	Roll	63214+P	-	-	31	-	-	M	
MOVE	SPEC	Charging Star (LK)	236+LK	10	15	32	Launch	-25	M	
MOVE	SPEC	Charging Star (HK)	236+HK	12	27	36	Launch	-41	M	Calc:Rec
MOVE	HYPER	Hyper Stars & Stripes	623+PP	12	64(38)	56	Launch	-54	M	Calc:Rec
MOVE	HYPER	Final Justice	236+PP	28	20	36	HKD	-19	M	
MOVE	HYPER	Hyper Charging Star	236+KK	24	6	-	KD	-8	M	Calc:Act
NOTE	Hyper Charging Star: recovery continues in a later state, so it is not listed
