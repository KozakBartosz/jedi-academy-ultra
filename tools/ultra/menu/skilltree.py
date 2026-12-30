"""The screens of the skill tree for gen.py, a tab of the datapad and the one between missions, and the pictures that code/ui/ui_skilltree.cpp puts together.
The pictures are white, the game colours them. Only the background of the wheel has its own colours."""
import io,math,re
from PIL import Image,ImageDraw
SIZE=128; RING=50  # a ring fills 1/1.28 of its picture, like NODE_TEXTURE in ui_skilltree.cpp
HALF=360           # WHEEL_TEXTURE
BRANCHES=["#78c882","#d99a52","#d15260","#6aaad9","#c5e4f0","#a783d1"]  # clockwise from the top
MENU="""{
	menuDef
	{
		name		"ingameSkillTree"
		visible		0
		fullScreen	1
		rect		0 0 640 480
		focusColor	1 1 1 1

		onOpen { stopVoice ; uiScript "skilltreeopen" }
		onESC { uiScript "skilltreeesc" }

"""
TREE="""		itemDef
		{
			name		skilltree
			type		ITEM_TYPE_OWNERDRAW
			ownerdraw	257
			rect		0 34 640 382
			forecolor	1 1 1 1
			visible		1
		}
"""
MENU+="""		itemDef
		{
			name		background
			style		WINDOW_STYLE_SHADER
			rect		0 0 640 480
			background	"gfx/menus/forcemenu_back"
			forecolor	1 1 1 1
			visible		1
			decoration
		}
"""+TREE.replace("0 34 640 382","0 0 640 480")+"\t}\n}\n"

def white(draw,big=8):  # draws the shape big and makes it smaller, so the edges are smooth
    m=Image.new("L",(SIZE*big,)*2); draw(ImageDraw.Draw(m),SIZE*big/2,big)
    a=m.resize((SIZE,SIZE),Image.LANCZOS); w=Image.new("L",a.size,255); return Image.merge("RGBA",(w,w,w,a))
def circle(d,c,r,**k): d.ellipse((c-r,c-r,c+r,c+r),**k)
def ring(start=0,end=360,width=7.5):
    def draw(d,c,s): r=(RING+width/2)*s; d.arc((c-r,c-r,c+r,c+r),start,end,fill=255,width=round(width*s))
    return white(draw)
def cross(d,c,s):
    a=RING*.74*s
    for y in (-a,a): d.line((c-a,c+y,c+a,c-y),fill=255,width=round(8*s))

def disc():
    n=1024; big=3; c=n*big/2; u=c/HALF; m=Image.new("RGBA",(n*big,)*2,(82,141,158,0)); d=ImageDraw.Draw(m)
    def box(r): return (c-r*u,c-r*u,c+r*u,c+r*u)
    d.ellipse(box(352),fill="#061a22"); d.pieslice(box(352),0,60,fill="#1e1626")
    for r in (186,250,316): d.arc(box(r),0,360,fill="#0f2b35",width=round(1.5*u))
    for a in range(0,360,60):
        x,y=math.cos(math.radians(a)),math.sin(math.radians(a)); d.line((c+x*74*u,c+y*74*u,c+x*352*u,c+y*352*u),fill="#3a7282",width=round(2*u))
    d.arc(box(354),0,360,fill="#528d9e",width=round(4*u))
    d.ellipse(box(76),fill="#528d9e"); d.ellipse(box(72.5),fill="#071d25")
    for i,k in enumerate(BRANCHES): d.arc(box(76.5),i*60-90-24.3,i*60-90+24.3,fill=k,width=round(5*u))
    return m.resize((n,n),Image.LANCZOS)

# The datapad has a row of five tabs, 120 wide. Ours is put before the last one: name, text, description, menu
TABS=[("mission","@MENUS_DP_MISSION","@MENUS_AN_OVERVIEW_OF_MISSION","datapadMissionMenu"),("weapons","@MENUS_WEAPONS","@MENUS_VIEW_CURRENTLY_OWNED","datapadWeaponsMenu"),
("force","@MENUS_DP_FORCE","@MENUS_VIEW_CURRENT_FORCE_POWERS","datapadForcePowersMenu"),("moves","@MENUS_MOVES","@MENUS_MOVES_DESC","datapadMovesMenu"),
("skills",'"SKILLS"','"Spend your points on new skills"',"datapadSkillsMenu"),("exit","@MENUS_RESUME","@MENUS_RETURN_TO_GAME",None)]
def tabs(lit):
    r=""
    for i,(name,text,desc,menu) in enumerate(TABS):
        x=20+i*100; go=f"close all ; open {menu}" if menu else "uiScript closedatapad"
        r+=f"""
		itemDef
		{{
			name			{name}
			group			none
			style			WINDOW_STYLE_EMPTY
			type			ITEM_TYPE_BUTTON
			rect			{x} 420 100 25
			text			{text}
			descText		{desc}
			font			2
			textscale		1
			textalignx		50
			textalign		ITEM_ALIGN_CENTER
			forecolor		{"1 1 1 1" if menu==lit else "1 .84 .04 1"}
			visible			1
"""
        if name=="skills": r+='\t\t\tcvarTest\t\tg_skillTree\n\t\t\thideCvar\t\t{ "0" }\n'
        if menu==lit: r+="\t\t\tdecoration\n"
        else: r+=f"""			mouseEnter {{ show button_glow ; setitemrect button_glow {x-10} 419 120 30 }}
			mouseExit {{ hide button_glow }}
			action {{ play "sound/interface/button1.wav" ; {go} }}
"""
        r+="\t\t}\n"
    return r
def item(name): return re.compile(r"[ \t]*itemDef\s*\{\s*name\s+"+name+r"\s(?:[^{}]|\{[^{}]*\})*\}[^\n]*\n")
def datapad(read):
    """The four screens of the datapad with the SKILLS tab, and our own one. read(name) gives the text of a menu file."""
    r={}
    for f in ("datapadmission","datapadweapons","datapadforcepowers","datapadmoves"):
        s=read(f"ui/{f}.menu").replace("\r",""); menu=re.search(r'name\s+"(\w+)"',s)[1]
        for name,*_ in TABS:  # the weapons screen has another item with the name of its tab, so the place counts too
            if name!="skills":
                m=[m for m in item(name).finditer(s) if "420 120 25" in m[0]]; assert len(m)==1,(f,name,len(m)); s=s[:m[0].start()]+s[m[0].end():]
        def row(lit): return s[:glow]+tabs(lit)+"\n"+s[glow:]
        glow=item("button_glow").search(s).start(); r[f"ui/{f}.menu"]=row(menu)
        if f=="datapadmission":
            t,n=item("mission2").subn(lambda m:TREE,row("datapadSkillsMenu")); assert n==1
            r["ui/datapadskills.menu"]=t.replace(f'"{menu}"','"datapadSkillsMenu"\n		onOpen { uiScript "skilltreeopen" }',1).replace('"gfx/menus/datapad"','"gfx/menus/datapad2"')  # one large frame, like behind the moves
    return {k:v.replace("\n","\r\n").encode("latin1") for k,v in r.items()}
def files(read):
    third=[(-90+i*120+9,-90+(i+1)*120-9) for i in range(3)]
    dot=white(lambda d,c,s: circle(d,c,SIZE*.42*s,fill=255)).resize((16,16),Image.LANCZOS)
    pictures={"disc":disc(),"node":white(lambda d,c,s: circle(d,c,RING*s,fill=255)),"ring":ring(),"halo":ring(width=4),"cross":white(cross),"dot":dot}
    pictures|={f"seg{i+1}":ring(*a) for i,a in enumerate(third)}
    pictures["dash"]=Image.open(io.BytesIO(read("gfx/mp/f_icon_ragerec.tga")))  # under its own name the game makes it flash
    r={"ui/ingameskilltree.menu":MENU.replace("\n","\r\n").encode()}
    for k,m in pictures.items():
        f=io.BytesIO(); m.save(f,"TGA"); r[f"gfx/menus/skilltree_{k}.tga"]=f.getvalue()
    return r
