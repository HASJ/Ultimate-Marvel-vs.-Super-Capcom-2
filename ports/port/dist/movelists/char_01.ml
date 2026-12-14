MVC2ML 1
CHAR	01	Zangief	full
ASSIST	alpha	Double Lariat (H)	Ground	Team Hyper	Pos:-48,Dmg:4,Mid,Launch,Invuln:1-3F
ASSIST	beta	Flying Powerbomb (L)	Throw	Team Hyper	Pos:+16,Dmg:8,Mid,KD
ASSIST	gamma	Aerial Russian Slam (H)	Air Throw	Team Hyper	Pos:-48,Dmg:22,Mid,KD
TRAIT	Double Lariat (PP) and Quick Double Lariat (KK) work on the ground and in the air; in the air they can be done once per jump unless he super jumps.
TRAIT	Spinning Pile Driver (360+P) is a command throw on the ground and in the air; in the air it can be done once per jump.
TRAIT	Flying Powerbomb (41236+K) becomes Atomic Suplex up close; Aerial Russian Slam (623+K) is the other kick grab.
TRAIT	Iron Body (421+LK, hyper) turns him into Mecha Zangief and back; as Mecha he loses Banishing Flat and Ultra Final Atomic Buster, and gains Vodka Fire (236+P) and Siberian Blizzard (360+KK).
TRAIT	Stand HK hits a second time on the animation's mark; Stand LP with the stick back steps forward, shakes the screen and turns him round.
MOVE	NORM	Stand LP	5LP	5	2	10	+0	-1	M	
MOVE	NORM	Stand MP	5MP	7	3	17	-1	-6	M	Calc:Act
MOVE	NORM	Stand HP	5HP	17	4	20	+5	-2	M	
MOVE	NORM	Stand LK	5LK	5	2	11	-1	-2	M	
MOVE	NORM	Stand MK	5MK	7	4	18	-3	-8	M	Calc:Act
MOVE	NORM	Stand HK	5HK	9	8	32	Launch	-18	M	
MOVE	NORM	Crouch LP	2LP	5	2	6	+4	+3	M	
MOVE	NORM	Crouch MP	2MP	10	7	21	Launch	-14	M	Launcher,Calc:Act
MOVE	NORM	Crouch HP	2HP	15	4	21	+0	-7	M	
MOVE	NORM	Crouch LK	2LK	7	4	8	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	9	2	23	-6	-11	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	12	2	34	KD	-14	M	Low
MOVE	NORM	Jump LP	j.LP	7	4	18	+11	+10	M	Overhead,Calc:Rec
MOVE	NORM	Jump MP	j.MP	13	4	15	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	14	2	20	-	-	M	Overhead,AirFin,Calc:Rec
MOVE	NORM	Jump LK	j.LK	7	7	8	+11	+10	M	Overhead
MOVE	NORM	Jump MK	j.MK	9	6	10	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	3	16	+16	+11	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Back LP (step)	4+LP	23	2	49	KD	-37	M	
MOVE	CMD	Jump Down LP (dive)	j.2LP	15	9	45	KD	-32	M	
MOVE	CMD	Jump MP, stick up	j.8MP	8	2	18	-	-	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump HP, stick forward	j.6HP	12	4	19	-	-	M	Overhead,AirFin,Calc:Rec
MOVE	CMD	Jump HP, stick down	j.2HP	10	-	-	+18	+13	M	Overhead,AirFin
MOVE	CMD	Jump LK, stick down	j.2LK	9	-	-	+18	+13	M	Overhead
MOVE	CMD	Command Throw	214+LP	-	-	-	-	-	-	Throw
MOVE	CMD	Air Throw (punch)	j.2/4/6+HP	-	-	-	-	-	-	Throw
MOVE	CMD	Crouching Kick Throw	3+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Spinning Pile Driver	360+P	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Spinning Pile Driver (air)	air 360+P	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Aerial Russian Slam (LK)	623+LK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Aerial Russian Slam (HK)	623+HK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Double Lariat	PP	5	51(39)	15	KD	-12	M	Invuln:1-3F,Calc:Blk
MOVE	SPEC	Double Lariat (air)	air PP	13	15(12)	-	Launch	+16	M	
MOVE	SPEC	Quick Double Lariat	KK	5	18(15)	15	Launch	-3	M	AirFin,Invuln:1-3F,Calc:Blk
MOVE	SPEC	Quick Double Lariat (air)	air KK	13	15(12)	-	Launch	+16	M	
MOVE	SPEC	Banishing Flat (LP)	623+LP	15	1	35	-5	-6	M	Projectile
MOVE	SPEC	Banishing Flat (HP)	623+HP	15	1	35	-5	-6	M	Projectile
MOVE	SPEC	Flying Powerbomb (LK)	41236+LK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Flying Powerbomb (HK)	41236+HK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Mecha Double Lariat	PP	5	51(39)	15	KD	-12	M	Invuln:1-3F,Calc:Blk
MOVE	SPEC	Mecha Quick Double Lariat	KK	5	18(15)	15	Launch	-3	M	AirFin,Invuln:1-3F,Calc:Blk
MOVE	SPEC	Mecha Flying Powerbomb (LK)	41236+LK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Mecha Flying Powerbomb (HK)	41236+HK	-	-	-	-	-	-	Soft KD
MOVE	SPEC	Vodka Fire (Mecha Zangief) (LP)	236+LP	26	1	69	KD	-15	M	Projectile,Calc:Blk
MOVE	SPEC	Vodka Fire (Mecha Zangief) (HP)	236+HP	26	1	93	KD	-15	M	Projectile,Calc:Blk
MOVE	HYPER	Final Atomic Buster	360+PP	-	-	-	-	-	-	Soft KD
MOVE	HYPER	Iron Body (Mecha Zangief and back)	421+LK	-	-	88	-	-	M	
MOVE	HYPER	Ultra Final Atomic Buster	360+KK	-	-	-	-	-	-	Soft KD
MOVE	HYPER	Siberian Blizzard (Mecha Zangief)	360+KK	11	51	46	Launch	-76	M	Invuln:4-7F
NOTE	Jump HP, stick down: recovery continues in a later state, so it is not listed
NOTE	Jump LK, stick down: recovery continues in a later state, so it is not listed
NOTE	Double Lariat (air): recovery continues in a later state, so it is not listed
NOTE	Quick Double Lariat (air): recovery continues in a later state, so it is not listed
NOTE	Jump HP, stick down: stays active until it lands, so the active frames are not listed
NOTE	Jump LK, stick down: stays active until it lands, so the active frames are not listed
