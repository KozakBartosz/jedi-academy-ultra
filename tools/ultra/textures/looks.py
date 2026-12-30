"""What each Jedi Outcast texture is made of: how smooth, how deep, how metallic. Used by outcast.py. The relief comes from shapes.py or from a model.

The models of pbr.py see only a picture. They cannot tell a polished floor from a plaster wall,
so everything came out equally matt, and without a height there is no parallax.
"""
import io,re
import numpy as np
from PIL import Image,ImageFilter
import pbr,shapes
from pbr import resize,run,scaled

# The first match on "folder/name" counts.
# rough: average roughness. Reflections are full below 0.12 and gone above 0.40, see Mirror() in ssr.glsl.
# depth: 1 = the deepest point lies 0.05 of a tile below the surface, that is 6 units on a usual wall, times r_parallaxDepth.
# metal: stays below 0.5, more turned black under the lamps of Outcast.
# The shadows painted in the colors stay. Without them the walls of Bespin looked flat from a distance, because the lights there are soft.
# Pipes and panels tore apart when seen from the side: the handmade materials are half as deep, and a model puts the edges a little off.
FLATTER=dict(metal=.35,stone=.6,drawn=.8)               # makes the parallax weaker. metal, stone: below and above SMOOTH, relief from a model. drawn: from shapes.py
def look(rough,depth,metal=0): return dict(rough=rough,depth=depth,metal=metal)
SMOOTH=.5                                               # below this roughness the fine grain of the normal map goes away
LOOKS=[(re.compile(k),v) for k,v in (
    # flat things: pictures, fabric, liquids
    (r"symbol|display|elevatortext|door_text|path_(red|green|blue)|/book|/cup|wine|^colors/|coolant|fishtank",look(.35,0)),
    (r"carpet|chair|seat|bench",look(.9,0)),
    (r"switch|control|comp_panel|panel_0|button|botton|keyport|frame[12]|elcon|lock0|sconce|speaker|fuelpump|droidport|elevatorcall|elevatorup|shieldon|generatorpanel|mousepanel|lift_o|caution|strobe|alarm",look(.28,.15,.1)),
    # Kejim: painted steel that somebody mops every day
    (r"^kejim/newfloor_kej",look(.15,.12,.2)),
    (r"^kejim/(floorsquare|wallpanel07)",look(.18,.2,.15)),
    (r"^kejim/(blastdoor|.*blastdoor|droiddoor|prisondoor|coruscantdoor)",look(.24,.75,.25)),
    (r"^kejim/freezer|^kejim/frost",look(.26,.35,.05)),
    (r"^kejim/(labwell|kej_wall|compwall)",look(.25,.7,.2)),
    (r"^kejim/(pipe|strut|kej_pipe|refcolumn)",look(.3,.6,.25)),
    (r"^kejim/basepanel",look(.28,.9,.2)),
    (r"^kejim/",look(.28,.55,.2)),
    # Bespin: enamel floors, smooth plaster with deep recesses, satin metal outside
    (r"^bespin/(floor|u_floor|n_floor|plating_b|cortosis|basic)",look(.12,.12,.05)),
    (r"^bespin/(wall_holes|ceiling01|wall_orn2|wall_panel)",look(.32,.7)),
    (r"^bespin/pillar",look(.32,.22,.05)),
    (r"^bespin/(wall_new|wall2|wall7|wall12|pipesnwall|wall$|wall9|rib_wall)",look(.32,.7,.05)),
    (r"^bespin/n_",look(.22,.6,.25)),
    (r"^bespin/.*door",look(.22,.6,.2)),
    (r"^bespin/u_(metal|shaft|pipe|trim|elpad)",look(.2,.5,.3)),
    (r"^bespin/",look(.27,.6,.2)),
    # other Imperial bases and ships
    (r"^(impdetention|doomgiver|cairn|impgarrison|hoth)/.*(floor|walkway|^doomgiver/new|/new\d)|^impdetention/metal2|^doomgiver/new|^cairn/(basicwall|c_conbelt|beam2)",look(.18,.25,.2)),
    (r"^(impdetention|doomgiver|cairn|impgarrison)/.*door",look(.24,.6,.25)),
    (r"grate|ribs",look(.32,.8,.25)),
    (r"^cairn/(large_outside|outsidewall|outerhull|c_outskin)",look(.36,.7,.25)),
    (r"^(impdetention|doomgiver|cairn|impgarrison)/",look(.28,.6,.25)),
    # mine: worn metal, concrete, rust, rock
    (r"^(imp_mine|tests)/rock|^yavin/(s_rock[23]|rock[23])$",look(.85,.13)),    # WIDE in outcast.py: one picture covers 500 to 1400 units, more depth tears at the edges
    (r"^imp_mine/(newfloor|trim_floor|floortrack|basefloor|elevatorfloor|landingpad|siding1)",look(.26,.3,.2)),
    (r"^imp_mine/.*rust",look(.55,.4,.15)),
    (r"^imp_mine/.*door",look(.3,.6,.25)),
    (r"^imp_mine/(wall|panel|hallwall|circuitwall|vator)",look(.36,.6,.15)),
    (r"^imp_mine/",look(.4,.55,.25)),
    # Nar Shaddaa: greasy, and wet outside
    (r"^nar_streets/(walkway|panel$)|^narshaddaa/.*(walkway|deck)",look(.22,.35,.15)),
    (r"^nar_streets/stucwall",look(.75,.5)),
    (r"^nar_streets/|^narshaddaa/",look(.36,.6,.15)),
    (r"^nar_hideout/(floor|basic|tile|marble|catwalk|ledge)",look(.29,.35,.1)),
    (r"^nar_hideout/.*frost",look(.3,.4)),
    (r"^nar_hideout/(door|crate|con_|bin|pipe|plating)",look(.36,.6,.25)),
    (r"^nar_hideout/",look(.42,.6,.15)),
    # Yavin: rock and old stone, polished only where people walk
    (r"^yavin/(met_floor|warroom_floor|hangar_wall)",look(.24,.25,.1)),
    (r"^yavin/(met_|door_met|bar$)",look(.3,.6,.3)),
    (r"^yavin/(goldblock|darkrock_gold)",look(.34,.6,.3)),
    (r"^yavin/v_stone_floor|^yavin/stone_tile",look(.45,.6)),
    (r"^yavin/(rope|dirt|yeles)",look(.85,.3)),
    (r"^yavin/.*rock",look(.88,1)),
    (r"^yavin/",look(.68,.9)),
    (r"^map_objects/",look(.35,.25,.1)),
)]
def of(b):
    name="/".join(b.split("/")[1:])
    return b.startswith("textures/") and next((v for k,v in LOOKS if k.search(name)),None) or None

def blur(x,k):
    """mean of a square with the side 2k+1, wraps around, so the texture still tiles"""
    for axis in (0,1):
        c=np.cumsum(np.concatenate([x.take(range(-k-1,0),axis),x,x.take(range(k),axis)],axis,dtype=np.float64),axis)
        n=x.shape[axis]; x=(c.take(range(2*k+1,2*k+1+n),axis)-c.take(range(n),axis))/(2*k+1)
    return x
def follow(x,guide,k,tolerance):
    """guided filter: smooths x, but its edges move to the edges of the guide"""
    x,guide=x.astype(np.float64),guide.astype(np.float64); mx,mg=blur(x,k),blur(guide,k)
    a=(blur(x*guide,k)-mx*mg)/(blur(guide*guide,k)-mg*mg+tolerance); return blur(a,k)*guide+blur(mx-a*mg,k)
def height(b,im):
    """0..1, 1 = the surface, and how much relief the picture has at all"""
    big=run("h",scaled(im,max(1,round(max(im.size)/256))))[...,0]          # shapes: from the size of the original
    small=run("h",scaled(im,max(1,round(max(im.size)/512))).filter(ImageFilter.GaussianBlur(1.2)))[...,0]
    h=.65*resize(big-big.mean(),im.size)+.35*resize(small-small.mean(),im.size)
    # the models leave wavy edges, and parallax makes them jagged
    k=max(2,max(im.size)//170); h=follow(h,np.asarray(im.convert("L"),np.float32)/255,k,.0015)
    lo,top=np.percentile(h,(1,60 if of(b)["rough"]<SMOOTH else 85))     # everything near the top is flat, or metal walls would swim
    return np.clip((h-lo)/max(top-lo,1e-4),0,1).astype(np.float32),float(np.clip((top-lo-.02)/.18,0,1))
def polished(n):
    """The normal map without the grain: enamel and sheet metal looked like hammered brass. The edges of the panels get stronger."""
    xy=(n[...,:2]*2-1)/np.maximum(n[...,2:]*2-1,.2); slope=(xy**2).sum(2); slope=blur(slope,max(1,n.shape[0]//500))
    xy=xy*(1.35*slope/(slope+.012))[...,None]
    out=np.dstack([xy,np.ones(xy.shape[:2])]); out/=np.linalg.norm(out,axis=2,keepdims=True); return (out*.5+.5).astype(np.float32)
def carved(h,n,ao,size,depth):
    """normals and corner shadows for a relief from shapes.py. A shallow one gets gentle edges, steep ones turn black where the light comes from the side.
    The normals of the models keep only the scratches: they saw slopes in the painted shadows."""
    h=blur(blur(h,2),2); gy,gx=[(np.roll(h,-1,a)-np.roll(h,1,a))/2*60 for a in (0,1)]       # a small bevel
    steep=np.hypot(gx,gy); k=np.minimum(1,1.1*depth/np.maximum(steep,1e-6)); edge=np.clip(steep*2,0,1)
    fine=(n[...,:2]*2-1)/np.maximum(n[...,2:]*2-1,.2); fine=np.dstack([resize(fine[...,c],(h.shape[1],h.shape[0])) for c in (0,1)])
    xy=np.dstack([-gx*k,-gy*k])+fine*(.4*(1-edge))[...,None]
    out=np.dstack([xy,np.ones_like(h)]); out/=np.linalg.norm(out,axis=2,keepdims=True)
    corner=np.clip(sum(blur(h,r)-h for r in (12,30)),0,1)   # low places next to high ones get less light
    return np.dstack([resize(c,size) for c in np.moveaxis((out*.5+.5),2,0)]),resize(1-.55*corner,(ao.shape[1],ao.shape[0]))
def maps(b,im,made,normal=None,rmo=None):
    """normal with the height in the alpha channel (3 channels when flat), rmo. made: from pbr.make. normal, rmo: handmade ones"""
    v=of(b); n,own=made
    if normal is not None: n=normal
    elif v["rough"]<SMOOTH: n=polished(n)
    size=(n.shape[1],n.shape[0]); h,relief=height(b,im); m=own if rmo is None else rmo
    drawn=shapes.draw("/".join(b.split("/")[1:]),im,resize(h,(1024,1024)))
    if drawn is not None: h,relief=drawn,1; n,ao=carved(h,n,m[...,2],size,v["depth"]); m=np.dstack([m[...,:2],ao])
    deep=resize(1-h,(m.shape[1],m.shape[0]))*relief
    r=m[...,0]; r=v["rough"]+np.clip((r-r.mean())*(.9 if rmo is None else .7),-.12,.25)
    r=np.clip(r+.12*deep,.08,1)                         # dirt stays in the recesses, nobody polishes them
    metal=np.full_like(r,v["metal"]) if rmo is None else np.minimum(m[...,1]*.35,.35)
    rmo=np.dstack([r,metal,m[...,2]*(1-.35*v["depth"]*deep*(drawn is None))])
    depth=v["depth"]*relief*FLATTER["drawn" if drawn is not None else "metal" if v["rough"]<SMOOTH else "stone"]
    return (n if depth<.04 else np.dstack([n,1-(1-resize(h,size))*depth])),rmo
def png(a):
    b=io.BytesIO(); Image.fromarray((np.clip(a,0,1)*255+.5).astype("uint8")).save(b,"PNG",compress_level=6); return b.getvalue()
