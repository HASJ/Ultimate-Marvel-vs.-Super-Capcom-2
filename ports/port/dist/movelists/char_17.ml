MVC2ML 1
CHAR	17	Cable	full
ASSIST	alpha	Viper Beam (L)	Projectile	Hyper Viper Beam	Pos:+96,Dmg:4,Mid,Projectile
ASSIST	beta	Psimitar (H)	Anti-air	Hyper Viper Beam	Pos:-48,Dmg:8,Mid,Launch,Invuln:1-4F
ASSIST	gamma	Electrap (L)	Variety	Hyper Viper Beam	Pos:+96,Dmg:12,Mid,Projectile
TRAIT	His beam has a level from 0 to 3: it drops with time and rises with the punch buttons.
TRAIT	Standing HP keeps firing while the button is pressed.
TRAIT	Jumping HP fires down and holds him in the air.
TRAIT	Hyper Viper Beam hits five times; the fifth is the strongest.
TRAIT	Electrap throws a grenade that bursts when the button is released.
TRAIT	Psy-Charge grabs the opponent and shocks them before letting go.
MOVE	NORM	Stand LP	5LP	4	2	8	+2	+1	M	Calc:Blk
MOVE	NORM	Stand MP	5MP	7	2	13	Launch	+1	M	Launcher,Calc:Act/Rec/Blk
MOVE	NORM	Stand HP	5HP	9	2	45	+4	-27	M	Projectile
MOVE	NORM	Stand LK	5LK	5	2	14	-2	-3	M	
MOVE	NORM	Stand MK	5MK	8	3	21	-4	-9	M	Calc:Act
MOVE	NORM	Stand HK	5HK	11	3	24	-2	-9	M	
MOVE	NORM	Crouch LP	2LP	4	2	10	+2	+1	M	
MOVE	NORM	Crouch MP	2MP	9	2	18	+1	-4	M	Calc:Act/Rec
MOVE	NORM	Crouch HP	2HP	9	2	43	Launch	-25	M	
MOVE	NORM	Crouch LK	2LK	4	2	12	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	9	2	22	-3	-8	M	Calc:Act/Rec
MOVE	NORM	Crouch HK	2HK	13	3	24	KD	-9	M	Low
MOVE	NORM	Jump LP	j.LP	4	10	11	+11	+10	M	Overhead
MOVE	NORM	Jump MP	j.MP	8	2	20	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	-	-	-	-	-	-	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	6	3	19	+11	+10	M	Overhead
MOVE	NORM	Jump MK	j.MK	8	2	19	-	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	6	18	+21	+14	M	Overhead,AirFin
MOVE	CMD	Forward HK (step in)	6+HK	20	3	28	-9	-14	M	
MOVE	CMD	Air Throw	j.2/4/6+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Psy-Charge	63214+P	14	5	17	KD	-4	M	Calc:Blk
MOVE	SPEC	Psimitar (LP)	623+LP	4	10	38	Launch	-30	M	Invuln:1-4F
MOVE	SPEC	Psimitar (HP)	623+HP	4	10	58	Launch	-50	M	Invuln:1-4F
MOVE	SPEC	Viper Beam (LP)	236+LP	23	1	52	-16	-23	M	Projectile
MOVE	SPEC	Viper Beam (HP)	236+HP	24	1	78	-18	-25	M	Projectile
MOVE	SPEC	Viper Beam (air) (LP)	air 236+LP	20	1	40	-	-	M	Projectile
MOVE	SPEC	Viper Beam (air) (HP)	air 236+HP	22	1	66	-	-	M	Projectile
MOVE	SPEC	Crackdown (LK)	236+LK	18	2	32	KD	-14	M	Projectile
MOVE	SPEC	Crackdown (HK)	236+HK	18	2	35	KD	-19	M	Projectile
MOVE	SPEC	Electrap	214+K	35	1	11	+10	+16	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Electrap (air)	air 214+K	22	1	22	-	-	M	Projectile
MOVE	HYPER	Hyper Viper Beam	236+PP	29	1	198	Launch	-37	M	Projectile,Calc:Blk
MOVE	HYPER	Hyper Viper Beam (air)	air 236+PP	13	1	158	Launch	-	M	Projectile,Calc:Hit
MOVE	HYPER	Time Flip	236+KK	35	1	2	KD	+32	M	Projectile
NOTE	Crackdown: the start-up is measured point-blank, where the dash ends at once; from range the dash adds frames, up to 24 in all for LK and 28 for HK (measured from mid-stage)
