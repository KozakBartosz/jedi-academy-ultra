#!/usr/bin/env python3
"""survey.py file.cfg map...  : writes a test script with 3 views of each map.
The places come from the characters and items on the map, the direction is the one with the longest view."""
import zipfile, struct, os, re, sys, math
B = os.path.expanduser('~/Library/Application Support/JAEnhanced-Rend2/base/')
Z = [zipfile.ZipFile(B + f'assets{i}.pk3') for i in (0, 1, 2, 3)]
OUTCAST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../build/ultra_outcast/zzz_outcast.pk3')
if os.path.exists(OUTCAST):
    Z.append(zipfile.ZipFile(OUTCAST))

def views(map_name, count=3):
    b = next(z.read(f'maps/{map_name}.bsp') for z in Z if f'maps/{map_name}.bsp' in z.namelist())
    L = [struct.unpack_from('<ii', b, 8 + 8 * i) for i in range(18)]
    planes = list(struct.iter_unpack('<4f', b[L[2][0]:sum(L[2])]))
    nodes = list(struct.iter_unpack('<9i', b[L[3][0]:sum(L[3])]))
    leafs = list(struct.iter_unpack('<12i', b[L[4][0]:sum(L[4])]))
    def is_open(p):
        n = 0
        while n >= 0:
            pl = planes[nodes[n][0]]
            n = nodes[n][1 if p[0]*pl[0] + p[1]*pl[1] + p[2]*pl[2] - pl[3] >= 0 else 2]
        return leafs[-1 - n][0] >= 0
    def clear_distance(p, yaw):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        d = 0
        while d < 1600 and is_open((p[0] + c*d, p[1] + s*d, p[2] + 40)):
            d += 24
        return d
    e = b[L[0][0]:sum(L[0])].decode('latin1')
    start, places = [], []
    for m in re.findall(r'\{[^}]*\}', e):
        k = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', m))
        c = k.get('classname', '')
        if 'origin' not in k or not re.match(r'(info_player_start|NPC_|item_|weapon_|ammo_|waypoint)', c, re.I):
            continue
        o = tuple(float(x) for x in k['origin'].split())
        if len(o) != 3 or not is_open(o) or not is_open((o[0], o[1], o[2] + 48)):
            continue
        (start if c == 'info_player_start' else places).append(o)
    chosen = []
    for o in start[:1]:
        chosen.append(o)
    # the others as far as possible from the ones already chosen, but not in tight corners
    score = {o: max(clear_distance(o, y) for y in range(0, 360, 45)) for o in places}
    places = [o for o in places if score[o] >= 350]
    while places and len(chosen) < count:
        o = max(places, key=lambda m: min([math.dist(m, w) for w in chosen] or [0]))
        chosen.append(o); places.remove(o)
    result = []
    for o in chosen:
        # the longest view that still leaves room for the camera behind the back
        yaw = max(range(0, 360, 15), key=lambda y: min(clear_distance(o, y), 1000) + 3 * min(clear_distance(o, y + 180), 100))
        result.append((o, yaw))
    return result

def main():
    out = []
    for map_name in sys.argv[2:]:
        out += [f'devmap {map_name}', 'wait 300', '+use', 'wait 20', '-use', 'wait 500',
                'helpusobi 1', 'god', 'notarget', 'd_npcfreeze 1', 'weapon 1', 'wait 60']
        for i, (o, yaw) in enumerate(views(map_name)):
            out += [f'setviewpos {o[0]:.0f} {o[1]:.0f} {o[2] + 24:.0f} {yaw}', 'wait 250',
                    f'screenshot shot_{map_name}_{i}', 'wait 60']
    open(sys.argv[1], 'w').write('\n'.join(out + ['quit', '']))
if __name__ == '__main__':
    main()
