MVC2ML 1
CHAR	31	Spiral	full
ASSIST	alpha	Dancing Sword (L)	Projectile	Stampede Sword	Pos:+80,Dmg:4,Mid,Projectile
ASSIST	beta	Dancing Sword (H)	Variety	Stampede Sword	Pos:-48,Dmg:4,Mid,Projectile
ASSIST	gamma	Standing HP (L)	Ground	Hyper Metamorphose	Pos:-48,Dmg:3,Mid
TRAIT	Dancing Sword (63214+P) puts out swords, up to six; Tsurugi Tobashi (236+button) fires one she has out, stronger with a kick.
TRAIT	Teleport Dance (214+K) teleports her, and the buttons held pick where she comes back.
TRAIT	Six-hand Grapple (623+P) is a throw: up, down or neither picks which, and it also works in the air.
TRAIT	Power Dance (236+KK) and Speed Dance (214+KK) speed her up with a glow; none of her hypers except the swords works while she is sped up.
TRAIT	Sped up, her punches are different ones, and a sped-up punch throws on its hit; Metamorphose (214+PP) ends in a hyper throw.
MOVE	NORM	Stand LP	5LP	5	3	6	+3	+2	M	
MOVE	NORM	Stand MP	5MP	7	5	10	+4	-1	M	Calc:Act
MOVE	NORM	Stand HP	5HP	15	21(18)	26	-5	-20	M	
MOVE	NORM	Stand LK	5LK	5	5	7	+0	-1	M	
MOVE	NORM	Stand MK	5MK	6	2	19	-2	-7	M	Calc:Act
MOVE	NORM	Stand HK	5HK	17	4	18	+3	-4	M	
MOVE	NORM	Crouch LP	2LP	5	3	6	+3	+2	M	
MOVE	NORM	Crouch MP	2MP	7	5	10	+4	-1	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	15	8	15	Launch	-5	M	
MOVE	NORM	Crouch LK	2LK	5	5	7	+0	-1	M	Low
MOVE	NORM	Crouch MK	2MK	7	8	12	-1	-6	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	11	4	24	Launch	-10	M	Launcher
MOVE	NORM	Jump LP	j.LP	4	16	10	-14	-15	M	Overhead
MOVE	NORM	Jump MP	j.MP	9	3	6	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HP	j.HP	11	8	21	-4	-11	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	5	16	11	-15	-16	M	Overhead
MOVE	NORM	Jump MK	j.MK	7	3	15	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	NORM	Jump HK	j.HK	11	4	14	-	-	M	Overhead,AirFin
MOVE	CMD	Jump MP (stick down)	j.2MP	7	7	6	+16	+11	M	Overhead,Calc:Act/Rec
MOVE	CMD	Jump HP (stick down)	j.2HP	11	3	24	-2	-9	M	Overhead,AirFin
MOVE	CMD	Jump MK (stick up)	j.8MK	7	3	17	+18	+13	M	Overhead,Calc:Act/Rec
MOVE	CMD	Air Throw	j.4/6+HP/HK	-	-	-	-	-	-	Throw
MOVE	SPEC	Dancing Sword: the swords come out	63214+P	21	1	24	-22	-16	M	Projectile,Calc:Hit/Blk
MOVE	SPEC	Dancing Sword (air)	air 63214+P	21	1	24	-	-	M	Projectile
MOVE	SPEC	Tsurugi Tobashi	236+any	1	1	46	-4	-6	M	
MOVE	SPEC	Tsurugi Tobashi (air)	air 236+any	1	1	46	-15	-9	M	
MOVE	SPEC	Teleport Dance	214+K	-	-	64	-	-	M	Invuln:1-24F
MOVE	SPEC	Teleport Dance (air)	air 214+K	-	-	64	-	-	M	Invuln:1-24F
MOVE	SPEC	Six-hand Grapple	623+P	-	-	100	-	-	M	Throw
MOVE	SPEC	Six-hand Grapple (air)	air 623+P	-	-	100	-	-	M	Throw
MOVE	HYPER	Metamorphose	214+PP	9	2	10	Launch	+6	M	Dur:420F
MOVE	HYPER	Metamorphose (air)	air 214+PP	9	2	10	Launch	+6	M	Dur:420F
MOVE	HYPER	Power Dance / Speed Dance	236/214+KK	-	-	81	-	-	M	Dur:600F
MOVE	HYPER	Power Dance / Speed Dance (air)	air 236/214+KK	-	-	81	-	-	M	Dur:600F
MOVE	HYPER	Stampede Sword	236+PP	39	1	126	-18	-24	M	Projectile
