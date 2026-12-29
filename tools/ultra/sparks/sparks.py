"""Makes zZz_ultra_sparks.pk3: saber sparks on walls and on enemies that get hit, and the sounds of a wall hit
and a perfect block. The sounds are mixed from the ones in the game folder. Needs ffmpeg.

sparks.py -> build/ultra/zZz_ultra_sparks.pk3
The code decides when they appear (CG_SaberWallSparks and CG_SaberBodySparks in code/cgame/cg_players.cpp, cvar cg_saberSparks).
"""
import glob, os, subprocess, tempfile, zipfile
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
def tail(count,life,vel,grav,size,length,shader,bounce='0.25 0.5',rgb0='1 0.85 0.55',rgb1='1 0.3 0.05'):
    return f"""Tail
{{
	flags				usePhysics
	count				{count}
	life				{life}
	bounce				{bounce}
	cullrange			2500
	velocity			{vel}
	gravity				{grav}
	rgb
	{{
		start			{rgb0}
		end				{rgb1}
		flags			linear
	}}
	alpha
	{{
		start			1
		end				0
		parm			55
		flags			nonlinear
	}}
	size
	{{
		start			{size}
	}}
	length
	{{
		start			{length}
		end				0.5 2
		flags			linear
	}}
	shaders
	[
		{shader}
	]
}}
"""
def glow(life,size,end,rgb0="1 0.75 0.4",rgb1="1 0.3 0.05"):
    return f"""Particle
{{
	life				{life}
	cullrange			2500
	rotation			0 360
	rgb
	{{
		start			{rgb0}
		end				{rgb1}
		flags			linear
	}}
	alpha
	{{
		start			0.9
		end				0
		flags			linear
	}}
	size
	{{
		start			{size}
		end				{end}
		flags			linear
	}}
	shaders
	[
		gfx/effects/whiteFlare
	]
}}
"""
steam="""Particle
{
	count				%s
	life				500 900
	cullrange			1200
	rotation			0 360
	velocity			10 -14 -14 30 14 14
	gravity				10 25
	alpha
	{
		start			0.15 0.3
		end				0
		flags			linear
	}
	size
	{
		start			3 6
		end				12 24
		flags			linear
	}
	shaders
	[
		gfx/misc/steam
	]
}
"""
def light(k,life='180 260',rgb0='1 0.65 0.3',rgb1='1 0.3 0.05'):
    return f"""Light
{{
	life				{life}
	cullrange			2500
	origin				8 0 0
	rgb
	{{
		start			{rgb0}
		end				{rgb1}
		flags			linear
	}}
	size
	{{
		start			{160*k:.0f} {200*k:.0f}
		end				20
		flags			linear
	}}
}}
"""
# Strength of the effects, 1 = the first version, which was too strong. Scales the number of sparks,
# and the flash by the square root, so it changes less.
WALL=0.5		# a cut along a wall
TOUCH=0.25		# the blade only touches a wall, added to the original sparks
BODY=0.75		# an enemy that got hit
def n(k,a,b): return f'{int(a*k+0.5)} {max(1,int(b*k+0.5))}'
# x = away from the wall and along the cut
def slash(k,flash):
    return tail(n(k,5,8),'350 800','140 -110 -110 420 110 110','-450 -750','0.4 0.8','8 20','gfx/misc/spark') \
         + tail(n(k,2,4),'700 1300','60 -90 -90 220 90 90','-400 -600','0.3 0.5','3 8','gfx/misc/spark','0.35 0.6') + flash
def hit(k,flash):
    return tail(n(k,34,44),'400 900','120 -230 -230 520 230 230','-450 -750','0.5 1.0','10 26','gfx/misc/spark') \
         + tail(n(k,14,20),'800 1500','60 -140 -140 260 140 140','-400 -600','0.3 0.6','3 9','gfx/misc/spark','0.35 0.6') + flash
# Wall hit: saber crack, punch, crumbling, muffled explosion and a low tone. Each: file, volume, decay in seconds.
WALL_SOUNDS=[
    [('saber/saberblock1',.75,.30),('melee/punch2',1.1,.25),('explosions/debris1',.55,.40),('explosions/explode_muffled1',.8,.28)],
    [('saber/saberblock3',.75,.30),('melee/punch4',1.1,.25),('explosions/debris2',.55,.40),('explosions/explode_muffled3',.8,.28)],
    [('saber/saberhit1',.95,.30),('melee/punch3',1.1,.25),('explosions/debris1',.55,.40),('explosions/explode_muffled1',.8,.28)]]
WALL_FILES=[f'sound/weapons/saber/ultra_wallhit{i+1}.wav' for i in range(len(WALL_SOUNDS))]
# Perfectly blocked shot: loud deflection, metallic crack and a short ringing tone
PERFECT_SOUNDS=[
    [('blaster/reflect1',1.5,.5),('saber/saberblock1',1.0,.25)],
    [('blaster/reflect2',1.5,.5),('saber/saberblock5',1.0,.25)],
    [('blaster/reflect3',1.5,.5),('saber/saberblock8',1.0,.25)]]
PERFECT_FILES=[f'sound/weapons/saber/ultra_perfect{i+1}.wav' for i in range(len(PERFECT_SOUNDS))]
LOW_TONE='0.8*sin(2*PI*({tone}*t+6*(1-exp(-t/0.05))))*exp(-t/0.13)'
BELL_TONE='0.22*(sin(2*PI*{tone}*t)+0.5*sin(2*PI*{tone}*2.76*t)*exp(-t/0.08))*exp(-t/0.22)'
def make_sound(index,layers,tone,formula=LOW_TONE):
    with tempfile.TemporaryDirectory() as tmp:
        cmd=['ffmpeg','-v','error','-y']; f=[]
        for i,(name,vol,decay) in enumerate(layers):
            z,real=next(index[k] for k in (f'sound/weapons/{name}.mp3',f'sound/weapons/{name}.wav') if k in index)
            src=f'{tmp}/{i}{real[-4:]}'; open(src,'wb').write(z.read(real)); cmd+=['-i',src]
            # without the quiet start, so the hit is heard at once
            f.append(f'[{i}]aresample=44100,aformat=channel_layouts=mono,silenceremove=start_periods=1:start_threshold=0.08:detection=peak,asetpts=N/SR/TB,'
                     f'aeval=val(0)*{vol}*exp(-t/{decay})[a{i}]')
        n=len(layers)
        f.append(f'aevalsrc={formula.format(tone=tone)}:s=44100:d=1.2[a{n}]')
        f.append(''.join(f'[a{i}]' for i in range(n+1))+f'amix=inputs={n+1}:normalize=0,asoftclip=tanh,volume=1.2,alimiter=limit=0.95:level=0,atrim=0:1.2,afade=out:st=0.9:d=0.3[o]')
        cmd+=['-filter_complex',';'.join(f),'-map','[o]','-ac','1','-ar','22050','-c:a','pcm_s16le','-bitexact','-map_metadata','-1',tmp+'/o.wav']
        subprocess.run(cmd,check=True); return open(tmp+'/o.wav','rb').read()
sound=lambda files: 'Sound\n{\n	cullrange			2500\n	sounds\n	[\n'+''.join(f'		{p}\n' for p in files)+'	]\n}\n'
r=lambda k,a,b: f'{a*k**0.5:.0f} {b*k**0.5:.0f}'
EFFECTS={
    'wall_slash': slash(WALL, glow('60 110',r(WALL,9,14),'3')+steam%'0 1'),
    'wall_hit':   hit(WALL, glow('120 180',r(WALL,26,34),'6')+steam%'1 2'+light(WALL**0.5)+sound(WALL_FILES)),
    'wall_touch': tail(n(TOUCH,5,8),'300 650','70 -60 -60 220 60 60','-450 -700','0.3 0.6','4 12','gfx/misc/spark') \
                + tail(n(TOUCH,2,4),'600 1000','40 -50 -50 120 50 50','-400 -600','0.3 0.5','2 6','gfx/misc/spark','0.35 0.6'),
    # more flash on a body: bright center, glow and light
    'body_slash': slash(BODY, glow('70 120','12 18','4')+light(0.6,'80 120')),
    'body_hit':   hit(BODY, glow('90 130','14 18','30')+glow('160 240','34 42','8')+light(1.2)),
    # perfect block: white and blue flash, the sparks fly back at the shooter
    'perfect_block': tail('26 34','250 600','260 -170 -170 620 170 170','-250 -450','0.5 0.9','12 30','gfx/misc/spark',rgb0='1 1 1',rgb1='0.4 0.7 1') \
                + glow('110 140','9 12','24','1 1 1','0.6 0.8 1')+glow('200 280','24 28','6','0.6 0.8 1','0.2 0.45 1') \
                + light(0.9,'200 280','0.8 0.9 1','0.3 0.5 1')+sound(PERFECT_FILES),
}
os.makedirs(ROOT+'/build/ultra',exist_ok=True)
index={n.lower():(z,n) for z in map(zipfile.ZipFile,sorted(glob.glob(GAME_DIR+'/base/*.pk3'))) for n in z.namelist()}
target=ROOT+'/build/ultra/zZz_ultra_sparks.pk3'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
    for name,efx in EFFECTS.items(): z.writestr(f'effects/saber/{name}.efx',efx)
    for i,p in enumerate(WALL_FILES): z.writestr(p,make_sound(index,WALL_SOUNDS[i],50+4*i))
    for i,p in enumerate(PERFECT_FILES): z.writestr(p,make_sound(index,PERFECT_SOUNDS[i],1850+140*i,BELL_TONE))
print(target)
