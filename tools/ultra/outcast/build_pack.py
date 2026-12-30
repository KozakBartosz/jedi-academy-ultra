"""Builds zzz_outcast.pk3: the Jedi Outcast campaign in a form that the Academy game code can play.

build_pack.py  -> build/ultra_outcast/zzz_outcast.pk3

Takes the owner's own copy of Jedi Outcast (OUTCAST_DIR, by default the Steam one). The result contains
its files, so it stays in build/ and must not be shared.

Only files that Academy does not have go in, so Academy itself looks and sounds the same with the pack.
These things need converting:
- Animations. Outcast has a skeleton with 72 bones and scenes that use about 120 animations which Academy
  dropped. They are moved to the 53 bones of Academy and saved as models/players/_humanoid_<map>/scenes.gla,
  which the game loads on its own. A file named after the map, as in Academy, would often have a path longer
  than the limit of 63. Academy keeps free names for them, BOTH_CIN_1 to 50, and the scripts are changed to
  use these names. The animation table of the game does not grow, so old saves still load.
  A talking face always plays frames 0 to 17 of the file that the body plays, so each file starts with them.
- The player. Outcast scripts call them "kyle", Academy ones "player". With an unknown name the rest of
  the scene is lost, camera moves included.
- Texts. The old .sp files become .str ones, and the objectives join the list of Academy. The loading screen
  shows a briefing before each mission, there it gets the first objective of the map.
- Shaders. A file with the same name in both games would hide the Outcast one, so the missing shaders are
  collected in their own file.
- Sounds. Academy recorded new lines under the old file names, so Kyle talked about Rosh in Kejim. The sounds
  that Outcast maps and scripts name go into folders of their own, sound/chars/jo_kyle, when Academy has another one.
- Skies. Academy painted other pictures under the names of two of them, so the dim brown sky of the Artus mine
  was a bright blue one. These get names of their own, textures/skies/jo_*.
- Music. The list of Academy does not know the Outcast maps, they were silent outside the scenes.
"""
import collections, glob, os, re, struct, sys, zipfile
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.."))
GAME_DIR = os.environ.get("GAME_DIR", os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
OUTCAST_DIR = os.environ.get("OUTCAST_DIR", os.path.expanduser(
    "~/Library/Application Support/Steam/steamapps/common/Jedi Outcast/Jedi Knight II.app/Contents/base"))
OUT = ROOT + "/build/ultra_outcast"
HUMANOID = "models/players/_humanoid/"
SLOTS = 50  # BOTH_CIN_1 to BOTH_CIN_50
FACES = 18  # frames with faces at the start of every .gla of Academy
MAPS = """kejim_post kejim_base artus_mine artus_detention artus_topside valley yavin_temple yavin_trial ns_streets
ns_hideout ns_starpad bespin_undercity bespin_streets bespin_platform cairn_bay cairn_assembly cairn_reactor cairn_dock1
doom_comm doom_detention doom_shields yavin_swamp yavin_canyon yavin_courtyard yavin_final pit""".split()
# multiplayer, menus and settings of Outcast
SKIP = ("ui/", "menu/", "vm/", "demos/", "botfiles/", "botroutes/", "ext_data/", "forcecfg/", "eagle/", "cfg/", "strip/")
# The PBR pack describes these with pictures that do not exist, so the engine drew its gray placeholder instead
BROKEN = "textures/impdetention/512_512lights", "textures/tests/light_test"
ANIM = re.compile(rb"(?:BOTH|TORSO|LEGS|FACE)_\w+")


def load(folder, names):
    files = {}
    for name in names:
        z = zipfile.ZipFile(f"{folder}/{name}.pk3")
        for i in z.infolist():
            if not i.is_dir():
                files[i.filename.lower()] = (z, i)
    return files


def read(files, name):
    z, i = files[name]
    return z.read(i)


# ---- animations

class Skeleton:
    def __init__(self, data):
        self.data = data
        self.frames, self.ofs_frames, self.bones, self.ofs_pool, self.ofs_skel, self.end = struct.unpack_from("<6i", data, 76)
        self.name, self.parent, self.base, self.inverse = [], [], [], []
        for offset in struct.unpack_from(f"<{self.bones}i", data, 100):
            offset += 100
            self.name.append(data[offset:offset + 64].split(b"\0")[0].decode())
            self.parent.append(struct.unpack_from("<i", data, offset + 68)[0])
            m = np.frombuffer(data, "<f4", 24, offset + 72).astype(float).reshape(2, 3, 4)
            self.base.append(m[0])
            self.inverse.append(m[1])

    def local(self, frames):
        """[frame, bone, 4, 4]: how each bone moved, in the space of its parent"""
        index = np.frombuffer(self.data, np.uint8, self.frames * self.bones * 3, self.ofs_frames).reshape(self.frames, self.bones, 3)[frames].astype(np.int64)
        index = index[..., 0] | index[..., 1] << 8 | index[..., 2] << 16
        pool = np.frombuffer(self.data, "<u2", (self.end - self.ofs_pool) // 14 * 7, self.ofs_pool).reshape(-1, 7)
        return unpack(pool[index])

    def world(self, frames):
        """[frame, bone, 4, 4]: how each bone moved from the base pose, in the space of the model"""
        local, done = self.local(frames), {}

        def bone(i):
            if i not in done:
                done[i] = local[:, i] if self.parent[i] < 0 else bone(self.parent[i]) @ local[:, i]
            return done[i]
        return np.stack([bone(i) for i in range(self.bones)], 1)


def unpack(packed):
    """the packed bones of a .gla: a quaternion and a position in 7 shorts"""
    v = packed.astype(float)
    w, x, y, z = (v[..., i] / 16383 - 2 for i in range(4))
    m = np.zeros(v.shape[:-1] + (4, 4))
    m[..., 3, 3] = 1
    m[..., 0, 0], m[..., 0, 1], m[..., 0, 2] = 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)
    m[..., 1, 0], m[..., 1, 1], m[..., 1, 2] = 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)
    m[..., 2, 0], m[..., 2, 1], m[..., 2, 2] = 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)
    m[..., :3, 3] = v[..., 4:] / 64 - 512
    return m


def pack(m):
    r = lambda i, j: m[..., i, j]
    q = np.stack([  # four ways to get the quaternion, the one with the biggest first part is exact
        np.stack([1 + r(0, 0) + r(1, 1) + r(2, 2), r(2, 1) - r(1, 2), r(0, 2) - r(2, 0), r(1, 0) - r(0, 1)], -1),
        np.stack([r(2, 1) - r(1, 2), 1 + r(0, 0) - r(1, 1) - r(2, 2), r(0, 1) + r(1, 0), r(0, 2) + r(2, 0)], -1),
        np.stack([r(0, 2) - r(2, 0), r(0, 1) + r(1, 0), 1 - r(0, 0) + r(1, 1) - r(2, 2), r(1, 2) + r(2, 1)], -1),
        np.stack([r(1, 0) - r(0, 1), r(0, 2) + r(2, 0), r(1, 2) + r(2, 1), 1 - r(0, 0) - r(1, 1) + r(2, 2)], -1)], -2)
    size = np.linalg.norm(q, axis=-1)
    best = size.argmax(-1)[..., None]
    q = np.take_along_axis(q, best[..., None], -2)[..., 0, :] / np.take_along_axis(size, best, -1)
    return np.concatenate([np.rint((q + 2) * 16383), np.rint((m[..., :3, 3] + 512) * 64)], -1).clip(0, 65535).astype("<u2")


def convert(source, target, ranges, name):
    """a .gla with the bones and the faces of target and the given (first, count) frames of source"""
    frames = np.concatenate([np.arange(a, a + n) for a, n in ranges])
    posed = source.world(frames)
    local = np.zeros((len(frames), target.bones, 4, 4))
    moved = {}

    def bone(i):  # tail bones do not exist in Outcast, they follow their parent
        if i not in moved:
            n = target.name[i]
            moved[i] = posed[:, source.name.index(n)] if n in source.name else bone(target.parent[i])
        return moved[i]
    for i in range(target.bones):
        p = target.parent[i]
        local[:, i] = bone(i) if p < 0 else np.linalg.inv(bone(p)) @ bone(i)
    local = np.concatenate([target.local(np.arange(FACES)), local])
    pool, index = np.unique(pack(local).reshape(-1, 7), axis=0, return_inverse=True)
    index = index.reshape(-1).astype("<u4")
    skeleton_end = target.ofs_frames
    index = index.view(np.uint8).reshape(-1, 4)[:, :3].tobytes()
    index += b"\0" * (-len(index) % 4)
    ofs_pool = skeleton_end + len(index)
    head = struct.pack("<4si64sf6i", b"2LGA", 6, name.encode(), struct.unpack_from("<f", target.data, 72)[0],
                       len(local), skeleton_end, target.bones, ofs_pool, target.ofs_skel, ofs_pool + len(pool) * 14)
    return head + target.data[100:skeleton_end] + index + pool.tobytes()


def animations(files, folder=HUMANOID):
    table = {}
    for line in read(files, folder + "animation.cfg").decode("latin1").splitlines():
        t = line.split("//")[0].split()
        if len(t) >= 5 and ANIM.match(t[0].encode()):
            table[t[0]] = t[1:5]
    return table


# ---- scripts

def replace_strings(ibi, change):
    """an .ibi script is a list of blocks, and each of them has members: id, size, data"""
    out, pos = [ibi[:8]], 8
    while pos < len(ibi):
        _, members, _ = struct.unpack_from("<iiB", ibi, pos)
        out.append(ibi[pos:pos + 9])
        pos += 9
        for _ in range(members):
            kind, size = struct.unpack_from("<ii", ibi, pos)
            data = ibi[pos + 8:pos + 8 + size]
            pos += 8 + size
            text = data.rstrip(b"\0")
            if text.lower() == b"kyle":
                data = b"player\0"
            elif text in change:
                data = change[text] + b"\0"
            out.append(struct.pack("<ii", kind, len(data)) + data)
    return b"".join(out)


def scripts_of(files, name):
    """all scripts that a map can run"""
    paths = lambda data: [p.decode().lower().replace("\\", "/") for p in re.findall(rb"\w+[/\\][\w/\\-]+", data)]
    bsp = read(files, f"maps/{name}.bsp")
    offset, size = struct.unpack_from("<ii", bsp, 8)
    found = {k for k in files if k.startswith(f"scripts/{name}/") and k.endswith(".ibi")}
    todo = paths(bsp[offset:offset + size]) + [p for k in found for p in paths(read(files, k))]
    while todo:
        k = "scripts/" + todo.pop().removeprefix("scripts/").removesuffix(".ibi") + ".ibi"
        if k in files and k not in found:
            found.add(k)
            todo += paths(read(files, k))
    return found


# ---- sounds

def entities(bsp):
    offset, size = struct.unpack_from("<ii", bsp, 8)
    return bsp[offset:offset + size]


def with_entities(bsp, new):
    """the map with other entities, which go to its end, so nothing else moves"""
    bsp += b"\0" * (-len(bsp) % 4)
    return bsp[:8] + struct.pack("<ii", len(bsp), len(new)) + bsp[16:] + new


def own_skies(jo, ja):
    """{shader: whole definition under its new name}, {new file: the Outcast one}, for skies that Academy painted anew"""
    shaders, files = {}, {}
    for name, text in split_shaders(read(jo, "shaders/skies.shader").decode("latin1")).items():
        box = re.search(r"(?i)skyparms\s+(\S+)", text)
        sides = [k for k in jo if box and re.fullmatch(re.escape(box[1].lower()) + r"_(up|dn|lf|rt|ft|bk)\.\w+", k)]
        if any(k in ja and read(jo, k) != read(ja, k) for k in sides):
            def own(p): return p.replace("skies/", "skies/jo_")
            shaders[name.lower()] = text.replace(box[1], own(box[1])).replace(name, own(name), 1)
            files |= {own(k): k for k in sides}
    return shaders, files


def with_skies(bsp, skies):
    """the map with these skies under their new names, each name has 64 bytes in the table of shaders"""
    bsp = bytearray(bsp)
    at, size = struct.unpack_from("<ii", bsp, 16)
    for i in range(at, at + size, 72):
        name = bsp[i:i + 64].split(b"\0")[0].decode("latin1").lower()
        if name in skies:
            bsp[i:i + 64] = name.replace("skies/", "skies/jo_").encode().ljust(64, b"\0")
    return bytes(bsp)


def own_sounds(jo, ja, sources):
    """{text in a map or a script: the new one}, {new file: the Outcast one}, for sounds that Academy replaced"""
    change, files = {}, {}
    for text in {t for data in sources for t in re.findall(rb"(?i)sound[/\\][\w/\\.-]+", data)}:
        path = text.decode().replace("\\", "/")
        name = re.sub(r"\.\w+$", "", path.lower())
        old = next((name + e for e in (".mp3", ".wav") if name + e in jo), None)
        if not old or old not in ja or read(jo, old) == read(ja, old):
            continue
        def own(p): return re.sub(r"(?i)^(sound/(?:ch\w+/)?)", r"\1jo_", p)
        change[text] = own(path).encode()
        for voice in ("chars", "chr_d", "chr_f"):  # English, German, French
            k = old.replace("/chars/", f"/{voice}/")
            if k in jo:
                files[own(k)] = k
    assert all(len(n) < 64 for n in files)
    return change, files


def music(jo, ja):
    """the list of Academy with the maps of Outcast, the pieces themselves are the same in both games"""
    old, new = (read(f, "ext_data/dms.dat").decode("latin1") for f in (jo, ja))
    levels = re.search(r"(?s)\blevelmusic\s*\{(.*)\}\s*$", old)[1]
    for piece in set(re.findall(r"\b(?:explore|action|boss)\s+(\w+)", levels)) - {"placeholder"}:
        # the game compares upper and lower case, the lists do not agree on it
        levels = levels.replace(piece, re.search(rf"(?mi)^\s*({piece})\s*$", new)[1])
    return re.sub(r"\}\s*$", lambda _: levels + "}\r\n", new).encode("latin1")


# ---- shaders

def split_shaders(text):
    """{name: whole definition}"""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    shaders, name, body, depth = {}, None, [], 0
    for line in text.splitlines():
        code = line.split("//")[0].strip()
        if not code:
            continue
        for part in re.split(r"([{}])", code):
            part = part.strip()
            if not part:
                continue
            if part == "{":
                depth += 1
            elif part == "}":
                depth -= 1
            elif depth == 0:
                name = part.split()[0].lower().replace("\\", "/")
                continue
            body.append("\t" * max(depth - (part == "{"), 0) + part)
            if part == "}" and depth == 0:
                shaders.setdefault(name, "\n".join([name] + body))
                body = []
    return shaders


def npcs(text):
    """{name: whole definition} of an .npc file"""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text).replace("\r", "")
    return {m[1]: m[0].strip() for m in re.finditer(r"(\w+)\s*\{[^{}]*\}", text)}


# ---- texts

def texts(jo, ja):
    """{name of a .str file: its content}"""
    entries = lambda k: re.findall(rb'REFERENCE\s+(\w+)\s+TEXT_LANGUAGE1\s+("[^\r\n]*")', read(jo, k))
    write = lambda rows: b"".join(b"REFERENCE           %s\r\nLANG_ENGLISH        %s\r\n\r\n" % r for r in rows)
    head = b'VERSION             "1"\r\nCONFIG              "W:\\bin\\stringed.cfg"\r\nFILENOTES           ""\r\n\r\n'

    def add(name, rows):  # to a file of Academy, which has ENDMARKER as its last line
        return re.sub(rb"\s*ENDMARKER\s*$", b"", read(ja, f"strings/english/{name}.str")) + b"\r\n\r\n" + write(rows) + b"\r\nENDMARKER\r\n"
    made = {}
    for m in MAPS:
        if f"strip/{m}.sp" in jo:
            made[f"strings/english/{m}.str"] = head + write(entries(f"strip/{m}.sp")) + b"\r\nENDMARKER\r\n"
    goals = entries("strip/objectives.sp")
    made["strings/english/objectives.str"] = add("objectives", goals)
    # only the first objective, the next ones would tell what happens in the mission
    made["strings/english/briefings.str"] = add("briefings", [(r[:-5], t) for r, t in goals if r.endswith(b"_OBJ1") and not r.startswith(b"DEMO")])
    return made


def main():
    if not os.path.exists(OUTCAST_DIR + "/assets0.pk3"):
        sys.exit(f"No Jedi Outcast in {OUTCAST_DIR}. Set OUTCAST_DIR to its base folder.")
    jo = load(OUTCAST_DIR, ["assets0", "assets1", "assets2", "assets5"])
    ja = load(GAME_DIR + "/base", ["assets0", "assets1", "assets2", "assets3"])
    os.makedirs(OUT, exist_ok=True)
    maps = [m for m in MAPS if f"maps/{m}.bsp" in jo]
    made = {}

    # which map needs which missing animations; two that meet on one map cannot share a slot
    old, new = animations(jo), animations(ja)
    scripts = {m: scripts_of(jo, m) for m in maps}
    names = {k: {a.decode() for a in ANIM.findall(read(jo, k))} for k in set().union(*scripts.values())}
    missing = {m: {a for k in scripts[m] for a in names[k] if a in old and a not in new} for m in maps}
    slot = {}
    for a in sorted(set().union(*missing.values()), key=lambda a: (-sum(a in s for s in missing.values()), a)):  # the same numbers each time, saves know them
        taken = {slot[b] for s in missing.values() if a in s for b in s if b in slot}
        slot[a] = min(set(range(1, SLOTS + 1)) - taken)
    change = {a.encode(): f"BOTH_CIN_{n}".encode() for a, n in slot.items()}
    texts_with_sounds = [read(jo, k) for k in jo if k.endswith(".ibi") and k not in ja] + [entities(read(jo, f"maps/{m}.bsp")) for m in maps]
    new_sounds, own_files = own_sounds(jo, ja, texts_with_sounds)
    change |= new_sounds
    for k, original_name in own_files.items():
        made[k] = read(jo, original_name)
    skies, sky_files = own_skies(jo, ja)
    for k, original_name in sky_files.items():
        made[k] = read(jo, original_name)
    print("own skies:", *skies)
    for m in maps:
        original_map = read(jo, f"maps/{m}.bsp")
        bsp = with_skies(original_map, skies)
        new_entities = re.sub(rb"(?i)sound[/\\][\w/\\.-]+", lambda t: new_sounds.get(t[0], t[0]), entities(bsp))
        if new_entities != entities(bsp):
            bsp = with_entities(bsp, new_entities)
        if bsp != original_map:
            made[f"maps/{m}.bsp"] = bsp
    made["ext_data/dms.dat"] = music(jo, ja)
    print(len(own_files), "sounds under new names")
    for k in jo:
        if k.endswith(".ibi") and k not in ja:
            script = read(jo, k)
            new_script = replace_strings(script, change)
            if new_script != script:
                made[k] = new_script

    source, target = Skeleton(read(jo, HUMANOID + "_humanoid.gla")), Skeleton(read(ja, HUMANOID + "_humanoid.gla"))
    assert all(np.allclose(target.base[i], source.base[source.name.index(n)], atol=.01) for i, n in enumerate(target.name) if n in source.name)
    for m in maps:
        used = sorted(missing[m], key=slot.get)
        if not used:
            continue
        name = f"_humanoid_{m}"
        made[f"models/players/{name}/scenes.gla"] = convert(source, target, [tuple(map(int, old[a][:2])) for a in used], f"models/players/{name}/scenes")
        first, rows = FACES, []
        for a in used:
            _, count, loop, fps = old[a]
            rows.append(f"BOTH_CIN_{slot[a]}\t{first}\t{count}\t{loop}\t{fps}\t// {a}")
            first += int(count)
        made[f"models/players/{name}/animation.cfg"] = "\r\n".join(rows + [""]).encode()
    print(len(slot), "animations moved, at most", max(map(len, missing.values())), "on one map")

    # characters that Academy does not know
    known = {n.lower() for k in ja if k.endswith(".npc") for n in npcs(read(ja, k).decode("latin1"))}
    extra = {n: text for n, text in npcs(read(jo, "ext_data/npcs.cfg").decode("latin1")).items() if n.lower() not in known}
    made["ext_data/npcs/outcast.npc"] = "\n\n".join(extra.values()).encode("latin1")
    # Academy names this skin but does not have it, so every second prisoner was gray
    skin = read(ja, "models/players/prisoner/model_default.skin").decode("latin1")
    made["models/players/prisoner/model_prisoner2.skin"] = re.sub(r"(?m)^(heada\w*),[^\r\n]*", r"\1,*off", skin).encode("latin1")
    print("characters added:", *extra)

    known = {n for k in ja if k.startswith("shaders/") and k.endswith(".shader") for n in split_shaders(read(ja, k).decode("latin1"))}
    extra = {}
    for k in jo:
        if k.startswith("shaders/") and k.endswith(".shader"):
            for n, text in split_shaders(read(jo, k).decode("latin1")).items():
                if n not in known:
                    extra.setdefault(n, text)
    made["shaders/outcast.shader"] = "\n\n".join([*extra.values(), *skies.values()]).encode("latin1")
    print(len(extra), "shaders")
    # the engine prefers shaders from files named ultra_*, also to the ones of the PBR pack
    original = split_shaders(read(jo, "shaders/test.shader").decode("latin1"))
    made["shaders/ultra_outcast_maps.shader"] = "\n\n".join(original[n] for n in BROKEN).encode("latin1")

    text = texts(jo, ja)
    made |= text
    print(len(text), "files with texts")

    path = OUT + "/zzz_outcast.pk3"
    copied = 0
    with zipfile.ZipFile(path + ".new", "w", zipfile.ZIP_DEFLATED, compresslevel=4) as out:
        for k, data in made.items():
            out.writestr(k, data, zipfile.ZIP_STORED if k.endswith(".mp3") else None)
        for k in jo:
            if k in ja or k in made or k.startswith(SKIP) or k.startswith("shaders/") or "/" not in k:
                continue
            if k.startswith(("maps/", "levelshots/")) and k.split("/")[1].split(".")[0] not in maps:
                continue
            out.writestr(k, read(jo, k), zipfile.ZIP_STORED if k.endswith((".mp3", ".jpg", ".roq")) else None)
            copied += 1
    os.replace(path + ".new", path)  # a game or a script that has the old pack open keeps the old file
    print(copied, "files copied,", len(made), "made:", path, os.path.getsize(path) >> 20, "MB")


if __name__ == "__main__":
    main()
