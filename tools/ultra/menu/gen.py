"""Robi zZz_ultra_menu.pk3 (zakladki Ultra, Gameplay i Combat) z menu JAEnhanced w folderze gry.

gen.py            -> build/ultra/zZz_ultra_menu.pk3
gen.py test [nr]  -> build/ultra/test.pk3, otwiera od razu zakladke o tym numerze
"""
import re,sys,zipfile,os
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GRA",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
ORIG=zipfile.ZipFile(GAME_DIR+"/jaenhanced/zZz_ja_enhanced.pk3")
B=ROOT+"/build/ultra"; os.makedirs(B,exist_ok=True); TEST=len(sys.argv)>1
LIMIT=int(re.search(r"#define\s+MAX_MENUITEMS\s+(\d+)",open(ROOT+"/code/ui/ui_shared.h").read())[1])
def orig(n): return ORIG.read("ui/"+n).decode("latin1").replace("\r\n","\n")
OFF="{ @MENUS_OFF 0 @MENUS_ON 1 }"
ROWS=[ # label, description, kind, cvar, values
("3D Resolution:","Resolution of the 3D world. Lower is faster, menus and HUD stay sharp.","s","r_renderScale","1 .5 1"),
("Reflections:","Reflections on water, floors, metal and stone. Also on the M key.","m","r_ssr",OFF),
("Reflection Resolution:","Resolution of the reflections. Lower is faster and softer.","s","r_ssrScale","0.8 .1 1"),
("Reflection Strength:","How strong the reflections are.","s","r_ssrStrength","0.31 0 1"),
("Ambient Occlusion:","Soft shading in corners and under objects. Also on the O key.","m","r_ao",OFF),
("Occlusion Resolution:","Resolution of the ambient occlusion. Lower is faster and softer.","s","r_aoScale",".5 .25 1"),
("Occlusion Strength:","How dark the ambient occlusion is.","s","r_aoStrength","0.65 0 2"),
("Light Shadows:","How many moving lights cast shadows. More looks better but is slower in fights.","m","r_dlightShadows",'{ @MENUS_OFF 0 "1 Light" 1 "2 Lights" 2 "3 Lights" 3 "All Lights" 32 }'),
("Character Shadows:","Shadows under characters.","m","cg_shadows",'{ @MENUS_NONE 0 "Simple" 1 "Realistic" 4 }'),
("Color Style:","Color grading of the whole picture. Also on the F7 key.","m","r_postfx",'{ @MENUS_OFF 0 "Cinematic" 1 "Dark" 2 "Natural" 3 }'),
("Color Strength:","How strong the color style is.","s","r_postfxStrength","1 0 2"),
("Dark Edges:","Darkening near the edges of the screen.","s","r_postfxVignette","1.6 0 2"),
("Sharpness:","How sharp the picture is.","s","r_postfxSharpen","0.67 0 2"),
("Show FPS:","Shows the frame counter during the game.","m","cg_drawFPS",OFF)]
MATERIAL=[
("Light in the Air:","Lamps, windows, the sun and lightsabers light up the air. Zero turns it off.","s","r_airLight","1 0 2"),
("Lightsaber Light:","How strongly lightsabers light up the room. Zero is the original.","s","cg_saberLight","1 0 2"),
("Bounced Light:","Walls and floors throw their colour on what is next to them. Zero turns it off.","s","r_gi","1 0 2"),
("Glow:","Soft glow around lamps, lightsabers and lasers. Zero turns it off.","s","r_bloom","1.5 0 2"),
("Eye Adaptation:","Bright places get darker and dark ones brighter after a moment, like for real eyes. Zero turns it off.","s","r_autoExposure","2 0 2"),
("Smooth Picture:","Smooth edges and less flicker, made from several frames (TAA).","m","r_taa",OFF),
("Parallax Mapping:","Gives stone, bricks and panels real depth.","m","r_parallaxMapping",OFF),
("Parallax Depth:","How deep the gaps between stones look. The middle is the original.","s","r_parallaxDepth","1.5 0 2"),
("Surface Relief:","How strong bumps and scratches catch the light. The middle is the original.","s","r_normalStrength","0.875 0 2"),
("Glossiness:","How smooth everything is. The middle is the original.","s","r_glossiness","0.75 0.4 1.6"),
("Metal:","How metallic metal looks. The right end is the original.","s","r_metalness","1 0 1"),
("Room Reflections:","Reflections of the surroundings on walls and objects.","s","r_cubeMapStrength","1 0 3"),
("Reflections Use Relief:","How closely the reflections follow bumps and smooth spots.","s","r_ssrMaterial","1 0 1"),
("Texture Detail:","Contrast of walls, floors and objects. Zero is the original.","s","r_textureContrast","1.2 0 1.5")]
GAME=[
("View:","See through the eyes of your character or from behind.","m","cg_thirdPerson",'{ "First Person" 0 "Third Person" 1 }'),
("Camera Style:","Picks a camera. The sliders below can change it further.","m","cg_cameraStyle",'{ "Classic" 0 "Over the Shoulder" 1 "Close" 2 "Far" 3 "Custom" 4 }'),
("Field of View:","How much you see at once. 80 is the original.","s","cg_fov","80 60 120"),
("Camera Distance:","How far the camera is from you.","s","cg_thirdPersonRange","80 30 200"),
("Camera Side:","Moves the camera to the left or right shoulder. The middle is the original.","s","cg_cameraSide","0 -40 40"),
("Camera Height:","How high above your head the camera looks.","s","cg_thirdPersonVertOffset","16 0 40"),
("Camera Movement:","How closely the camera follows your moves.","m","cg_thirdPersonCameraDamp",'{ "Smooth" 0.15 "Normal" 0.3 "Quick" 0.6 "Instant" 1 }'),
("Swap Shoulder:","Key that moves the camera to the other shoulder.","b","swapshoulder",""),
("Movement Speed:","How fast you run. Walking and enemies stay the same. 100% is the original.","s","g_playerSpeed","0.85 .5 1.5"),
("Wall Running:","Fluid: jump at a wall and run on it, jump off to the next one. Original: the old move.","m","g_wallRun",'{ "Original" 0 "Fluid" 1 }'),
("Crouch Slide:","Crouch while running: tap to roll, hold to slide. Original: always roll.","m","g_slide",'{ "Original" 0 "Slide" 1 }'),
("Crosshair Size:","How big the crosshair is.","s","cg_crosshairSize","24 8 48"),
("Status Display:","Health, armor, ammo and Force. Off gives a clean screen.","m","cg_drawStatus",OFF),
("Bodies Stay:","How long dead enemies stay. Forever can slow down big fights.","m","g_corpseRemovalTime",'{ "10 Seconds" 10 "1 Minute" 60 "5 Minutes" 300 "Forever" 0 }')]
COMBAT=[
("Saber Block:","Manual: right button blocks, best just before the hit. Automatic: the original.","m","g_saberManualBlock",'{ "Automatic" 0 "Manual" 1 }'),
("Blade Thickness:","How thick lightsaber blades are.","s","cg_saberThickness","0.8 0.4 1.4"),
("Blade Trail:","How long the streak of light behind a swinging blade is.","s","cg_saberTrailLength","22 5 50"),
("Kick:","Key that kicks, with any weapon.","b","+kick",""),
("Special Attack:","Key for the special lightsaber attack of your style. Uses the Force.","b","+saber_special",""),
("Pistol with Saber:","Key that draws a pistol in your other hand and fires it. Hold it to keep shooting.","b","+saber_pistol",""),
("Lightsaber Damage:","Realistic and Deadly make every hit count, for you and for enemies.","m","g_saberMoreRealistic",'{ "Normal" 0 "Realistic" 1 "Deadly" 2 }'),
("Laser Damage:","How much blaster shots hurt you and enemies. Not sniper rifles or explosions. 1 is the original.","s","g_laserDamage","1.5 .5 3"),
("Roll Dodge:","Chance that shots go through you while you roll, flip or run on walls. Zero is the original.","s","g_rollEvade","0.3 0 1"),
("Realistic Cuts:","Lightsaber cuts limbs off where it hits.","m","g_dismemberRealistic",'{ @MENUS_OFF 0 "Killing Hits" 1 "Also Bodies" 2 }'),
("Saber Locks:","How often lightsabers lock in a duel.","m","g_saberLockRandomNess",'{ "Often" 0 "Normal" 2 "Rare" 8 }'),
("Force Recharge:","How fast the Force comes back.","m","g_forceRegenTime",'{ "Slow" 200 "Normal" 100 "Fast" 50 "Very Fast" 20 }'),
("Dark Side Saber:","Your lightsaber turns red when you join the dark side.","m","g_saberDarkSideSaberColor",OFF)]
TABS=[("ultra","Ultra","Configure reflections, shadows and picture effects.",ROWS),("materials","Light & Materials","Configure light, glow and the depth and shine of walls and objects.",MATERIAL),("gameplay","Gameplay","Configure the camera and the way the game plays.",GAME),("combat","Combat","Configure blocking, combat keys and lightsabers.",COMBAT)]
def items(GLOW,tab,ROWS):
    STEP=min(16,222//len(ROWS))  # the panel is 225 high
    o="//----------------------------------------------------------------------------------------------\n//\t"+tab.upper()+"\n//----------------------------------------------------------------------------------------------\n"
    for i,(l,d,k,c,v) in enumerate(ROWS):
        t="ITEM_TYPE_MULTI" if k=="m" else "ITEM_TYPE_BIND" if k=="b" else "ITEM_TYPE_SLIDER"
        cv=f'cvar\t\t\t\t"{c}"\n\t\t\tcvarFloatList\t\t{v}' if k=="m" else f'cvar\t\t\t\t"{c}"' if k=="b" else f'cvarfloat\t\t\t"{c}" {v}'
        o+=f'''		itemDef
		{{
			name				{tab}_{c.lstrip('+')}
			group				{tab}
			type				{t}
			text				"{l}"
			descText			"{d}"
			{cv}
			rect				260 {187+STEP*i} 340 14
			textalign			ITEM_ALIGN_RIGHT
			textalignx			174
			textaligny			0
			font 				4
			textscale 			1
			forecolor			.615 .615 .956 1
			visible				0
			mouseenter
			{{
				show			{GLOW}
				setitemrect		{GLOW}	260 {186+STEP*i} 340 {STEP}
			}}
			mouseexit
			{{
				hide			{GLOW}
			}}
			action
			{{
				play			"sound/interface/button1.wav" ;
			}}
		}}

'''
    for i,r in enumerate(ROWS):
        c=r[3]
        info='ui_fovInfo' if c=='cg_fov' else 'ui_laserInfo' if c=='g_laserDamage' else 'ui_speedInfo' if c=='g_playerSpeed' else 'ui_rollInfo' if c=='g_rollEvade' else c+'Info' if c.endswith('Scale') else ''
        if not info: continue
        o+=f'''		itemDef
		{{
			name				{c}_value
			group				{tab}
			type				ITEM_TYPE_TEXT
			cvar				"{info}"
			rect				572 {187+STEP*i} 28 14
			textalign			ITEM_ALIGN_LEFT
			textalignx			0
			textaligny			0
			font 				4
			textscale 			.9
			forecolor			.615 .615 .956 1
			visible				0
			decoration
		}}

'''
    return o
def block(s,name):  # the itemDef holding this name
    a=s.rindex("itemDef",0,re.search(r"name\s+"+name+r"\s",s).start()); i=s.index("{",a); n=0
    for j in range(i,len(s)):
        n+=(s[j]=="{")-(s[j]=="}")
        if n==0: return a,j+1
out={}
for f,last,y,warn in (("ingamesetup","cheatsmenubutton",374,1),("setup","jkenhancedmenubutton",351,1)):
    s=orig(f+".menu")
    if f=='ingamesetup':
        pass
    a,b=block(s,"jkenhancedmenubutton"); btn=s[a:b]
    # every tab hides ours and resets the colours of their buttons
    names=[t[0] for t in TABS]
    s=re.sub(r"^([ \t]*)(?:hide|show)(\s+)jkenhanced\s*;[ \t]*$",lambda m:m[0]+"".join(f"\n{m[1]}hide{m[2]}{n} ;" for n in names),s,flags=re.M)
    s=re.sub(r"^([ \t]*)(setitemcolor\s+)jkenhancedmenubutton forecolor [^;\n]*;?[ \t]*$",lambda m:m[0].rstrip().rstrip(";")+" ;"+"".join(f"\n{m[1]}{m[2]}{n}menubutton forecolor 1 .682 0 1 ;" for n in names),s,flags=re.M)
    # our tab buttons, made from the Enhanced one
    base=btn; btns=[]
    for i,(tab,title,desc,rows) in enumerate(TABS):
        btn=base.replace("jkenhancedmenubutton",tab+"menubutton").replace("@SPMOD_JKENHANCED_OPTIONS_DESC",f'"{desc}"').replace("@SPMOD_JKENHANCED",f'"{title}"')
        btn=re.sub(r"\b80 329\b",f"80 {y+21*i}",btn); btn=re.sub(r"\b40 328\b",f"40 {y+21*i-1}",btn)
        others=[n for n in names if n!=tab]
        extra="".join(f"hide\\1{n} ;\n\t\t\t\t" for n in ["jkenhanced"]+others)+('uiScript\\1"loadControls" ;\n\t\t\t\t' if any(r[2]=="b" for r in rows) else "")
        btn=re.sub(r"show(\s+)jkenhanced ;",extra+f"show\\1{tab} ;",btn)
        oth=["jkenhancedmenubutton"]+(["cheatsmenubutton"] if f=="ingamesetup" else [])+[n+"menubutton" for n in others]
        btn=re.sub(r"^([ \t]*)setitemcolor(\s+)"+tab+r"menubutton forecolor.*$",lambda m:"\n".join(f"{m[1]}setitemcolor{m[2]}{n} forecolor 1 .682 0 1 ;" for n in oth)+f"\n{m[1]}setitemcolor{m[2]}{tab}menubutton forecolor 1 1 1 1 ;",btn,flags=re.M)
        btns.append(btn)
    a,b=block(s,last); s=s[:b]+"".join("\n\n\t\t"+x for x in btns)+s[b:]
    if TEST: btn=btns[int(sys.argv[2]) if len(sys.argv)>2 else 0]
    m=re.search(r"^//-+\n//\s*JKENHANCED\s*\n",s,re.M)
    s=s[:m.start()]+"".join(items('button_glow' if f=='ingamesetup' else 'highlight15',t[0],t[3]) for t in TABS)+s[m.start():]
    if TEST and f=='setup': s=s.replace('"setupMenu"','"mainMenu"',1)
    if TEST: # opens straight on our tab
        act=btn[btn.index("setup_background"):]; act="show setup_background"+act[len("setup_background"):act.index("}")]
        i=s.index("{",s.index("onOpen")); j=s.index("}",i); s=s[:j]+act+s[j:]
    n=len(re.findall(r"^\s*itemDef",s,re.M|re.I)); print(f,n,"items", s.count("{")-s.count("}"),"brace diff"); out[f]=s
    if n>LIMIT: sys.exit(f"{f}: {n} elementow, a gra przyjmuje {LIMIT} (MAX_MENUITEMS w code/ui/ui_shared.h) i nie otworzy tego menu")
p=B+("/test.pk3" if TEST else "/zZz_ultra_menu.pk3")
with zipfile.ZipFile(p,"w",zipfile.ZIP_DEFLATED) as z:
    if TEST: z.writestr('ui/menus.txt',orig('menus.txt').replace('loadMenu { "ui/main.menu"','loadMenu { "ui/setup.menu"',1))
    for f,s in out.items(): z.writestr(f"ui/{f}.menu",s.replace("\n","\r\n").encode("latin1")); open(f"{B}/{'t_' if TEST else ''}{f}.menu","w").write(s)
print(p)
