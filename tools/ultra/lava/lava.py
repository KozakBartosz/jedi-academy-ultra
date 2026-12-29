"""Robi zZz_ultra_maps.pk3: lawa z zastygla skorupa i jarzacymi sie szczelinami oraz ciemniejsza mgla na taspir1.
Tekstury sa liczone od zera (numpy, Pillow). Pliki shaders/ultra_* maja w tym rendererze pierwszenstwo.

lava.py [preview.png] -> build/ultra/zZz_ultra_maps.pk3
"""
import io, os, sys, zipfile
import numpy as np
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.."))
N = 1024
rng = np.random.default_rng(7)

def noise(cells, octaves=5, fall=0.5):
    """Gladki szum od 0 do 1, laczy sie na brzegach."""
    out, amp, total = np.zeros((N, N)), 1.0, 0.0
    for _ in range(octaves):
        g = rng.random((cells, cells))
        p = np.arange(N) * cells / N
        i = p.astype(int); f = p - i; f = f * f * (3 - 2 * f); j = (i + 1) % cells
        top = g[np.ix_(i, i)] * (1 - f) + g[np.ix_(i, j)] * f
        low = g[np.ix_(j, i)] * (1 - f) + g[np.ix_(j, j)] * f
        out += amp * (top * (1 - f[:, None]) + low * f[:, None])
        total += amp; amp *= fall; cells = min(cells * 2, N)
    out /= total
    return (out - out.min()) / (out.max() - out.min())

def plates(count, warp):
    """Odleglosc do najblizszej szczeliny miedzy plytami (0 w szczelinie) i losowy odcien plyty."""
    y, x = np.mgrid[0:N, 0:N] / N
    x = x + (noise(6) - 0.5) * warp + (noise(24, 3) - 0.5) * warp * 0.35
    y = y + (noise(6) - 0.5) * warp + (noise(24, 3) - 0.5) * warp * 0.35
    k = int(count ** 0.5)
    pts = [((a + rng.random()) / k, (b + rng.random()) / k, rng.random()) for a in range(k) for b in range(k)]
    d1 = np.full((N, N), 9.0); d2 = d1.copy(); tone = np.zeros((N, N))
    for px, py, t in pts:
        dx = (x - px + 0.5) % 1 - 0.5; dy = (y - py + 0.5) % 1 - 0.5
        d = np.sqrt(dx * dx + dy * dy)
        near = d < d1
        d2 = np.where(near, d1, np.minimum(d2, d)); tone = np.where(near, t, tone); d1 = np.where(near, d, d1)
    return (d2 - d1) * k, tone

def step(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def heat(t):
    """Kolor rozzarzonej lawy: ciemna czerwien, pomarancz, zolc."""
    pos = [0, 0.25, 0.5, 0.75, 1]
    return np.stack([np.interp(t, pos, c) for c in
        ([0.20, 0.55, 0.92, 1.0, 1.0], [0.01, 0.06, 0.26, 0.56, 0.86], [0.0, 0.005, 0.02, 0.08, 0.36])], -1)

def make():
    # plynna lawa: jasne zyly na czerwonym tle
    vein = 1 - np.abs(noise(4, 6, 0.55) * 2 - 1)
    flow = heat(np.clip(0.18 + 0.62 * vein ** 2.2 + 0.30 * (noise(10) - 0.35), 0, 1))
    # mnozone przez flow w innym rytmie, zeby wzor sie nie powtarzal (szary = bez zmian)
    pulse = np.repeat((0.22 + 0.62 * noise(4, 4))[..., None], 3, -1)

    def crust(count, warp, gap, cover):
        d, tone = plates(count, warp)
        holes = noise(5, 4)
        # tam, gdzie goraco, szczeliny sa szersze, a miejscami plyt nie ma wcale
        width = gap * (0.35 + 1.5 * step(cover - 0.18, cover + 0.12, holes))
        a = step(width, width + 0.10, d) * (1 - step(cover + 0.04, cover + 0.12, holes))
        rough = noise(32, 5, 0.7)
        rock = 0.030 + 0.075 * rough ** 1.6 + 0.035 * tone
        rgb = np.stack([rock * 1.10, rock * 0.95, rock * 0.90], -1)
        # brzeg plyty jeszcze sie zarzy
        rim = (1 - step(width + 0.03, width + 0.26, d))[..., None] * (0.55 + 0.45 * rough[..., None])
        rgb = rgb + rim * np.array([0.50, 0.075, 0.008])
        return np.concatenate([np.clip(rgb, 0, 1), a[..., None]], -1)

    return dict(lava_flow=flow, lava_pulse=pulse, lava_crust=crust(64, 0.16, 0.07, 0.66), lava_islands=crust(16, 0.24, 0.30, 0.50))

STAGES = """	{
		map gfx/ultra/lava_flow
		glow
		rgbGen wave sin 0.92 0.08 0 0.15
		tcMod scale %(s1)s %(s1)s
		tcMod scroll 0.006 0.010
	}
	{
		map gfx/ultra/lava_pulse
		blendFunc GL_DST_COLOR GL_SRC_COLOR
		glow
		rgbGen identity
		tcMod scale %(s2)s %(s2)s
		tcMod scroll -0.011 0.007
	}
	{
		map gfx/ultra/lava_crust
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		tcMod scale %(s1)s %(s1)s
		tcMod scroll 0.003 0.004
	}
	{
		map gfx/ultra/lava_islands
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen identity
		tcMod scale %(s2)s %(s2)s
		tcMod scroll 0.002 0.005
	}
"""
# powtorzenie oryginalnej tekstury ma ok. 100 jednostek, nasza ma byc duzo wieksza
BIG = STAGES % dict(s1="0.14", s2="0.061")
# mala sadzawka w ciasnym pokoju
SMALL = STAGES % dict(s1="0.30", s2="0.131")
PARMS = """	surfaceparm	nomarks
	surfaceparm	nonsolid
	surfaceparm	nonopaque
	surfaceparm	lava
	surfaceparm	trans
	q3map_nolightmap
	cull	twosided
"""
SHADERS = "".join("%s\n{\n%s%s}\n\n" % (n, PARMS, stages) for n, stages in (
    ("textures/taspir/ore_lightemitting_lavapool", BIG), ("textures/taspir/ore_lightemitting_lavapool2", BIG),
    ("textures/korriban/kor1_lava", SMALL)))
# Mgla jak w oryginale, ale ciemniejsza, zeby lawa i swiatla mialy sie od czego odcinac.
# q3gl2_tonemap: najciemniej, srednia, najjasniej, zakres automatycznej jasnosci (zwykle -8 -1 0 -3 1)
SHADERS += """textures/fogs/taspir1_fog
{
	surfaceparm	nonsolid
	surfaceparm	nonopaque
	surfaceparm	fog
	surfaceparm	trans
	q3map_nolightmap
	q3gl2_tonemap	-8 -1.4 0 -3 1
	fogparms	( 0.60 0.47 0.27 ) 4096.0
}
"""

def preview(t, path):
    """Zlozone tak, jak zrobi to gra: 7 na 7 powtorzen malej warstwy."""
    size = 1024; p = np.arange(size) / size * 3
    def at(name, scale, ox, oy):
        i = ((p * scale + ox) % 1 * N).astype(int); j = ((p * scale + oy) % 1 * N).astype(int)
        return t[name][np.ix_(j, i)]
    r = 0.061 / 0.14
    c = at("lava_flow", 1, 0.1, 0.2); c = np.clip(2 * c * at("lava_pulse", r, 0.3, 0.6), 0, 1)
    for n, s in (("lava_crust", 1), ("lava_islands", r)):
        q = at(n, s, 0.4, 0.7); c = c * (1 - q[..., 3:]) + q[..., :3] * q[..., 3:]
    Image.fromarray((c * 255).astype(np.uint8)).save(path)

def main():
    t = make()
    os.makedirs(ROOT + "/build/ultra", exist_ok=True)
    target = ROOT + "/build/ultra/zZz_ultra_maps.pk3"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as out:
        for name, a in t.items():
            f = io.BytesIO(); Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f, "PNG")
            out.writestr("gfx/ultra/%s.png" % name, f.getvalue())
        out.writestr("shaders/ultra_maps.shader", SHADERS)
    if len(sys.argv) > 1: preview(t, sys.argv[1])
    print(target, os.path.getsize(target))

if __name__ == "__main__":
    main()
