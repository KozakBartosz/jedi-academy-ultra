"""The relief of the Outcast textures that everybody sees, described by hand. Used by looks.py.

A model takes a painted shadow for depth: a square recess became a slope in its corner. Here a recess has a flat floor.
How to read a picture: the light comes from the top left. A recess is dark inside, along its left and top edge.
A block that sticks out is dark outside, along its right and bottom edge.

Coordinates are percent of the picture, x to the right and y down. The last number is the level: 0 = the deepest floor, 1 = the highest top.
Later shapes cover earlier ones. A disc that leaves the picture comes back on the other side.
"""
import numpy as np
from PIL import Image

def rect(x0,y0,x1,y1,level): return "rect",[x0,y0,x1,y1],level,None
def disc(x,y,r,level,clip=None): return "disc",[x,y,r],level,clip      # clip: only the part inside this rectangle
def poly(level,*points): return "poly",list(points),level,None
def line(level,width,*points): return "line",list(points),level,width  # a groove or a flat bar
def tube(level,width,*points): return "tube",list(points),level,width  # a half round bar, level = its top
def arc(x,y,r0,r1,a0,a1,level): return "arc",[x,y,r0,r1,a0,a1],level,None      # degrees, clockwise from the right
def auto(x0,y0,x1,y1,low,high): return "auto",[x0,y0,x1,y1],low,high   # fine ribs: the height comes from the model
def ring(x,y,r1,r0,channel,inside): return [disc(x,y,r1,channel),disc(x,y,r0,inside)]
FLOOR=.1
SHAPES={
"bespin/wall_holes_c":(.7,[
    line(.35,1.3,(15,-1),(15,28),(5,48.3),(5,101)),line(.35,1.3,(84,-1),(84,28),(94.4,48.5),(94.4,101)),
    line(.45,.5,(62.3,32.3),(83,32.3)),line(.45,.6,(6,71.4),(38,71.4)),line(.45,.6,(6,98.1),(93.5,98.1)),
    disc(23.7,39,9.9,FLOOR),disc(77.6,71.5,10,FLOOR),
    rect(35.3,27.5,62.3,54.5,FLOOR),disc(50.8,40.5,6.8,.7),rect(35.3,37.8,45.5,43.5,.7),
    rect(38.2,58,64.8,84.6,FLOOR),disc(49.5,70.8,6.9,.7),rect(55,68.2,64.8,74,.7),
    rect(45.7,3.9,55,20.4,1),rect(47.7,80.6,57.1,97.6,1),rect(6,87,37.4,91.8,1),rect(64.6,49.3,93.3,54,.95)]),
"bespin/wall_holes":(.7,[
    line(.45,.5,(25.5,69),(25.5,4),(43.6,4)),line(.45,.5,(25.5,54.8),(43.6,54.8)),line(.45,.5,(43.7,2),(43.7,97.5)),
    arc(24,21.2,17,21.6,119,253,1),
    disc(25.4,20.2,15.3,FLOOR,(0,0,25.4,100)),disc(25.4,53.6,15.2,FLOOR,(0,0,25.4,100)),
    disc(34.5,10.7,3.6,.3),poly(FLOOR,(25.4,20.6),(29,20.6),(33.3,16.3),(38.6,16.3),(38.6,35.5),(25.4,35.5)),
    rect(25.4,35.5,38.6,39,.85),disc(38.6,45.2,6.1,.25,(0,0,38.6,100)),
    disc(36.1,59.7,4.5,.2,(0,57.5,100,100)),disc(34.2,76,5,.2),
    rect(45.5,2,48.6,97.5,.95),rect(48.6,2,65,97.5,0),
    line(.45,.5,(88.2,60),(88.2,96.2),(65,96.2)),
    poly(.9,(85.2,2),(88,2),(88,37.3),(73,37.3),(73,10.9),(85.2,10.9)),
    rect(74,26.1,85.7,35.3,.2),disc(72.3,30.6,4.5,.2,(0,0,72.3,100)),
    disc(75.6,53.6,5.3,.2),
    rect(84.1,41.1,92.2,48.2,1),rect(83.7,52,94.3,60.4,1),rect(69.4,64.6,82.9,77.4,1),rect(69.4,80,82.9,92.4,1),
    line(.4,.5,(-1,2),(101,2)),line(.4,.5,(-1,97.6),(101,97.6))]),
"bespin/wall_holes_b":(.7,[
    rect(-1,0,4,100,.9),line(.2,.9,(4.1,0),(4.1,100)),rect(11,0,13.2,100,.1),
    rect(87.2,0,88.5,100,.9),line(.2,.9,(91,0),(91,100)),rect(97.6,0,100,100,.1),
    rect(0,-2.4,100,2.2,1),line(.2,.5,(-1,2.4),(101,2.4)),line(.4,.4,(-1,97.4),(101,97.4))]),
"bespin/ceiling01":(1,
    ring(50,50,25.8,22.7,.1,.8)+[s for x in (14,86.5) for y in (31,69.7) for s in ring(x,y,10.5,8.7,.1,.8)]+
    [s for x in (23.7,76.3) for y in (0,) for s in ring(x,y,20.2,17,.1,.8)]),
"bespin/wall_orn2":(.6,[
    auto(0,0,100,5.6,.2,.6),auto(0,94.4,100,100,.2,.6),rect(0,5.6,100,6.8,.1),rect(0,93.3,100,94.4,.1),
    rect(0,46,100,50.4,1)]+[rect(x,47.3,x+8.8,49.5,.3) for x in (2.6,47.2,88.8)]),
"bespin/pillar":(.25,[
    poly(.4,(0,0),(100,0),(100,18.8),(75.2,31),(75.2,81.2),(24.8,81.2),(24.8,31),(0,18.8)),
    tube(.95,2.4,(6.5,18.8),(32.5,30.8)),tube(.95,2.4,(93.5,18.8),(67,30.8)),tube(.8,1.2,(32,78.9),(67.5,78.9)),
    tube(1,4.6,(6.2,0),(6.2,18.5)),tube(1,4.6,(94.2,0),(94.2,18.5)),tube(1,4.6,(32,31),(32,79)),tube(1,4.6,(67.3,31),(67.3,79)),
    tube(1,4.6,(37.2,1),(37.2,22.8)),tube(1,4.6,(50,1),(50,27.6)),tube(1,4.6,(62.8,1),(62.8,22.8))]),
"bespin/rib_wall":(.7,[f for x in (6.4,16.5,25.8,35.4,44.8,53.9,63.6,73.7,83,92.4) for f in (line(FLOOR,5.4,(x,4.6),(x,93.4)),tube(.95,4,(x,4.6),(x,93.4)))]),
"bespin/wall_panel":(.8,[
    line(.4,.7,(-1,5.5),(101,5.5)),line(.4,.5,(99.6,5.5),(99.6,66)),
    poly(1,(0,65.5),(100,65.5),(100,75),(97.5,89),(2.5,89),(0,75)),poly(0,(.7,66.5),(99,66.5),(99,75),(96.8,86.2),(3.2,86.2),(.7,75))]+
    [rect(*s,.2) for s in ((78.4,10.6,86,12.2),(88.6,10.6,95.5,12.2),(1,63.6,4,65.2),(47.7,63.6,51,65.2),(95.3,63.6,98.3,65.2))]),
"bespin/door01":(.95,[
    poly(.8,(7.3,6),(12,1.5),(98.5,1.5),(98.5,92),(15,92),(7.3,87)),poly(.65,(13.7,8),(18,4.8),(89,4.8),(94,9),(94,84),(87,87.8),(19,87.8),(13.7,84)),
    poly(.5,(16,10),(20,6.3),(86,6.3),(91.5,10),(91.5,82),(85,85.8),(21,85.8),(16,82)),
    rect(26.3,8.2,38.5,84,.35),rect(47.5,8.2,59.7,84,.35),rect(68.2,8.2,80.7,84,.35)]+
    [poly(0,(x+3.8*side,y),(x+2.3*side,y),(x+.5*side,y+4.3),(x+2.3*side,y+8.6),(x+3.8*side,y+8.6)) for x in (32.3,53.1,74.1) for side in (-1,1) for y in (9.8,19.7,30.2,40.4,50.5,60.7,70.8)]),
"bespin/door_new":(.75,[
    poly(.5,(13.2,9),(20,4),(81,4),(87.6,9),(87.6,41),(13.2,41)),poly(.5,(13.2,59),(42.6,59),(42.6,96),(20,96),(13.2,91)),poly(.5,(59.7,59),(87.6,59),(87.6,90),(80,96),(59.7,96))]+
    [rect(x,4.3,x+2.6,40.8,.05) for x in (18,25.7,33.5,41.7,49.5,57.4,65.3,72.6,80.3)]+[rect(x,59.2,x+2.6,95.7,.05) for x in (18,25.7,33.5,65.3,72.6,80.3)]+
    [rect(28.9,44.5,72.5,55.2,1),rect(31.3,46,68,53.5,.85)]),
"impdetention/door1":(1,[
    poly(.55,(7,9),(13,4.6),(32,4.6),(38.5,13),(59,13),(65,4.6),(84,4.6),(90.5,9),(90.5,92.3),(84,96.6),(13,96.6),(7,92.3)),
    line(.1,1.6,(37.2,13.5),(37.2,96)),line(.1,1.6,(60.2,13.5),(60.2,96)),
    rect(38,14,59.3,35.2,.7),auto(40,15,58,34.7,.05,.45),rect(38,37.5,59.3,96,.7),auto(40,38.5,58,95.3,.05,.45)]+
    [poly(.95,(44.3,y+1.5),(46.5,y),(52,y),(54.5,y+1.5),(54.5,y+3),(52,y+4.6),(46.5,y+4.6),(44.3,y+3)) for y in (17,22.2)]),
"kejim/blastdoor_onoff":(1,[
    poly(.6,(7.5,12.5),(11.5,8),(41.8,8),(45.5,16.5),(54,16.5),(57.8,8),(88,8),(91.7,12.5),(91.7,87.2),(88,91.5),(62,91.5),(58,87.5),(41.5,87.5),(38,91.5),(11.5,91.5),(7.5,87.2)),
    line(.25,.9,(8.3,18.6),(16,16.6),(83.5,16.6),(91.5,18.5)),line(.25,.9,(16.1,17),(16.1,41.8)),line(.25,.9,(83.3,17),(83.3,41.8)),
    line(.25,.9,(8.3,41),(16.1,41.9),(41.3,45.9)),line(.25,.9,(91.5,41),(83.3,41.9),(58,45.9)),line(.2,1,(41.6,16.6),(41.6,87)),line(.2,1,(58.2,16.6),(58.2,87)),
    auto(42.3,17.3,57.7,87.2,.1,.6),
    poly(0,(33.4,20.2),(37.5,20.2),(39.6,22),(39.6,40.5),(38,42),(33.4,41.2),(33.4,36.8),(34.4,35.8),(34.4,23),(33.4,22.2)),
    poly(0,(66.4,20.2),(62,20.2),(60.2,22),(60.2,40.5),(61.8,42),(66.4,41.2),(66.4,36.8),(65.4,35.8),(65.4,23),(66.4,22.2))]),
"kejim/labwell4":(.85,[
    line(.5,.6,(33.6,-1),(33.6,48.3),(-1,48.3)),line(.5,.6,(21.6,48.3),(21.6,81)),line(.5,.6,(-1,81),(41.8,81),(41.8,101)),line(.5,.6,(41.8,89.7),(67.5,89.7)),
    line(.5,.6,(67.5,56),(67.5,101)),line(.5,.6,(68.2,-1),(68.2,48.3),(101,48.3)),line(.5,.6,(75.7,48.3),(75.7,56),(54.6,56),(54.6,18.5),(68.2,18.5)),line(.5,.5,(33.6,42.3),(54.6,42.3)),
    rect(73,1.5,80.5,10.3,1),rect(72.6,58.7,91.7,71.7,1),
    rect(7.8,13.8,30.2,37.2,.1),rect(75.2,20.7,94.8,41.7,.1),rect(29.5,55.9,63,62.5,.1),rect(29.5,69.3,63.4,76,.1),
    rect(31.5,58,41.5,60.7,.5),rect(51,58,61,60.7,.5)]+[rect(x,y,x+7.2,y+1.6,.4) for x in (10.3,21) for y in (15.1,17.9,20.6,23.5,26.2,29)]),
"kejim/basepanel03":(.45,[
    rect(5.2,6,94.2,93.8,.6),rect(7.8,8,41,41.3,1),
    poly(.8,(12.3,14),(14.5,12.2),(34,12.2),(36.2,14.5),(36.2,22.3),(24,22.3),(20.8,25.5),(20.8,32),(12.3,32)),disc(16.6,17.6,2.9,1),poly(.65,(25,27.4),(35.5,27.4),(33.7,37.3),(27,37.3)),
    poly(.25,(51,9.7),(89.8,9.7),(89.8,88),(61,88),(61,63.5),(51.5,54)),
    poly(0,(55.6,29),(59,25.8),(62.8,25.8),(66.2,29.5),(66.2,41.2),(78,53),(78,78),(75.5,81),(68.5,81),(65.8,78),(65.8,60),(55.6,49.8)),
    poly(0,(69.5,13.3),(85.8,13.3),(85.8,47.2),(78.5,47.2),(69.5,38.3)),rect(55.4,13.5,66.3,16.8,0),rect(55.4,19,66.3,22.2,0),
    poly(.25,(9.5,51),(36.5,51),(51.5,66),(51.5,88),(9.5,88)),
    poly(0,(18,56),(19.5,54.5),(35.3,54.5),(48.5,68.3),(48.5,85.2),(42.2,85.2),(36.3,79.3),(36.3,68.5),(27.3,59.5),(19.5,59.5)),disc(42.7,75.9,4.1,.35),
    auto(13.5,61.2,23.6,84,0,.35),
    line(.4,.4,(42.5,13.8),(50.8,13.8)),line(.4,.4,(42.5,35.6),(50.8,35.6)),line(.4,.4,(14.6,43),(14.6,50.8)),line(.4,.4,(17.8,43),(17.8,50.8))]),
"kejim/basepanel01a":(.5,[
    line(.2,.6,(12.3,5),(12.3,91)),line(.2,.6,(87.8,5),(87.8,91)),rect(0,0,100,4.6,.9),
    poly(.9,(14.4,6.8),(84.8,6.8),(78,36.9),(59.5,36.9),(58.5,34),(41.5,34),(39.5,36.9),(21.5,36.9)),
    poly(.9,(22,43.7),(39.6,43.7),(39.6,74.8),(16.8,74.8),(16.8,58.5)),poly(.9,(59.4,44),(77.8,44),(83,57.5),(83,74.8),(59.4,74.8)),
    poly(1,(44.5,35.8),(55,35.8),(57.2,41.5),(57.2,74.6),(42.2,74.6),(42.2,41.5)),
    rect(14.4,76.3,85.6,87.2,.95),rect(16,78.2,23.6,85.3,.35),rect(76.4,78.2,83.5,85.3,.35),
    auto(0,91.2,100,100,0,.8)]),
}
SNAP=.8                                                 # how far an edge may move to meet the edge in the picture

def snapped(kind,p,bright):
    """The numbers above come from looking at the picture. This moves every edge to the strongest line nearby."""
    h,w=bright.shape; gy,gx=np.gradient(bright)
    def strength(x,y,nx,ny):
        i=(np.asarray(y)*h/100).round().astype(int)%h; j=(np.asarray(x)*w/100).round().astype(int)%w
        return np.abs(gx[i,j]*nx+gy[i,j]*ny).mean()
    steps=np.arange(-SNAP,SNAP+.01,.1); t=np.linspace(.08,.92,60); best=lambda f: steps[np.argmax([f(s)*(1-.25*abs(s)/SNAP) for s in steps])]
    p=list(p)
    if kind=="rect":
        x0,y0,x1,y1=p; xs,ys=x0+(x1-x0)*t,y0+(y1-y0)*t
        return [x0+best(lambda s: strength(xs*0+x0+s,ys,1,0)),y0+best(lambda s: strength(xs,ys*0+y0+s,0,1)),
                x1+best(lambda s: strength(xs*0+x1+s,ys,1,0)),y1+best(lambda s: strength(xs,ys*0+y1+s,0,1))]
    if kind=="disc":
        a=np.linspace(0,2*np.pi,180); c,n=np.cos(a),np.sin(a)
        for _ in range(2):
            for k in (2,0,1):
                def f(s):
                    q=list(p); q[k]+=s; return strength(q[0]+c*q[2],q[1]+n*q[2],c,n)
                p[k]+=best(f)
        return p
    return p
def draw(name,im,rough_height,size=1024):
    """0..1, the height of a texture from its shapes, or None when it has none"""
    if name not in SHAPES: return None
    base,shapes=SHAPES[name]; bright=np.asarray(im.convert("L").resize((size,size),Image.LANCZOS),np.float32)
    x,y=np.meshgrid((np.arange(size)+.5)*100/size,(np.arange(size)+.5)*100/size); out=np.full((size,size),base,np.float32)
    for kind,p,level,extra in shapes:
        if kind in ("rect","disc") and not extra: p=snapped(kind,p,bright)
        for dx in (-100,0,100) if kind=="disc" else (0,):
            for dy in (-100,0,100) if kind=="disc" else (0,):
                X,Y=x-dx,y-dy; value=level
                if kind in ("rect","auto"): m=(X>=p[0])&(X<=p[2])&(Y>=p[1])&(Y<=p[3])
                elif kind=="disc":
                    m=(X-p[0])**2+(Y-p[1])**2<=p[2]**2
                    if extra: m&=(X>=extra[0])&(X<=extra[2])&(Y>=extra[1])&(Y<=extra[3])
                elif kind=="arc":
                    r=np.hypot(X-p[0],Y-p[1]); a=np.degrees(np.arctan2(Y-p[1],X-p[0]))%360; m=(r>=p[2])&(r<=p[3])&(a>=p[4])&(a<=p[5])
                elif kind=="poly":
                    m=np.zeros_like(out,bool)
                    for (ax,ay),(bx,by) in zip(p,p[1:]+p[:1]):
                        if ay!=by: m^=((ay>Y)!=(by>Y))&(X<(bx-ax)*(Y-ay)/(by-ay)+ax)
                else:
                    d=np.full_like(out,1e9)
                    for (ax,ay),(bx,by) in zip(p,p[1:]):
                        l=max((bx-ax)**2+(by-ay)**2,1e-9); t=np.clip(((X-ax)*(bx-ax)+(Y-ay)*(by-ay))/l,0,1); d=np.minimum(d,np.hypot(X-ax-t*(bx-ax),Y-ay-t*(by-ay)))
                    m=d<=extra/2
                    if kind=="tube": value=out+(level-out)*np.sqrt(np.clip(1-(2*d/extra)**2,0,1))
                if not m.any(): continue
                if kind=="auto": value=level+(extra-level)*rough_height
                out[m]=value[m] if isinstance(value,np.ndarray) else value
    return out
