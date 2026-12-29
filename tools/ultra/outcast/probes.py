"""Makes zzz_outcast_probes.pk3: the places where the Outcast maps take their reflections from.

probes.py [map names]  -> build/ultra_outcast/zzz_outcast_probes.pk3   (run build_pack.py first)

The PBR pack has such places for the Academy maps. Without them metal reflects only the spot where the player
starts, so it looks flat in one room and too bright in another. Needs numpy.
The candidates are the things on a map: characters, items, waypoints and lamps. A place is added until every
candidate can be seen from one, which gives about one place for each room.
"""
import json,math,os,re,struct,sys,zipfile
import numpy as np
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../.."))
OUT=ROOT+"/build/ultra_outcast"
MOST=56                                                 # places on one map: the engine counts to 63 and adds its own for water
REACH=900                                               # how far one place can serve
STEP=24

class Map:
    def __init__(self,data):
        lump=lambda i: struct.unpack_from("<ii",data,8+8*i)
        cut=lambda i,kind,row: np.frombuffer(data,kind,lump(i)[1]//4,lump(i)[0]).reshape(-1,row)
        self.planes,self.nodes,self.leafs=cut(2,"<f4",4).astype(float),cut(3,"<i4",9),cut(4,"<i4",12)
        at,size=lump(0); self.entities=[dict(re.findall(r'"([^"]*)"\s+"([^"]*)"',e)) for e in re.findall(r"\{[^}]*\}",data[at:at+size].decode("latin1"))]
    def is_open(self,points):
        points=np.atleast_2d(points); n=np.zeros(len(points),int)
        while (n>=0).any():
            k=np.where(n>=0)[0]; node=self.nodes[n[k]]; plane=self.planes[node[:,0]]
            front=(points[k]*plane[:,:3]).sum(1)-plane[:,3]>=0
            n[k]=np.where(front,node[:,1],node[:,2])
        return self.leafs[-1-n][:,0]>=0
    def sees(self,a,b):
        n=max(2,int(math.dist(a,b)/STEP)); t=np.linspace(0,1,n)[:,None]
        return self.is_open(a+(b-a)*t).all()
    def room(self,p):
        """distances to the walls around, up to 3000"""
        d=[]
        for yaw in range(0,360,30):
            line=p+np.arange(STEP,3000,STEP)[:,None]*[math.cos(math.radians(yaw)),math.sin(math.radians(yaw)),0]
            wall=np.where(~self.is_open(line))[0]; d.append((wall[0]+1)*STEP if len(wall) else 3000)
        return d

def places(data):
    m=Map(data); spots=[]
    for e in m.entities:
        c=e.get("classname","").lower()
        if "origin" not in e or not re.match(r"(info_player_start|npc_|item_|weapon_|ammo_|waypoint|light$|misc_model|point_combat|path_corner|target_position)",c): continue
        try: o=np.array([float(x) for x in e["origin"].split()])
        except ValueError: continue
        if len(o)!=3: continue
        for up in ((0,-48) if c=="light" else (72,40)): # at eye height, or just under a lamp
            p=o+[0,0,up]
            if m.is_open(p+np.array([[0,0,0],[24,0,0],[-24,0,0],[0,24,0],[0,-24,0],[0,0,24],[0,0,-24]])).all(): spots.append(p); break
    unique=[]
    for p in spots:                                     # one spot in each cube of 96 units is enough
        if not any(np.abs(p-q).max()<96 for q in unique): unique.append(p)
    spots=np.array(unique); n=len(spots)
    if not n: return []
    far=np.linalg.norm(spots[:,None]-spots[None],axis=2); seen=np.eye(n,dtype=bool)
    for i in range(n):
        for j in np.where(far[i]<REACH)[0]:
            if j>i and m.sees(spots[i],spots[j]): seen[i,j]=seen[j,i]=True
    left=np.ones(n,bool); chosen=[]
    while left.any() and len(chosen)<MOST:
        gain=(seen&left).sum(1)-far.mean(1)*1e-6; gain-=np.where(seen,far,0).sum(1)/np.maximum(seen.sum(1),1)*1e-3   # the middle of a group
        i=int(gain.argmax())
        if (seen[i]&left).sum()==0: break
        chosen.append(i); left&=~seen[i]
    result=[]
    for i in chosen:
        size=np.percentile(m.room(spots[i]),60)*1.2
        result.append((spots[i],min(max(size,200),2000)))
    return result

if __name__=="__main__":
    pack=zipfile.ZipFile(OUT+"/zzz_outcast.pk3"); target=OUT+"/zzz_outcast_probes.pk3"
    with zipfile.ZipFile(target+".new","w",zipfile.ZIP_DEFLATED) as out:
        for name in sorted(n for n in pack.namelist() if re.fullmatch(r"maps/[^/]+\.bsp",n)):
            short=name[5:-4]
            if sys.argv[1:] and short not in sys.argv[1:]: continue
            found=places(pack.read(name)); print(short,len(found),"places, size",*(int(f([r for _,r in found])) for f in (min,np.mean,max)) if found else "")
            if found: out.writestr(f"cubemaps/{short}/env.json",json.dumps({"Cubemaps":[
                {"Name":f"outcast{i}","Position":[f"{x:.1f}" for x in p],"Radius":f"{r:.1f}"} for i,(p,r) in enumerate(found)]},indent=1))
    os.replace(target+".new",target); print(target)
