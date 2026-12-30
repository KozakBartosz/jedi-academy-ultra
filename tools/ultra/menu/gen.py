"""Makes zZz_ultra_menu.pk3 from the menus in the game folder: the main menu with a map behind it, the other menus in light blue,
and the tabs Ultra, Light & Materials, Gameplay, Combat and Guns.

gen.py            -> build/ultra/zZz_ultra_menu.pk3
gen.py test [n]   -> build/ultra/test.pk3, opens straight on tab number n (from 0)
gen.py empty      -> build/ultra/zZz_ultra_menu.pk3 with a main menu without text, for start.sh
"""
import re,sys,zipfile,os,io
from PIL import Image,ImageChops,ImageFilter
import blue_theme,skilltree
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
GAME_DIR=os.environ.get("GAME_DIR",os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
ORIG=zipfile.ZipFile(GAME_DIR+"/jaenhanced/zZz_ja_enhanced.pk3")
B=ROOT+"/build/ultra"; os.makedirs(B,exist_ok=True); EMPTY=sys.argv[1:]==["empty"]; TEST=len(sys.argv)>1 and not EMPTY
LIMIT=int(re.search(r"#define\s+MAX_MENUITEMS\s+(\d+)",open(ROOT+"/code/ui/ui_shared.h").read())[1])
def orig(n): return ORIG.read("ui/"+n).decode("latin1").replace("\r\n","\n")
OFF="{ @MENUS_OFF 0 @MENUS_ON 1 }"
ROWS=[ # label, description, kind, cvar, values
("3D Resolution:","Resolution of the 3D world. Lower is faster, menus and HUD stay sharp.","s","r_renderScale","1 .5 1"),
("Reflections:","Reflections on water, floors, metal and stone. Also on the M key.","m","r_ssr",OFF),
("Reflection Resolution:","Resolution of the reflections. Lower is faster and softer.","s","r_ssrScale","0.8 .1 1"),
("Reflection Strength:","How strong the reflections are.","s","r_ssrStrength","0.31 0 1"),
("Saber Reflections:","Calculated ones are smooth and never break up. Screen is the old way.","m","r_ssrSabers",'{ "Screen" 0 "Calculated" 1 }'),
("Saber Reflection Blur:","How soft the reflections of lightsabers are.","s","r_ssrSaberBlur","1 0 3"),
("Ambient Occlusion:","Soft shading in corners and under objects. Also on the O key.","m","r_ao",OFF),
("Occlusion Resolution:","Resolution of the ambient occlusion. Lower is faster and softer.","s","r_aoScale",".5 .25 1"),
("Occlusion Strength:","How dark the ambient occlusion is.","s","r_aoStrength","0.65 0 2"),
("Light Shadows:","How many moving lights cast shadows. More looks better but is slower in fights.","m","r_dlightShadows",'{ @MENUS_OFF 0 "1 Light" 1 "2 Lights" 2 "3 Lights" 3 "All Lights" 32 }'),
("Character Shadows:","Shadows under characters.","m","cg_shadows",'{ @MENUS_NONE 0 "Simple" 1 "Realistic" 4 }'),
("Force Effects:","New look of Force powers and the green bowcaster. Works from the next map.","m","cg_ultraEffects",'{ "Original" 0 "Ultra" 1 }'),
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
("Soft Smoke:","Smoke, fire and glows fade out near walls and floors instead of being cut off.","m","r_softParticles",OFF),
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
("XP Bar:","Experience to the next skill point, at the bottom of the screen.","m","cg_skillXPBar",OFF),
("Bodies Stay:","How long dead enemies stay. Forever can slow down big fights.","m","g_corpseRemovalTime",'{ "10 Seconds" 10 "1 Minute" 60 "5 Minutes" 300 "Forever" 0 }')]
COMBAT=[
("Skill Tree:","Path of Jedi: missions give points for the Skills tab of the datapad. Off: the original Force powers.","m","g_skillTree",OFF),
("Skill Points:","With XP a mission gives 1 point, and goals, enemies, secrets and supplies the rest, also during it. Without: 2 for a mission.","m","g_skillTreeXP",'{ "Missions Only" 0 "Missions and XP" 1 }'),
("Saber Block:","Manual: right button blocks, best just before the hit. Automatic: the original.","m","g_saberManualBlock",'{ "Automatic" 0 "Manual" 1 }'),
("Blade Thickness:","How thick lightsaber blades are.","s","cg_saberThickness","0.8 0.4 1.4"),
("Blade Trail:","How long the streak of light behind a swinging blade is.","s","cg_saberTrailLength","22 5 50"),
("Kick:","Key that kicks, with any weapon.","b","+kick",""),
("Special Attack:","Key for the special lightsaber attack of your style. Uses the Force.","b","+saber_special",""),
("Pistol with Saber:","Key that draws a pistol in your other hand and fires it. Hold it to keep shooting.","b","+saber_pistol",""),
("Lightsaber Damage:","Realistic and Deadly make every hit count, for you and for enemies.","m","g_saberMoreRealistic",'{ "Normal" 0 "Realistic" 1 "Deadly" 2 }'),
("Laser Damage:","How much blaster shots hurt you and enemies. Not sniper rifles or explosions. 1 is the original.","s","g_laserDamage","1.5 .5 3"),
("Roll Dodge:","Chance to avoid a hit at the start and end of a roll. The middle is safe. Zero is the original.","s","g_rollDodge","0.5 0 1"),
("Flip Dodge:","Chance that shots go through you while you flip or run on walls. Zero is the original.","s","g_rollEvade","0.3 0 1"),
("Realistic Cuts:","Lightsaber cuts limbs off where it hits.","m","g_dismemberRealistic",'{ @MENUS_OFF 0 "Killing Hits" 1 "Also Bodies" 2 }'),
("Saber Locks:","How often lightsabers lock in a duel.","m","g_saberLockRandomNess",'{ "Often" 0 "Normal" 2 "Rare" 8 }'),
("Force Recharge:","How fast the Force comes back.","m","g_forceRegenTime",'{ "Slow" 200 "Normal" 100 "Fast" 50 "Very Fast" 20 }'),
("Dark Side Saber:","Your lightsaber turns red when you join the dark side.","m","g_saberDarkSideSaberColor",OFF)]
GUNS=[
("Right Button:","Aim: brings the gun closer to the middle and zooms in a little, the second fire is on the special attack key. Original: second fire.","m","g_gunAim",'{ "Original" 0 "Aim" 1 }'),
("Second Fire, Reload:","Key for the second fire. With rifles, pistols and the bowcaster a tap reloads and holding it switches the kind of shots.","b","+saber_special",""),
("Aiming Zoom:","How much closer everything looks while you aim. 1 is no zoom.","s","cg_gunAimZoom","1.5 1 2.5"),
("Speed While Aiming:","How fast you move while you aim a gun.","m","g_gunAimWalk",'{ "Run" 0 "Walk" 1 }'),
("Spread Without Aim:","How much further from the crosshair shots can land when you do not aim. Pistols get half of it. Zero is the original.","s","g_gunHipSpread","2.2 0 5"),
("Pistol Shooting:","Quick Clicks: every click fires, on both pistols. Original: slower, and both have the charged shot.","m","g_pistolClickTime",'{ "Original" 0 "Quick Clicks" 140 }'),
("Rifle Shooting:","Quick Clicks: every click fires. Original: a fixed speed.","m","g_rifleClickTime",'{ "Original" 0 "Quick Clicks" 200 }'),
("Rifle Fire Mode:","Single shots or automatic fire. In the game hold the special attack key to change it.","m","g_rifleAuto",'{ "Single" 0 "Automatic" 1 }'),
("Rifle Magazine:","Shots before a reload. Off: rifles never need one, as in the original.","m","g_rifleMagazine",'{ @MENUS_OFF 0 "20 Shots" 20 "30 Shots" 30 "50 Shots" 50 }'),
("Pistol Magazine:","Shots before a reload. A charged shot uses up to five. Off: never a reload, as in the original.","m","g_pistolMagazine",'{ @MENUS_OFF 0 "10 Shots" 10 "15 Shots" 15 "20 Shots" 20 }'),
("Bowcaster Magazine:","Bolts before a reload. A charged shot uses up to five. Off: never a reload, as in the original.","m","g_bowcasterMagazine",'{ @MENUS_OFF 0 "5 Bolts" 5 "10 Bolts" 10 "15 Bolts" 15 }'),
("Extra Weapons:","More pistols, carbines and clone guns, to pick before a mission or always with you. Press the number of a weapon again to switch. Works from the next map.","m","g_extraWeapons",'{ @MENUS_OFF 0 "Pick Them" 1 "All of Them" 2 }'),
("Gun Size:","How close to your eyes guns are when you look through the eyes. 1 is the original.","s","cg_gunClose","1.4 1 2"),
("Gun to the Side:","How far from the middle of the screen the gun rests until you aim. Zero keeps it in the middle.","s","cg_gunAside","1 0 3"),
("Gun Tilt:","How much the gun turns to the side while you crouch or slide. Zero is the original.","s","cg_gunTilt","1 0 2"),
("Hands on Guns:","Your hands hold the guns that have new models when you look through the eyes.","m","cg_gunHands",OFF)]
TABS=[("ultra","Ultra","Configure reflections, shadows and picture effects.",ROWS),("materials","Light & Materials","Configure light, glow and the depth and shine of walls and objects.",MATERIAL),("gameplay","Gameplay","Configure the camera and the way the game plays.",GAME),("combat","Combat","Configure blocking, combat keys and lightsabers.",COMBAT),("guns","Guns","Configure aiming, fire modes and how guns look in your hands.",GUNS)]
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
        info='ui_fovInfo' if c=='cg_fov' else 'ui_laserInfo' if c=='g_laserDamage' else 'ui_speedInfo' if c=='g_playerSpeed' else 'ui_rollInfo' if c=='g_rollDodge' else 'ui_flipInfo' if c=='g_rollEvade' else c+'Info' if c.endswith('Scale') else ''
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
    # all buttons of the column closer together, so the last one stays above BACK and EXIT
    ys=sorted({int(v) for v in re.findall(r"\b80 (\d{3}) 1[78]0 24\b",s)}); row={v:185+20*i for i,v in enumerate(ys)}
    s=re.sub(r"\b80 (\d{3})(?= 1[78]0 24\b)",lambda m:f"80 {row[int(m[1])]}",s)
    s=re.sub(r"\b40 (\d{3})(?= 220 26\b)",lambda m:f"40 {row[int(m[1])+1]-1}",s)
    if TEST: btn=btns[int(sys.argv[2]) if len(sys.argv)>2 else 0]
    m=re.search(r"^//-+\n//\s*JKENHANCED\s*\n",s,re.M)
    s=s[:m.start()]+"".join(items('button_glow' if f=='ingamesetup' else 'highlight15',t[0],t[3]) for t in TABS)+s[m.start():]
    if TEST and f=='setup': s=s.replace('"setupMenu"','"mainMenu"',1)
    if TEST: # opens straight on our tab
        act=btn[btn.index("setup_background"):]; act="show setup_background"+act[len("setup_background"):act.index("}")]
        i=s.index("{",s.index("onOpen")); j=s.index("}",i); s=s[:j]+act+s[j:]
    n=len(re.findall(r"^\s*itemDef",s,re.M|re.I)); print(f,n,"items", s.count("{")-s.count("}"),"brace diff"); out[f]=s
    if n>LIMIT: sys.exit(f"{f}: {n} items, but the game takes {LIMIT} (MAX_MENUITEMS in code/ui/ui_shared.h) and will not open this menu")
def splash(start,title,YELLOW):
    """The picture shown while the game starts: the first frame of the main menu with the title over it."""
    W,H=1920,1080; im=Image.open(start).convert("RGB").resize((W,H),Image.LANCZOS); black=Image.new("RGB",(W,H))
    v=Image.radial_gradient("L").resize((W,H)).point(lambda v:max(0,min(255,v*.9-45))); im=Image.composite(black,im.point(lambda v:min(255,255*(v/255)**.8)),v)
    m=title(1060); F=Image.new("L",(W,H)); F.paste(m,((W-m.width)//2,150))
    im=Image.composite(black,im,F.filter(ImageFilter.GaussianBlur(26)).point(lambda v:v*.6))
    im=ImageChops.screen(im,Image.composite(Image.new("RGB",(W,H),(255,180,0)),black,F.filter(ImageFilter.GaussianBlur(30)).point(lambda v:v*.38)))
    im=Image.composite(Image.new("RGB",(W,H),YELLOW),im,F)
    # the legal text at the bottom of the original one
    o=Image.open(io.BytesIO(ORIG.read("menu/splash.jpg"))).convert("L"); w,h=o.size; o=o.crop((int(w*.385),int(h*.948),int(w*.615),int(h*.992))).resize((round(W*.23),round(H*.044)),Image.LANCZOS)
    L=Image.new("L",(W,H)); L.paste(o.point(lambda v:max(0,min(255,(v-90)*2))),(round(W*.385),round(H*.948))); im=Image.composite(Image.new("RGB",(W,H),(150,190,198)),im,L)
    f=io.BytesIO(); im.resize((2048,1024),Image.LANCZOS).save(f,"JPEG",quality=92,subsampling=0); return f.getvalue()
def story_menu(main):
    """The screen after NEW: which story to play. The same picture and marker as in main.menu, with other buttons at the bottom."""
    m=main[main.index("\tmenuDef\n"):main.index("\t\titemDef\n\t\t{\n\t\t\tname\t\t\tnewgamebutton")]
    m=m.replace('"mainMenu"','"storyMenu"').replace("setfocus\t\tnewgamebutton","setfocus\t\tacademybutton")
    m=re.sub(r"\n\t\t\texec\t.*","",m)   # the music of the main menu keeps playing
    m,n=re.subn(r"close\t\t\tmainMenu ;\n\t\t\topen\t\t\tquitMenu","close\t\t\tstoryMenu ;\n\t\t\topen\t\t\tmainMenu",m); assert n==1
    start='close\t\tall ;\n\t\t\t\tsetcvar\t\tui_story %s ;\n\t\t\t\topen\t\tnewgamefirstMenu'
    # name, text, description, left edge, width of the text, action or None for a dimmed one, condition
    for name,text,desc,x,w,action,cond in (
        ("academy","JEDI ACADEMY","The story of Jaden Korr",88,112,start%"academy",""),
        ("outcast","JEDI OUTCAST","The story of Kyle Katarn, played with your own character",248,117,"close\t\tall ;\n\t\t\t\topen\t\toutcastWeapons",'"1"'),
        ("outcast_no","JEDI OUTCAST","Needs a pack made from your own copy of Jedi Outcast",248,117,None,'"0"'),
        ("coop","CO-OP","Three players, both stories. Coming later",413,50,None,""),
        ("storyback","BACK","@MENUS_BACKTOMAIN",511,41,"close\t\tall ;\n\t\t\t\topen\t\tmainMenu","")):
        cond=f"\t\t\tcvarTest\t\tui_outcast\n\t\t\tshowCvar\t\t{{ {cond} }}\n" if cond else ""
        act=f"""\t\t\taction
			{{
				play		"sound/interface/button1.wav" ;
				{action}
			}}
""" if action else ""
        over=(f"""\t\t\tmouseEnter
			{{
				show		marker
				setitemrect	marker {x} 437 {w} 2
			}}
			mouseExit
			{{
				hide		marker
			}}
""" if action else "")
        m+=f"""		itemDef
		{{
			name			{name}button
			group			toprow
			type			ITEM_TYPE_BUTTON
			style			WINDOW_STYLE_EMPTY
			text			"{text}"
			descText		"{desc}"
			rect			{x-10} 412 {w+20} 28
			font			3
			textscale		1
			textalign		ITEM_ALIGN_CENTER
			textalignx		{w//2+10}
			textaligny		2
			textstyle		1
			forecolor		{"1 .84 .04 1" if action else ".6 .68 .74 .75"}
			visible			1
{cond}{over}{act}		}}

"""
    return m+"\t}\n"
# name in the weapon menu of Academy, number in the game (weapons.h)
WEAPONS=(("saber",1),("bpistol",2),("brifle",3),("disruptor",4),("bowcaster",5),("repeater",6),("demp",7),("flechette",8),("rocket",9),("thermal",10),("tripmine",11),("detpack",12),("concussion",13))
# weapons the menu of Academy does not have: name, number, ammo index and amount, column, icon, what the game says about it
EXTRA=(("imp",34,2,300,28,"w_icon_imp_pistol","Imperial pistol. The sidearm of Imperial officers: a light blaster that fires one exact shot at a time."),
    ("dh17",35,2,300,137,"w_icon_dh-17","DH-17 blaster pistol. Rebel troops carried it on their ships. It hits like the Imperial pistol."),
    ("e5",30,2,300,224,"w_icon_droid_blaster","E-5 blaster carbine. The gun of the battle droids of the Clone Wars. Fires fast, but not very exact."),
    ("dc15s",31,2,300,312,"w_icon_dc15s","DC-15S blaster carbine. The short gun of the clone troopers, good at a small distance."),
    ("dc15a",32,2,300,400,"w_icon_dc15a","DC-15A blaster rifle. The long rifle of the clone troopers, for exact shots at a long distance."),
    ("z6",33,2,300,506,"w_icon_repeater","Z-6 rotary cannon. Heavy clone troopers used it against whole groups. It eats ammunition very fast."))
def extra_weapons(s):
    """A third row in the weapon choice of Academy. The big picture and the text below move down to make place."""
    head="\t\titemDef\n\t\t{\n"; o=""
    test='\t\t\tcvarTest\t\tg_extraWeapons\n\t\t\thideCvar\t\t{ "0" }\n'
    def picture(name,rect,bg,color,seen): return head+f'\t\t\tname\t\t\t{name}\n\t\t\tgroup\t\t\tnormal_icon\n\t\t\tstyle\t\t\tWINDOW_STYLE_SHADER\n\t\t\trect\t\t\t{rect}\n\t\t\tbackground\t\t"{bg}"\n\t\t\tforecolor\t\t{color}\n\t\t\tvisible\t\t\t{seen}\n\t\t\tdecoration\n{test}\t\t}}\n\n'
    for n,wp,ammo,amount,x,icon,desc in EXTRA:
        icon="gfx/hud/"+icon
        o+=picture(n+"_hex_background",f"{x-1} 184 88 120","gfx/menus/hex_pattern_gray","0 .5 0 1",1)
        o+=picture(n+"_icon",f"{x-2} 174 80 80",icon+"_na","1 1 1 1",1)+picture(n+"_icon_lit",f"{x-2} 174 80 80",icon,"1 1 1 1",0)
        o+=head+f'''			name			{n}_button
			group			weapon_button
			type			ITEM_TYPE_BUTTON
			rect			{x} 184 79 64
			forecolor		1 1 1 1
			desctext		@MENUS_CLICKSELECT
			visible			1
{test}			mouseEnter
			{{
				hide		{n}_icon
				show		{n}_icon_lit
				show		weapon_icon
				setitembackground	weapon_icon	"{icon}_na"
				show		weapon_desc
				setitemtext	weapon_desc	"{desc}"
			}}
			mouseExit
			{{
				show		{n}_icon
				hide		{n}_icon_lit
			}}
			action
			{{
				uiScript	"addweaponselection" "{wp}" "{ammo}" "{amount}" "{n}_icon" "{n}_icon_lit" "{n}_hex_background" "sound/weapons/blaster/select.wav"
			}}
		}}

'''
    for name,old,new in (("weapon_icon","20 200 128 128","20 247 110 110"),("weapon_desc","130 187 490 175","130 254 490 102")):
        a,b=block(s,name); t=s[a:b]; assert old in t,name; s=s[:a]+t.replace(old,new)+s[b:]
    a,_=block(s,"setup_background")   # first, so that the window with instructions covers the row
    return s[:a]+o.replace("\n","\r\n").lstrip()+"\t\t"+s[a:]
def outcast_weapons(s):
    """What to start Jedi Outcast with. Made from the weapon choice of Academy, but any number can be on, the lightsaber too.
    The game keeps the choice in g_outcastArsenal, ui_outcast_weapon<number> only say which pictures are lit."""
    def item(name,rect,rest): return f"\t\titemDef\n\t\t{{\n\t\t\tname\t\t\t{name}\n\t\t\trect\t\t\t{rect}\n\t\t\tvisible\t\t\t1\n{rest}\t\t}}\n\n"
    def old(name): a,b=block(s,name); return s[a:b]
    def get(t,key): return re.search(r"\b"+key+r"\s+([^\r\n]+)",t)[1].strip()
    def picture(name,rect,bg,color,cond): return item(name,rect,f"\t\t\tstyle\t\t\tWINDOW_STYLE_SHADER\n\t\t\tbackground\t\t{bg}\n\t\t\tforecolor\t\t{color}\n\t\t\tdecoration\n{cond}")
    def button(name,x,y,w,h,text,desc,action,size=2):
        return item(name,f"{x} {y} {w} {h}",f'''			type			ITEM_TYPE_BUTTON
			text			"{text}"
			descText		"{desc}"
			font			{size}
			textscale		.9
			textalign		ITEM_ALIGN_CENTER
			textalignx		{w//2}
			textaligny		0
			forecolor		1 .84 .04 1
			mouseEnter
			{{
				show		button_glow
				setitemrect	button_glow {x} {y} {w} {h}
			}}
			mouseExit
			{{
				hide		button_glow
			}}
			action
			{{
				play		"sound/interface/button1.wav" ;
				{action}
			}}
''')
    o='''	menuDef
	{
		name				"outcastWeapons"
		fullScreen			1
		rect				0 0 640 480
		visible				1
		focusColor			1 1 1 1
		descX				320
		descY				424
		descScale			1
		descColor			1 .84 .04 .8
		descAlignment			ITEM_ALIGN_CENTER

		onOpen
		{
			uiScript		"outcastweapon" "0"
		}
		onESC
		{
			play			"sound/interface/esc.wav" ;
			close			all ;
			open			storyMenu
		}

'''
    o+="\t\t"+old("background")+"\n\n"
    o+=item("title","0 15 640 18",'''			type			ITEM_TYPE_TEXT
			text			"CHOOSE WHAT YOU START WITH"
			font			2
			textscale		.8
			textalign		ITEM_ALIGN_CENTER
			textalignx		320
			forecolor		1 1 1 1
			decoration
''')
    o+="\t\t"+old("button_glow")+"\n\n"
    for name,n in WEAPONS+tuple(e[:2] for e in EXTRA):
        hexagon,icon,lit,but=(old(name+e) for e in ("_hex_background","_icon","_icon_lit","_button"))
        desc=re.search(r'setitemtext\s+weapon_desc\s+(@\w+|"[^"]+")',but)[1]
        off,on=(f'\t\t\tcvarTest\t\tui_outcast_weapon{n}\n\t\t\tshowCvar\t\t{{ "{v}" }}\n' for v in (0,1))
        o+=picture(name+"_hex_off",get(hexagon,"rect"),get(hexagon,"background"),".25 .32 .36 1",off)
        o+=picture(name+"_hex_on",get(hexagon,"rect"),get(hexagon,"background"),"1 .84 .04 1",on)
        o+=picture(name+"_off",get(icon,"rect"),get(icon,"background"),".6 .6 .6 1",off)
        o+=picture(name+"_on",get(lit,"rect"),get(lit,"background"),"1 1 1 1",on)
        o+=item(name+"_button",get(but,"rect"),f'''			type			ITEM_TYPE_BUTTON
			descText		"Click to take it or to leave it"
			forecolor		1 1 1 1
			mouseEnter
			{{
				show		weapon_icon
				setitembackground	weapon_icon	{get(icon,"background")}
				show		weapon_desc
				setitemtext	weapon_desc	{desc}
			}}
			action
			{{
				play		"sound/interface/button1.wav" ;
				uiScript	"outcastweapon" "{n}"
			}}
''')
    o+="\t\t"+old("weapon_icon")+"\n\n\t\t"+old("weapon_desc")+"\n\n"
    for name,x,w,text,desc,v in (("all",24,140,"ALL WEAPONS","Everything and the first Force powers","all"),("saber",172,140,"LIGHTSABER","Only the lightsaber and the first Force powers","1 only"),
        ("pistol",320,140,"PISTOL","Only the pistol. The lightsaber and the Force come later in the story","2 only"),("none",468,148,"AS IN OUTCAST","A stun baton and a pistol. The scripts of the story give and take the weapons","none")):
        o+=button("set_"+name,x,374,w,24,text,desc,f'uiScript\t"outcastweapon" "{v}"')
    o+=button("weaponsback",30,447,130,24,"BACK","Back to the choice of the story","close\t\tall ;\n\t\t\t\topen\t\tstoryMenu")
    o+=button("weaponsnext",480,447,130,24,"NEXT","Choose the difficulty and your character","close\t\tall ;\n\t\t\t\tsetcvar\t\tui_story outcast ;\n\t\t\t\topen\t\tnewgamefirstMenu")
    return o.replace("\r","")+"\t}\n"
def main_menu(weapons):
    """Our main menu and its pictures: the title from the web page and a shade behind the text."""
    sys.path.insert(0,ROOT+"/tools/ultra/comparison"); from title_image import title,YELLOW
    def png(im): f=io.BytesIO(); im.save(f,"PNG"); return f.getvalue()
    m=title(960); P=32; T=Image.new("L",(m.width+2*P,m.height+2*P)); T.paste(m,(P,P))
    glow=T.filter(ImageFilter.GaussianBlur(14)).point(lambda v:v*.45)
    im=Image.merge("RGBA",[Image.new("L",T.size,c) for c in YELLOW]+[Image.composite(T,glow,T)])
    W=300; H=round(W*(16/9)/(4/3)*T.height/T.width)   # menus are 640x480 stretched over the screen
    im=im.resize((1024,256),Image.LANCZOS)   # the game only reads PNGs whose sides are powers of two
    shade=Image.new("RGBA",(4,512)); shade.putdata([(0,4,6,round(255*max(.8*max(0,1-y/235)**.8,.86*max(0,(y-370)/141)**.7))) for y in range(512) for x in range(4)])
    s=open(os.path.dirname(os.path.abspath(__file__))+"/main.menu").read().replace("@TITLE@",f"{320-W//2} 24 {W} {H}")
    o=orig("main.menu"); head=o[o.index("{"):o.index("menuDef")].rstrip()
    if EMPTY: s=s[:s.index("\n\t\t// darkens the top")]+"\n\t}\n}\n"; head=re.sub(r"(?m)^(\s*cursor\s+).*$",r'\1"gfx/menus/ultra_none"',head)
    else: s=s.rstrip()[:-1]+story_menu(s)+outcast_weapons(weapons)+skilltree.MENU.strip()[1:-1]+"}\n"
    c,m=s.split("\tmenuDef\n",1)
    here=os.path.dirname(os.path.abspath(__file__)); more={"gfx/menus/ultra_start.jpg":open(here+"/start.jpg","rb").read()} if os.path.exists(here+"/start.jpg") else {}
    side=blue_theme.side(); more|={"gfx/menus/ultra_side_l.png":png(side),"gfx/menus/ultra_side_r.png":png(side.transpose(Image.FLIP_LEFT_RIGHT))}
    if "gfx/menus/ultra_start.jpg" in more: more["menu/splash.jpg"]=more["menu/art/unknownmap.jpg"]=splash(here+"/start.jpg",title,YELLOW)  # the second one is on screen for a moment before every map starts to load
    if EMPTY: more["gfx/menus/ultra_none.png"]=png(Image.new("RGBA",(8,8)))
    return more|{"ui/main.menu":(c+head+"\n\n\tmenuDef\n"+m).replace("\n","\r\n").encode("latin1"),"gfx/menus/ultra_title.png":png(im),"gfx/menus/ultra_shade.png":png(shade),
        "ui/ultra_flight.txt":open(here+"/flight.txt","rb").read()}
def kyle(read):
    """Kyle on the list of characters. The game wants skins and pictures for the head, torso and legs separately, he has them only as a whole."""
    d="models/players/kyle/"; r={d+"PlayerChoice.txt":b"// his clothes have no parts that take a colour\n"}
    def picture(im):
        im=im.convert("RGB"); w,h=im.size; s=112/max(w,h); im=im.resize((round(w*s),round(h*s)),Image.LANCZOS)
        mask=im.convert("L").point(lambda v:max(0,min(255,(v-10)*12))).filter(ImageFilter.MedianFilter(3))
        o=Image.new("RGB",(128,128),(51,51,51)); o.paste(im,((128-im.width)//2,(128-im.height)//2),mask); f=io.BytesIO(); o.save(f,"JPEG",quality=92); return f.getvalue()
    part=lambda surface:"head" if surface.startswith("head") else "lower" if re.match("hips|[rl]_leg",surface) else "torso"
    for n,skin,tex in (("a1","default",""),("b1","blue","_blue"),("c1","red","_red")):
        lines=[l.strip() for l in read(d+f"model_{skin}.skin").decode("latin1").splitlines() if "," in l]
        for p in ("head","torso","lower"):
            if p=="head" and n!="a1": continue   # the head is the same in all three
            r[d+f"{p}_{n}.skin"]="".join(l+"\r\n" for l in lines if part(l)==p).encode("latin1")
        for p,file,box in (("torso","kyle_torso",(0,0,.375,.92)),("lower","kyle_legs",(0,0,.62,.66))):
            im=Image.open(io.BytesIO(read(d+file+tex+".jpg"))); w,h=im.size; r[d+f"icon_{p}_{n}.jpg"]=picture(im.crop((int(w*box[0]),int(h*box[1]),int(w*box[2]),int(h*box[3]))))
    r[d+"icon_head_a1.jpg"]=read(d+"icon_default.jpg")
    # on the snowy maps the game dresses every character in these two. Without a picture they are not on the list
    r[d+"torso_g1.skin"]=r[d+"torso_a1.skin"]; r[d+"lower_e1.skin"]=r[d+"lower_a1.skin"]
    return r
def blue_menus():
    """The rest of the menus and their pictures, navy turned into light blue. Files come from the newest pack that has them, like in the game."""
    packs=[GAME_DIR+f"/base/assets{i}.pk3" for i in range(4)]+[GAME_DIR+"/jaenhanced/"+f for f in sorted(os.listdir(GAME_DIR+"/jaenhanced"),key=str.lower) if f.endswith(".pk3") and "ultra_menu" not in f]
    files={}
    for f in packs:
        z=zipfile.ZipFile(f)
        for n in z.namelist(): files[n.lower()]=(z,n)
    def read(n): z,m=files[n.lower()]; return z.read(m)
    r={}
    for t in ("ui/menus.txt","ui/ingame.txt","ui/tier1.txt","ui/tier2.txt","ui/tier3.txt"):
        for n in re.findall(r'loadMenu\s*\{\s*"([^"]+)"',read(t).decode("latin1")):
            k=os.path.basename(n)[:-5].lower()
            if k!="main" and k not in out: r["ui/"+k+".menu"]=blue_theme.add_letters(blue_theme.menu(read(n).decode("latin1"))).encode("latin1")
    # JA Enhanced leaves the colour sliders of the clothes out of the list for menus opened during the game
    s=read("ui/ingame.txt").decode("latin1")
    if "character_rgb.menu" not in s: r["ui/ingame.txt"]=re.sub(r'([ \t]*)(loadMenu\s*\{\s*"ui/ingamecharacter\.menu"[^}\n]*\})',r'\1\2\r\n\1loadMenu { "ui/character_rgb.menu" }',s,count=1).encode("latin1"); assert b"character_rgb" in r["ui/ingame.txt"]
    s=r.get("ui/ingame.txt",s.encode("latin1")).decode("latin1")
    r["ui/ingame.txt"]=re.sub(r'([ \t]*)(loadMenu\s*\{\s*"ui/ingamecharacter\.menu"[^}\n]*\})',r'\1\2\r\n\1loadMenu { "ui/ingameskilltree.menu" }\r\n\1loadMenu { "ui/datapadskills.menu" }',s,count=1).encode("latin1"); assert b"ingameskilltree" in r["ui/ingame.txt"]
    r|=skilltree.files(read)|skilltree.datapad(lambda k: r[k].decode("latin1"))
    # its EXIT opens the quit screen of the main menu, which is not there during the game
    k="ui/ingamecharacter.menu"; r[k]=re.sub(rb"(open\s+)quitMenu\b",rb"\1ingamequitMenu",r[k])
    for k in out: out[k]=blue_theme.menu(out[k])
    for k in blue_theme.BACK+blue_theme.OTHER:
        e=next(e for e in (".jpg",".tga",".png") if f"gfx/menus/{k}{e}" in files)
        im=blue_theme.picture(Image.open(io.BytesIO(read(f"gfx/menus/{k}{e}"))),k); f=io.BytesIO()
        im.save(f,"JPEG",quality=95,subsampling=0) if e==".jpg" else im.save(f,"TGA")
        r[f"gfx/menus/{k}{e}"]=f.getvalue()
    # BACK goes to the choice of the story
    k="ui/newgame_first.menu"; r[k],n=re.subn(rb"(open\s+)mainMenu\b",rb"\1storyMenu",r[k]); assert n==2
    # a new game goes: character, skill tree, lightsaber
    k="ui/character.menu"; r[k],n=re.subn(rb"open(\s+)saberMenu\b",rb'uiScript\1"skilltreenext"',r[k]); assert n==1
    k="ui/saber.menu"; r[k],n=re.subn(rb"open(\s+)characterMenu\b",rb'uiScript\1"skilltreeback"',r[k]); assert n==1
    # in Outcast the first lightsaber can be of any kind: 3 in saber_menu is a new game like 0, with the two hidden kinds shown
    k="ui/character.menu"; r[k],n=re.subn(rb"setcvar\s+saber_menu\s+0\b",b'uiScript "newgamesaber"',r[k]); assert n==1
    def kinds(m): return m[1]+{b'"0"':b'"0" "3"',b'"2"':b'"2" "3"'}.get(m[2],m[2])+m[3]
    k="ui/saber.menu"; r[k],n=re.subn(rb'(?i)(cvarTest\s+saber_menu\s+(?:show|hide)Cvar\s*\{\s*)([^}]*?)(\s*\})',kinds,r[k]); assert n==13,n
    k="ui/ingamewpnselect.menu"; r[k]=extra_weapons(r[k].decode("latin1")).encode("latin1")
    r|=kyle(read)
    # the gauges in the corners of the game
    r["ui/hud.menu"]=blue_theme.hud_menu(read("ui/hud.menu").decode("latin1")).encode("latin1")
    for k in blue_theme.HUD_BLUE+blue_theme.HUD_TINT:
        e=next(e for e in (".jpg",".tga",".png") if f"gfx/hud/{k}{e}" in files)
        im=blue_theme.hud(Image.open(io.BytesIO(read(f"gfx/hud/{k}{e}"))),k); f=io.BytesIO()
        im.convert("RGB").save(f,"JPEG",quality=95,subsampling=0) if e==".jpg" else im.save(f,"TGA"); r[f"gfx/hud/{k}{e}"]=f.getvalue()
    for n in ["menu/new/slider.tga","menu/new/sliderthumb.tga"]+[n for n in files if re.match(r"gfx/mp/(new_)?f_icon_lt_\w+\.tga$",n)]:
        f=io.BytesIO(); blue_theme.picture(Image.open(io.BytesIO(read(n))),n).save(f,"TGA"); r[n]=f.getvalue()
    for k,n in blue_theme.NEW_POWERS.items():
        f=io.BytesIO(); blue_theme.violet(Image.open(io.BytesIO(read(f"gfx/mp/{n}.tga")))).save(f,"TGA"); r[f"gfx/mp/{k}.tga"]=f.getvalue()
    for k,n in ("l","menu_side_text"),("r","menu_side_text_right"):
        f=io.BytesIO(); blue_theme.letters(Image.open(io.BytesIO(read(f"gfx/menus/{n}.tga"))),k=="r").save(f,"TGA"); r[f"gfx/menus/ultra_letters_{k}.tga"]=f.getvalue()
    r["shaders/ultra_menu.shader"]="".join(blue_theme.SHADER%(k,k) for k in "lr").encode()
    # the title above the tabs, 428x112 in a 640x480 menu stretched over a 16:9 screen
    sys.path.insert(0,ROOT+"/tools/ultra/comparison"); from title_image import title,YELLOW
    m=title(960); h=224; w=round(h*m.width/m.height*1024/256/((428/640*16)/(112/480*9))); T=Image.new("L",(1024,256)); T.paste(m.resize((w,h),Image.LANCZOS),((1024-w)//2,16))
    glow=T.filter(ImageFilter.GaussianBlur(7)).point(lambda v:v*.45); f=io.BytesIO()
    Image.merge("RGBA",[Image.new("L",T.size,c) for c in YELLOW]+[Image.composite(T,glow,T)]).save(f,"TGA"); r["gfx/menus/jediacademy.tga"]=f.getvalue()
    return r
p=B+("/test.pk3" if TEST else "/zZz_ultra_menu.pk3")
with zipfile.ZipFile(p,"w",zipfile.ZIP_DEFLATED) as z:
    if TEST: z.writestr('ui/menus.txt',orig('menus.txt').replace('loadMenu { "ui/main.menu"','loadMenu { "ui/setup.menu"',1))
    if not TEST:
        blue=blue_menus()
        for f,d in (main_menu(blue["ui/ingamewpnselect.menu"].decode("latin1"))|blue).items(): z.writestr(f,d)
    for f,s in out.items(): z.writestr(f"ui/{f}.menu",s.replace("\n","\r\n").encode("latin1")); open(f"{B}/{'t_' if TEST else ''}{f}.menu","w").write(s)
print(p)
