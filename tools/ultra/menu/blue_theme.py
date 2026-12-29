"""Turns the navy menus of the game into the light blue of the in-game screens: one palette for the pictures and for the colors in .menu files."""
import re
import numpy as np
from PIL import Image,ImageDraw,ImageFilter
# brightness of the navy -> new color, from the background through the frames to the text
RAMP=[(0,(0,0,0)),(.1,(2,15,19)),(.2,(5,34,41)),(.4,(14,76,88)),(.6,(32,126,142)),(.8,(70,190,206)),(1,(130,236,248))]
# in-game screens (Force powers, weapons, datapad, missions) are made of nothing but frames, so they get a darker version
DARK=[(0,(0,0,0)),(.1,(1,7,9)),(.2,(3,17,21)),(.4,(6,31,37)),(.6,(11,50,58)),(.8,(18,72,82)),(1,(44,122,136))]
YELLOW="1 .84 .04"  # like on the main menu
BACK="charmenu charmenu_bottom datapad datapad2 forcemenu_back load_back mission_back mission_bottom_left sabermenu_back weaponmenu_back".split()
OTHER="""main_centerblue dp_arrow_l dp_arrow_lon dp_arrow_r dp_arrow_ron hex_pattern_0 hex_pattern_1 hex_pattern_1_gold hex_pattern_2
hex_pattern_2_gold hex_pattern_3 hex_pattern_3_gold main_background main_centerwindow main_leftwindow main_rightwindow main_ring menu_blendbox
menu_blendbox_extended menu_box_dark menu_boxes_left menu_boxes_right menu_buttonback menu_buttonback2 menu_rotate_ring_b menu_side_text
menu_side_text_b menu_side_text_right mission_bottomleft_galax1 mission_galaxy mission_bottomleft_galax2 mission_bottomleft_grid
sabermenu_box sabermenu_box_bottom sabermenu_box_middle sabermenu_box_top sabermenu_stylebox_left sabermenu_stylebox_right scanlines
scrollbar scrollbar_arrow_dwn_a scrollbar_arrow_left scrollbar_arrow_right scrollbar_arrow_up_a scrollbar_thumb star_field star_field_zoom static static2""".split()
def colors(c,ramp=RAMP):
    """c: (..., 3) from 0 to 1. Turns navy and purple into light blue and leaves the rest (red, yellow, gray, white) alone."""
    c=np.asarray(c,float); v=c.max(-1); s=np.where(v>0,(v-c.min(-1))/np.maximum(v,1e-6),0)
    r,g,b=c[...,0],c[...,1],c[...,2]
    blue=np.where((b>=r)&(b>=g),np.clip((b-g)/np.maximum(v,1e-6)*4,0,1)*np.clip((b-r)/np.maximum(v,1e-6)*4,0,1),0)
    new=np.stack([np.interp(v,[k for k,_ in ramp],[x[i]/255 for _,x in ramp]) for i in range(3)],-1)
    k=np.clip(s*(3 if ramp is DARK else 1.8),0,1)[...,None]; new=new*k+v[...,None]*(1-k)  # pale colors stay pale
    return c+(new-c)*blue[...,None]
def picture(im,name):
    alpha=im.getchannel("A") if im.mode=="RGBA" else None
    a=np.asarray(im.convert("RGB"))/255.; o=colors(a,DARK if name in BACK or name.startswith("star_field") else RAMP)
    if name=="forcemenu_back": o*=np.where(a[...,0]>a[...,1]*2+.05,.6,1)[...,None]  # the red dark side area
    if name=="scanlines": alpha=alpha.point(lambda v:v*.35)  # they brightened the whole background
    out=Image.fromarray((np.clip(o,0,1)*255+.5).astype(np.uint8))
    if alpha: out.putalpha(alpha)
    return out
# powers of JA Enhanced without an icon: the icon of another power in violet, so it is clear that they are new
NEW_POWERS=dict(f_icon_lt_blinding="f_icon_sight",f_icon_dk_deadlysight="f_icon_dk_forceother",f_icon_lt_invulnerability="f_icon_saber_defend")
def violet(im):
    im=im.convert("RGBA"); c=np.asarray(im.convert("RGB"))/255.; v=c.max(-1); s=np.where(v>0,(v-c.min(-1))/np.maximum(v,1e-6),0)[...,None]
    c=v[...,None]*(1-np.clip(s*1.1,0,1)*(1-np.array((.72,.25,1))))
    out=Image.fromarray((np.clip(c,0,1)*255+.5).astype(np.uint8)); out.putalpha(im.getchannel("A")); return out
# gauges in the game: dial like the menus, health red, armor green, Force light blue, ammo yellow like the text
DIAL=[(0,(0,0,0)),(.2,(1,12,15)),(.45,(2,28,34)),(.7,(9,60,70)),(1,(60,184,202))]
TINT=dict(health=(1,.27,.22),armor=(.36,.92,.52),ammo=(1,.84,.04),force=(.36,.88,1),turbo=(.36,.88,1))
HUD_BLUE="hudleft force_swirl force_swirl2 saber_fast vehicle_grid vehicle_grid2 background_f mp_levelload gear".split()
HUD_TINT=[f"{k}_tic_{i}" for k in("health","armor","ammo","force") for i in range(1,5)]+[f"vehicle_{k}_tick" for k in("health","armor","ammo","turbo")]
def hud(im,name):
    if name in HUD_BLUE and name!="hudleft": return picture(im,name)
    a=np.asarray(im.convert("RGBA"))/255.; c=a[...,:3]
    if name=="hudleft": c=colors(c,DIAL)
    else:
        t=np.array(next(v for k,v in TINT.items() if k in name)); v=c.max(-1); s=np.where(v>0,(v-c.min(-1))/np.maximum(v,1e-6),0)
        v=np.clip(v*1.05,0,1)[...,None]; s=np.clip(s*1.35,0,1)[...,None]; c=v*(t*s+(1-s))
    return Image.fromarray((np.dstack([np.clip(c,0,1),a[...,3]])*255+.5).astype(np.uint8),"RGBA")
def hud_menu(s):
    for old,k in ("0.0 .613 .097","armor"),(".835 .015 .015","health"),(".359 .524 .722","force"),("1.0 .658 .062","ammo"):
        assert old in s; s=s.replace(old," ".join("%.3g"%x for x in TINT[k]))
    return menu(s)
def letters(im,right=False):
    """The lettering from the sides of the settings on a transparent background, fading out towards the middle of the screen."""
    w,h=im.size; x=np.linspace(0,160,w); x=x[::-1] if right else x
    a=np.asarray(im.getchannel("A"))/255.*np.clip((80-x)/38,0,1)
    v=np.asarray(im.convert("RGB"),float).max(-1); a=a*np.clip(v/np.percentile(v[a>.5],90),0,1)  # the insides of the letters are black
    out=Image.new("RGB",im.size,(74,178,196)); out.putalpha(Image.fromarray((a*255).astype(np.uint8))); return out
def side():
    """The left side of the main menu, 100x480 in menu units: a shade and a thin frame."""
    W,H=200,720; Z=4; L=Image.new("L",(W*Z,H*Z)); d=ImageDraw.Draw(L)
    def line(p,w,v): d.line([(x*Z,y*Z) for x,y in p],fill=v,width=round(w*Z),joint="curve")
    line([(0,22),(118,22),(164,112),(164,608),(118,698),(0,698)],3,255)
    line([(148,40),(178,98),(178,250)],2,150); line([(148,680),(178,622),(178,470)],2,150)
    L=L.resize((256,1024),Image.LANCZOS); g=np.asarray(L.filter(ImageFilter.GaussianBlur(5)))/255.; l=np.asarray(L)/255.
    y,x=np.mgrid[0:1024,0:256]; x=x/255*100
    line_a=np.clip(l*.62+g*.6,0,1); shade=.72*np.clip((98-x)/60,0,1)**1.2
    a=line_a+shade*(1-line_a); c=(line_a[...,None]*np.array([62,168,186])+(shade*(1-line_a))[...,None]*np.array([2,14,18]))/np.maximum(a,1e-4)[...,None]
    return Image.fromarray(np.dstack([np.clip(c,0,255),a*255]).astype(np.uint8),"RGBA")
SHADER="""gfx/menus/ultra_text_%s
{
	nopicmip
	{
		map gfx/menus/ultra_letters_%s
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
		tcMod scroll 0 0.025
	}
}
"""
def item(name,rect,back,alpha=1):
    return f"""

		itemDef
		{{
			name			{name}
			group			none
			style			WINDOW_STYLE_SHADER
			rect			{rect}
			background		"gfx/menus/{back}"
			forecolor		1 1 1 {alpha}
			visible			1
			decoration
		}}
"""
def add_letters(s):
    """The lettering on both sides, right above the full background of the in-game screens."""
    m=re.search(r'(?i)itemDef\s*\{[^{}]*?background\s+"gfx/menus/('+"|".join(BACK)+r')"[^{}]*\}',s)
    if not m or not re.search(r"rect\s+0 0 640 480",m[0]) or m[1].lower()=="load_back": return s
    if "briefing_background" in s: return s  # the panels of the mission screens reach the edges and the letters would cross them
    return s[:m.end()]+item("ultra_text_l","20 0 160 480","ultra_text_l",.3)+item("ultra_text_r","460 0 160 480","ultra_text_r",.3)+s[m.end():]
N=r"(\d*\.?\d+)"
def menu(s):
    # mission briefing and colour slider boxes: dark, with a border like the screen frames, otherwise they outshine everything around
    s=re.sub(r"(?s)(name\s+briefing_background\s.*?backcolor\s+)[\d. ]+(.*?bordercolor\s+)[\d. ]+",r"\g<1>.008 .05 .062 .88\g<2>.125 .49 .56 1",s)
    s=re.sub(r"(?s)(name\s+\w*rgb\w*box\s.*?backcolor\s+)[\d. ]+(.*?border\s+)0(.*?bordercolor\s+)[\d. ]+",r"\g<1>.008 .05 .062 .94\g<2>1\g<3>.125 .49 .56 1",s)
    def f(m):
        c=[float(m[i]) for i in(3,5,7)]
        if c==[1,.682,0]: return m[1]+m[2]+YELLOW
        n=colors(c)
        return m[0] if np.allclose(n,c,atol=.004) else m[1]+m[2]+" ".join("%.3g"%x for x in n)
    return re.sub(r"(?i)\b(\w*color)([ \t]+)"+N+r"([ \t]+)"+N+r"([ \t]+)"+N+r"(?![\d.])",f,s)
