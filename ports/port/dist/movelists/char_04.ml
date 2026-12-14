MVC2ML 1
CHAR	04	Anakaris	full
ASSIST	alpha	Cobra Blow (H)	Ground	Pharaoh Cobra Throw	Pos:+80,Dmg:18,Mid,Launch
ASSIST	beta	Mummy Drop (H)	Throw	Pharaoh Illusion	Pos:+48
ASSIST	gamma	Coffin Dance (H)	Variety	Coffin Fall	Pos:-64,Dmg:20,Mid,Projectile
TRAIT	Coffin Dance (22+any button) drops a coffin in front of him, in the air as well as on the ground; the button sets how far.
TRAIT	Mummy Drop (236+P) sends a mummy that grabs a standing opponent; a crouching opponent is not caught, and the heavy punch sends it further.
TRAIT	Royal Judgement (air 236+K) is an air-only special that fires Royal Judgement shots.
TRAIT	Pharaoh Cobra Throw (4,6+PP, hyper) is steered by the buttons after its flash: LP, HP, LK and HK each launch one row of cobras, and each button works once.
TRAIT	Pharaoh Magic (HK, LP, 2, LK, HP) and Pharaoh Illusion (LP, LP, 6, LK, HP; ground only) use button-sequence commands instead of stick motions.
MOVE	NORM	Stand LP	5LP	5	3	14	-5	-6	M	
MOVE	NORM	Stand MP	5MP	6	5	16	+0	-5	M	Calc:Act
MOVE	NORM	Stand HP	5HP	10	3	23	+2	-5	M	
MOVE	NORM	Stand LK	5LK	4	3	8	+1	+0	M	
MOVE	NORM	Stand MK	5MK	5	8	20	-9	-14	M	Calc:Act
MOVE	NORM	Stand HK	5HK	10	4	43	-18	-25	M	Calc:Blk
MOVE	NORM	Crouch LP	2LP	4	4	12	-4	-5	M	
MOVE	NORM	Crouch MP	2MP	5	10	23	-12	-17	M	Calc:Act
MOVE	NORM	Crouch HP	2HP	7	4	36	Launch	-22	M	Launcher
MOVE	NORM	Crouch LK	2LK	4	3	12	-3	-4	M	Low
MOVE	NORM	Crouch MK	2MK	9	5	17	-3	-8	M	Low,Calc:Act
MOVE	NORM	Crouch HK	2HK	9	4	29	KD	-15	M	Low
MOVE	NORM	Jump LP	j.LP	4	15	12	-15	-16	M	Overhead
MOVE	NORM	Jump MP	j.MP	6	5	28	-14	-19	M	Overhead,Calc:Act
MOVE	NORM	Jump HP	j.HP	7	6	27	-14	-19	M	Overhead,AirFin
MOVE	NORM	Jump LK	j.LK	-	-	-	-	-	-	Overhead
MOVE	NORM	Jump MK	j.MK	-	-	-	-	-	-	Overhead
MOVE	NORM	Jump HK	j.HK	-	-	-	-	-	-	Overhead,AirFin
MOVE	CMD	Back LK (overhead)	4+LK	23	9	12	-2	-7	M	Overhead
MOVE	CMD	Jump Diagonal Kick	j.1/3LK	13	-	-	+1	-4	M	Overhead
MOVE	CMD	Jump Diagonal Kick	j.1/3HK	13	-	-	+1	-4	M	Overhead
MOVE	CMD	Jump Down Kick	j.2LK	9	-	-	-2	-7	M	Overhead
MOVE	CMD	Jump Down Kick	j.2HK	9	-	-	-2	-7	M	Overhead
MOVE	CMD	Jump Forward Kick	j.6LK	13	12	-	+2	-3	M	Overhead,AirFin
MOVE	CMD	Jump Forward Kick	j.6HK	13	12	-	+2	-3	M	Overhead,AirFin
MOVE	SPEC	Coffin Dance (L)	22+any	-	-	71	-	-	M	Projectile
MOVE	SPEC	Coffin Dance (H)	22+any	-	-	71	-	-	M	Projectile
MOVE	SPEC	Coffin Dance (air) (L)	air 22+any	-	-	67	-	-	M	Projectile
MOVE	SPEC	Coffin Dance (air) (H)	air 22+any	-	-	67	-	-	M	Projectile
MOVE	SPEC	Royal Judgement (air) (LK)	air 236+LK	-	-	59	-	-	M	Projectile
MOVE	SPEC	Royal Judgement (air) (HK)	air 236+HK	-	-	91	-	-	M	Projectile
MOVE	SPEC	Cobra Blow (LP)	4,6+LP	16	11	14	Launch	-7	M	
MOVE	SPEC	Cobra Blow (HP)	4,6+HP	22	14	27	Launch	-23	M	
MOVE	SPEC	Cobra Blow (air) (LP)	air 4,6+LP	16	11	14	Launch	-7	M	
MOVE	SPEC	Cobra Blow (air) (HP)	air 4,6+HP	22	14	27	Launch	-23	M	
MOVE	SPEC	Mummy Drop (LP)	236+LP	-	-	56	-	-	M	
MOVE	SPEC	Mummy Drop (HP)	236+HP	-	-	56	-	-	M	
MOVE	SPEC	Mummy Drop (air) (LP)	air 236+LP	-	-	56	-	-	M	
MOVE	SPEC	Mummy Drop (air) (HP)	air 236+HP	-	-	56	-	-	M	
MOVE	HYPER	Pharaoh Magic	HK, LP, 2, LK, HP	-	-	350	-	-	M	Projectile
MOVE	HYPER	Pharaoh Magic (air)	air HK, LP, 2, LK, HP	-	-	225	-	-	M	Projectile
MOVE	HYPER	Pharaoh Cobra Throw	4,6+PP	-	-	224	-	-	M	Projectile
MOVE	HYPER	Pharaoh Cobra Throw (air)	air 4,6+PP	-	-	224	-	-	M	Projectile
MOVE	HYPER	Pharaoh Illusion	LP, LP, 6, LK, HP	15	9	0	Launch	+9	M	
MOVE	HYPER	Coffin Fall	22+PP	-	-	332	-	-	M	
MOVE	HYPER	Coffin Fall (air)	air 22+PP	-	-	325	-	-	M	
NOTE	Jump Diagonal Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Diagonal Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Down Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Down Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Forward Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Forward Kick: recovery continues in a later state, so it is not listed
NOTE	Jump Diagonal Kick: stays active until it lands, so the active frames are not listed
NOTE	Jump Down Kick: stays active until it lands, so the active frames are not listed
