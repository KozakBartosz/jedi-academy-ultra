"""Makes zZz_ultra_effects.pk3: our look of the Force powers and the bowcaster.

effects.py -> build/ultra/zZz_ultra_effects.pk3
- the bowcaster is green again, with the effects of the original game (a mod had made it red),
- Force lightning is violet as in Jedi Outcast, with more thin arcs and light where it touches something,
- Protect, Absorb, Rage and electric shocks are a thin light around the body (Aura in generic.glsl),
- Heal has no blue cloud.
The game takes effects/ultra/<name>.efx instead of effects/<name>.efx, cvar cg_ultraEffects 0 turns it off.
Needs pillow and numpy.
"""
import io, os, re, zipfile
import numpy as np
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.."))
GAME_DIR = os.environ.get("GAME_DIR", os.path.expanduser("~/Library/Application Support/JAEnhanced-Rend2"))
OUT = ROOT + "/build/ultra/zZz_ultra_effects.pk3"

BOLT, FLASH, GLOW, SPARK = "gfx/ultra/bolt", "gfx/ultra/lightning_flash", "gfx/effects/whiteGlow", "gfx/misc/spark"
GREEN_FLASH = "gfx/ultra/green_flash"  # the mod made gfx/effects/greenFrontFlash red
VIOLET = "0.5 0.2 1"
GROW = "useModel useBBox usePhysics"  # for lightning these mean: thinner to the end, branches, grows from the hand
FAR = 131072  # how far a trace goes, "org2isOffset" moves its end


def block(kind, **keys):
    """One part of an effect. A tuple is a group: start, end and flags, or a list of names."""
    text = [kind, "{"]
    for key, value in keys.items():
        if isinstance(value, dict):
            text += ["\t" + key, "\t{"] + [f"\t\t{k}\t{v}" for k, v in value.items()] + ["\t}"]
        elif isinstance(value, list):
            text += ["\t" + key, "\t["] + ["\t\t" + v for v in value] + ["\t]"]
        else:
            text.append(f"\t{key}\t{value}")
    return "\n".join(text + ["}", ""])


def fade(start, end=0):
    return dict(start=start, end=end, flags="linear")


def bolt(count, life, size, end, chaos, **keys):
    """Many of them live at once: the game starts the effect again in every frame."""
    return block("Electricity", count=count, life=life, bounce=chaos, size=fade(size, end), shaders=[BOLT], **keys)


def traced(side, up):
    """Ends on the first wall, within this many units to each side per unit of the way."""
    y, z = int(side * FAR), int(up * FAR)
    return dict(spawnflags="org2fromTrace org2isOffset", origin2=f"0 {-y} {-z} 0 {y} {z}")


def particle(life, size, shader, alpha=None, rgb=None, **keys):
    if rgb:
        keys["rgb"] = dict(start=rgb)
    if alpha:
        keys["alpha"] = fade(alpha)
    return block("Particle", life=life, rotation="0 360", size=size if isinstance(size, dict) else dict(start=size),
                 shaders=[shader], **keys)


def light(life, size, rgb=VIOLET, **keys):
    return block("Light", life=life, rgb=dict(start=rgb), size=dict(start=size), **keys)


HAND = (
    # short arcs that jump off the hand
    bolt("0 1", "50 90", "1.0 1.8", "0.5", "0.8 1.8", flags="useModel", origin="0 -2 -2 0 2 2",
         origin2="8 -16 -14 36 16 16")
    + particle("35", "4 8", FLASH, alpha="0.4 0.7")
    + particle("50", "14 20", GLOW, alpha="0.06 0.1", rgb=VIOLET)
    + light("50", "60 95", origin="6 0 0"))

EFFECTS = {
    # Force lightning level 1 and 2: one strong bolt and thin ones around it, all the way to the wall
    "force/lightning": (
        bolt("1", "75", "3.5 6.5", "1", "0.8 2.0", flags=GROW, spawnflags="org2fromTrace")
        + bolt("1 2", "45 80", "1.2 2.2", "0.6", "0.9 2.2", flags=GROW, **traced(0.05, 0.04))
        + HAND),
    # level 3: a fan of bolts as in the original, plus thin ones that end on walls
    "force/lightningwide": (
        bolt("1 2", "50 65", "3 6", "1", "0.8 2.0", flags=GROW, origin2="500 -340 -20 524 340 40")
        + bolt("1", "45 85", "1.2 2.2", "0.6", "0.9 2.2", flags=GROW, origin2="180 -190 -60 420 190 90")
        + bolt("1", "45 80", "1.2 2.4", "0.6", "0.9 2.2", flags=GROW, **traced(0.5, 0.14))
        + HAND),
    # a saber catches the lightning: only the hand, CG_LightningGrab draws the bolts to the blade
    "force/lightning_hand": HAND,
    # where an arc touches somebody, see CG_LightningGrab
    "force/lightning_touch": (
        particle("50 70", "3 6", FLASH)
        + particle("80 110", "9 14", GLOW, alpha="0.2 0.3", rgb=VIOLET)
        + block("Tail", count="0 1", life="150 300", flags="usePhysics", bounce="0.2 0.4",
                velocity="20 -90 -60 110 90 110", gravity="-500 -350", rgb=fade("0.85 0.7 1", VIOLET),
                alpha=fade("1"), size=dict(start="0.25 0.5"), length=fade("3 7", "1"), shaders=[SPARK])
        + light("60", "45 60")),
    # a few embers, the glow itself is the aura
    "force/rage2": "repeatDelay\t300\n\n" + particle(
        "500 900", fade("0.5 0.9", "0.1"), GLOW, alpha="0.6 0.9", count="1 2", delay="0 300",
        spawnflags="absoluteVel", origin="-10 -10 -18 10 10 14", velocity="-6 -6 14 6 6 34",
        rgb="1 0.25 0.05"),
    # nothing to see, the game still starts and stops it
    "force/heal2": "repeatDelay\t300\n\n" + particle("1", "0", GLOW, alpha="0"),
}


def aura(kind):
    # a little bigger than the body, so it does not flicker with it
    return f"""gfx/ultra/aura_{kind}
{{
	deformvertexes	bulge	0 0.35 0
	{{
		map $whiteimage
		blendFunc GL_ONE GL_ONE
		rgbGen entity
		alphaGen entity
		glow
		aura {kind}
	}}
}}
"""


def sprite(name):
    return f"""{name}
{{
	cull	twosided
	{{
		map {name}
		blendFunc GL_ONE GL_ONE
		glow
		rgbGen vertex
	}}
}}
"""


SHADERS = "\n".join([aura(k) for k in ("protect", "absorb", "rage", "electric")] + [sprite(BOLT), sprite(FLASH), sprite(GREEN_FLASH)])


def bolt_picture(width=128, height=256):
    """A thin crooked line with a violet glow, black at both sides. The top fits the bottom."""
    t = np.arange(height) / height * 2 * np.pi
    middle = 0.5 + 0.035 * np.sin(t + 0.5) + 0.03 * np.sin(3 * t + 2) + 0.018 * np.sin(7 * t) + 0.01 * np.sin(17 * t + 1)
    x = (np.arange(width) + 0.5) / width
    d = np.abs(x[None, :] - middle[:, None])
    core = np.exp(-(d / 0.022) ** 2)[..., None]
    near = np.exp(-(d / 0.06) ** 1.6)[..., None]
    halo = np.exp(-(d / 0.17) ** 1.4)[..., None] * np.clip((0.5 - np.abs(x - 0.5)) / 0.15, 0, 1)[None, :, None]
    # the colours of the bolt in Outcast
    picture = core * np.array([1, .96, 1]) + near * np.array([.62, .34, 1]) * .8 + halo * np.array([.32, .04, .62]) * .75
    return Image.fromarray((np.clip(picture, 0, 1) * 255).astype(np.uint8))


def violet(picture):
    """The flash of the original, a little more violet."""
    p = np.asarray(picture.convert("RGB")).astype(float) / 255
    grey = p.mean(axis=2, keepdims=True)
    # white stays white, only the darker edge gets the colour
    tint = np.array([.78, .5, 1.25]) * (1 - grey) + grey
    return Image.fromarray((np.clip(p * tint, 0, 1) * 255).astype(np.uint8))


def png(picture):
    data = io.BytesIO()
    picture.save(data, "PNG")
    return data.getvalue()


def main():
    original = zipfile.ZipFile(GAME_DIR + "/base/assets1.pk3")
    files = {f"effects/ultra/{name}.efx": text for name, text in EFFECTS.items()}
    for name in original.namelist():
        low = name.lower()
        if low.startswith("effects/bowcaster/") and low.endswith(".efx"):
            text = original.read(name).decode("latin1")
            files["effects/ultra/" + low[len("effects/"):]] = re.sub("gfx/effects/greenfrontflash", GREEN_FLASH, text, flags=re.I)
        elif low == "gfx/effects/greenfrontflash.jpg":
            files[GREEN_FLASH + ".jpg"] = original.read(name)
        elif low == "gfx/misc/lightningflash.jpg":
            files[FLASH + ".png"] = png(violet(Image.open(io.BytesIO(original.read(name)))))
    files[BOLT + ".png"] = png(bolt_picture())
    files["shaders/ultra_effects.shader"] = SHADERS
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED) as pack:
        for name, data in sorted(files.items()):
            pack.writestr(name, data)
    print(f"{OUT}: {len(files)} files")


if __name__ == "__main__":
    main()
