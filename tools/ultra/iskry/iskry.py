"""Robi zZz_ultra_sparks.pk3: iskry, gdy miecz uderza w sciane podczas ataku.

iskry.py -> build/ultra/zZz_ultra_sparks.pk3
Ile ich leci, ustawia kod (CG_SaberWallSparks w code/cgame/cg_players.cpp, cvar cg_saberSparks).
"""
import os, zipfile
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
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
def glow(life,size,end):
    return f"""Particle
{{
	life				{life}
	cullrange			2500
	rotation			0 360
	rgb
	{{
		start			1 0.75 0.4
		end				1 0.3 0.05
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
light="""Light
{
	life				180 260
	cullrange			2500
	origin				8 0 0
	rgb
	{
		start			1 0.65 0.3
		end				1 0.3 0.05
		flags			linear
	}
	size
	{
		start			160 200
		end				20
		flags			linear
	}
}
"""
# x = kierunek od sciany i za cieciem
slash = tail('5 8','350 800','140 -110 -110 420 110 110','-450 -750','0.4 0.8','8 20','gfx/misc/spark') \
      + tail('2 4','700 1300','60 -90 -90 220 90 90','-400 -600','0.3 0.5','3 8','gfx/misc/spark','0.35 0.6') \
      + glow('60 110','9 14','3') + steam%'0 1'
hit   = tail('34 44','400 900','120 -230 -230 520 230 230','-450 -750','0.5 1.0','10 26','gfx/misc/spark') \
      + tail('14 20','800 1500','60 -140 -140 260 140 140','-400 -600','0.3 0.6','3 9','gfx/misc/spark','0.35 0.6') \
      + glow('120 180','26 34','6') + steam%'2 3' + light
os.makedirs(ROOT+'/build/ultra',exist_ok=True)
target=ROOT+'/build/ultra/zZz_ultra_sparks.pk3'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
    z.writestr('effects/saber/wall_slash.efx',slash)
    z.writestr('effects/saber/wall_hit.efx',hit)
print(target)
