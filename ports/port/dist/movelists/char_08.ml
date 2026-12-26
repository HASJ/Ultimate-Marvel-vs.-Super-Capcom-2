MVC2ML 1
CHAR	08	Psylocke	full
ASSIST	alpha	Psy-Blade (H)	Anti-air	Psy-Maelstrom	Pos:-80,Dmg:7,Mid,KD,Invuln:1-3F
ASSIST	beta	Psy-Blast (H)	Projectile	Kocho-Gakure	Pos:+80,Dmg:14,Mid,Projectile
ASSIST	gamma	Psy-Blast (H)	Balance	Psy-Thrust	Pos:+80,Dmg:14,Mid,Projectile
TRAIT	Ninjutsu (63214+any attack button) vanishes, reappears next to the opponent and dashes in the direction of the stick; the dash ends on a hit, a guard or when its timer runs out.
TRAIT	Psy-Blast (236+P) can also be done in the air; Psy-Blade (236+K) is invulnerable on its first frames.
TRAIT	Psy-Blade takes up to two more presses while Psylocke is still rising: LK then HK after the LK version, LK twice after the HK version. Each press starts another slash with its own hits and lifts her again, so the move lasts longer and she recovers later; the table shows a single press.
TRAIT	Leaping Slash (LP, then back, then HK) is a hidden move that is not in the game's move list.
TRAIT	Standing HK with the stick back is a flip and with the stick forward a hop; Jumping HK with the stick up hits twice.
TRAIT	Kocho-Gakure (214+KK) throws butterfly blades; Psy-Thrust (236+PP) is a dash hyper; Psy-Maelstrom (236+KK, ground) is a spinning hyper that hits many times.
MOVE	NORM	Stand LP	5LP	4	3	12	-3	-4	M	
MOVE	NORM	Stand MP	5MP	4	4	19	-3	-8	M	Calc:Act
MOVE	NORM	Stand HP	5HP	6	8	15	Launch	-5	M	Calc:Blk
MOVE	NORM	Stand LK	5LK	4	3	15	+1	+0	M	
MOVE	NORM	Stand MK	5MK	6	4	18	-2	-7	M	Calc:Act
MOVE	NORM	Stand HK	5HK	8	9	16	+2	-5	M	
MOVE	NORM	Crouch LP	2LP	4	2	9	+1	+0	M	
MOVE	NORM	Crouch MP	2MP	6	6	17	-4	-9	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	5	8	27	Launch	-17	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	2	10	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	4	7	10	Launch	+0	M	Calc:Act
MOVE	NORM	Crouch HK	2HK	5	6	22	KD	-10	M	Low
MOVE	NORM	Jump LP	j.LP	5	13	4	+5	+4	M	Overhead
MOVE	NORM	Jump MP	j.MP	5	8	2	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	10	4	17	+12	+7	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	6	13	9	+7	+6	M	Overhead
MOVE	NORM	Jump MK	j.MK	6	10	7	+18	-	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	13	8	8	+13	+8	M	Overhead,AirFin
MOVE	CMD	Back Heavy Kick (flip)	4+HK	30	9	16	+2	-	M	
MOVE	CMD	Forward HK (hop)	6+HK	22	7	15	+3	-4	M	
MOVE	CMD	Jump Up HK (2 hits)	j.8HK	4	16(12)	10	Launch	+16	M	Overhead
MOVE	CMD	Air Throw	j.4/6+HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Psy-Blast (LP)	236+LP	8	1	34	+26	+25	M	Projectile
MOVE	SPEC	Psy-Blast (HP)	236+HP	8	1	34	+26	+24	M	Projectile
MOVE	SPEC	Psy-Blast (air) (LP)	air 236+LP	8	1	28	+24	+17	M	Projectile
MOVE	SPEC	Psy-Blast (air) (HP)	air 236+HP	8	1	28	+7	+0	M	Projectile
MOVE	SPEC	Psy-Blade (LK)	236+LK	4	14	21	KD	-14	M	Invuln:1-3F
MOVE	SPEC	Psy-Blade (HK)	236+HK	5	16	36	KD	-34	M	Invuln:1-3F
MOVE	SPEC	Psy-Blade (air)	air 236+K	4	14	39	KD	-26	M	Invuln:1-3F
MOVE	SPEC	Ninjutsu (L)	63214+any	-	-	84	-	-	M	Invuln:10-37F
MOVE	SPEC	Ninjutsu (H)	63214+any	-	-	84	-	-	M	Invuln:10-37F
MOVE	SPEC	Ninjutsu (air) (L)	air 63214+any	-	-	84	-	-	M	Invuln:10-37F
MOVE	SPEC	Ninjutsu (air) (H)	air 63214+any	-	-	84	-	-	M	Invuln:10-37F
MOVE	SPEC	Leaping Slash (hidden)	LP, 4, HK	3	16(12)	46	KD	-44	M	
MOVE	HYPER	Kocho-Gakure	214+KK	20	1	135	KD	-18	M	Soft KD,Invuln:1-6F
MOVE	HYPER	Kocho-Gakure (air)	air 214+KK	20	1	135	KD	-4	M	Soft KD,Invuln:1-6F
MOVE	HYPER	Psy-Thrust	236+PP	25	45	24	KD	-44	M	Projectile,Calc:Rec
MOVE	HYPER	Psy-Thrust (air)	air 236+PP	27	45	68	KD	-49	M	Projectile
MOVE	HYPER	Psy-Maelstrom	236+KK	12	53(38)	58	HKD	-93	M	
