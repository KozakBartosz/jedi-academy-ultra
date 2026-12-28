#!/usr/bin/env python3
"""przeglad.py plik.cfg mapa...  : skrypt testu, po 3 widoki z kazdej mapy.
Miejsca bierze z postaci i przedmiotow na mapie, kierunek tam, gdzie widac najdalej."""
import zipfile, struct, os, re, sys, math
B = os.path.expanduser('~/Library/Application Support/JAEnhanced-Rend2/base/')
Z = [zipfile.ZipFile(B + f'assets{i}.pk3') for i in (0, 1, 2, 3)]

def widoki(mapa, ile=3):
    b = next(z.read(f'maps/{mapa}.bsp') for z in Z if f'maps/{mapa}.bsp' in z.namelist())
    L = [struct.unpack_from('<ii', b, 8 + 8 * i) for i in range(18)]
    planes = list(struct.iter_unpack('<4f', b[L[2][0]:sum(L[2])]))
    nodes = list(struct.iter_unpack('<9i', b[L[3][0]:sum(L[3])]))
    leafs = list(struct.iter_unpack('<12i', b[L[4][0]:sum(L[4])]))
    def pusto(p):
        n = 0
        while n >= 0:
            pl = planes[nodes[n][0]]
            n = nodes[n][1 if p[0]*pl[0] + p[1]*pl[1] + p[2]*pl[2] - pl[3] >= 0 else 2]
        return leafs[-1 - n][0] >= 0
    def daleko(p, yaw):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        d = 0
        while d < 1600 and pusto((p[0] + c*d, p[1] + s*d, p[2] + 40)):
            d += 24
        return d
    e = b[L[0][0]:sum(L[0])].decode('latin1')
    start, miejsca = [], []
    for m in re.findall(r'\{[^}]*\}', e):
        k = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', m))
        c = k.get('classname', '')
        if 'origin' not in k or not re.match(r'(info_player_start|NPC_|item_|weapon_|ammo_|waypoint)', c, re.I):
            continue
        o = tuple(float(x) for x in k['origin'].split())
        if len(o) != 3 or not pusto(o) or not pusto((o[0], o[1], o[2] + 48)):
            continue
        (start if c == 'info_player_start' else miejsca).append(o)
    wyb = []
    for o in start[:1]:
        wyb.append(o)
    # reszta jak najdalej od juz wybranych, ale nie w ciasnych katach
    ocena = {o: max(daleko(o, y) for y in range(0, 360, 45)) for o in miejsca}
    miejsca = [o for o in miejsca if ocena[o] >= 350]
    while miejsca and len(wyb) < ile:
        o = max(miejsca, key=lambda m: min([math.dist(m, w) for w in wyb] or [0]))
        wyb.append(o); miejsca.remove(o)
    wynik = []
    for o in wyb:
        # najdalej, ale tak, zeby za plecami bylo miejsce na kamere
        yaw = max(range(0, 360, 15), key=lambda y: min(daleko(o, y), 1000) + 3 * min(daleko(o, y + 180), 100))
        wynik.append((o, yaw))
    return wynik

def main():
    out = []
    for mapa in sys.argv[2:]:
        out += [f'devmap {mapa}', 'wait 300', '+use', 'wait 20', '-use', 'wait 500',
                'helpusobi 1', 'god', 'notarget', 'd_npcfreeze 1', 'weapon 1', 'wait 60']
        for i, (o, yaw) in enumerate(widoki(mapa)):
            out += [f'setviewpos {o[0]:.0f} {o[1]:.0f} {o[2] + 24:.0f} {yaw}', 'wait 250',
                    f'screenshot shot_{mapa}_{i}', 'wait 60']
    open(sys.argv[1], 'w').write('\n'.join(out + ['quit', '']))
if __name__ == '__main__':
    main()
