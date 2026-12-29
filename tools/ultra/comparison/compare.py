#!/usr/bin/env python3
"""Pictures of the same scenes in the original game and in Ultra, with characters in the middle of a fight.

compare.py                  Ultra again, the original only when its pictures are missing, then the page
compare.py --original       the original again too
compare.py --only-original  only the original again, then the page
compare.py --installed      Ultra from /Applications, without what is in build/
compare.py --pbr            pictures with just the PBR pack again (only scenes with pbr=True)
compare.py city reactor     only these scenes
compare.py --page           only the page, from the pictures that are already there
compare.py --github         only the page, and copies of the pictures in docs/images (README and the GitHub page)

Result: build/comparison/comparison.html and pairs of pictures in build/comparison/pairs/.
Previous Ultra pictures move to build/comparison/history/ and can be picked on the page.

The original is the game files without mods, with the renderer from 2003. It runs on the engine
from "Jedi Academy Enhanced.app", because the Steam version is 32-bit and macOS does not start it.
Saves and settings of the game stay untouched, everything runs on profiles in build/.
"""
import base64, io, json, math, os, re, shutil, struct, subprocess, sys, time, zipfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
GAME = os.environ.get('GAME_DIR', os.path.expanduser('~/Library/Application Support/JAEnhanced-Rend2'))
OUT = ROOT + '/build/comparison'
ULTRA_APP = '/Applications/Jedi Academy Ultra.app'
ORIG_APP = '/Applications/Jedi Academy Enhanced.app'
PBR_APP = '/Applications/Jedi Academy Rend2.app'   # Rend2 without our changes
SIZE = os.environ.get('SIZE', '2560x1440').split('x')
BURST = 8   # pictures per scene, the one with the most light from sabers and shots is kept

# cam: x y z yaw pitch (positive looks up)
# actors: who, how far in front of the camera, how far to the right, direction relative to the camera (0 = back to it), how far up
SCENES = [
    dict(id='academy', name='Academy, light between the columns', map='academy1',
         cam=(-1000, -500, 690, -130, 0), actors=[]),
    dict(id='reactor', name='Vjun, duel at the reactor', map='vjun3',
         cam=(-10440, -3860, 4150, 62, 0),
         actors=[('luke', 340, 30, -90), ('rebornmaster', 340, 130, 90)]),
    dict(id='city', name='Nar Shaddaa, stormtroopers shooting', map='t2_rogue',
         cam=(1950, -1984, -525, 0, 0),
         actors=[('jedi', 260, -60, -90), ('stormtrooper', 330, 120, 90),
                 ('stormtrooper', 400, 170, 100), ('stormtrooper', 480, 90, 100)]),
    dict(id='tomb', name='Korriban, fight in the tomb', map='kor2',
         cam=(3240, 3032, -2490, 0, 0),
         actors=[('jedi', 260, -80, -90), ('reborn_staff', 260, 40, 90), ('reborn_dual', 340, 90, 120)]),
    dict(id='jungle', name='Yavin, by the water', map='yavin1b',
         cam=(2900, 2954, 400, 6, 0),
         actors=[('jedi', 240, -80, -90), ('reborn', 240, 20, 90)]),
    dict(id='energy', name='Energy column', map='t3_hevil',
         cam=(2960, 2136, 640, 263, 0),
         actors=[('luke', 400, -115, -25), ('tavion_new', 640, -10, 160)]),
    # hostile=True: the enemies see the player and shoot straight at the camera
    dict(id='arena', name='Vjun, stormtroopers shooting at us', map='vjun3', hostile=True, wait=130, shots=20, crop_x=(0.13, 0.80),
         cam=(-8448, -500, 3425, 45, 0),
         actors=[('stormtrooper', 330, -130, 170), ('stormtrooper', 300, 90, 190), ('stormtrooper', 460, -20, 180),
                 ('stormtrooper', 520, 190, 200), ('stormtrooper', 540, -230, 165)]),
    # saber_on=True: the last character stands with the saber on
    dict(id='statue', name="Vjun, Vader's fallen statue", map='vjun3', saber_on=True, wait=200, shots=4,
         cam=(-11080, 40, 3540, 210, 0),
         actors=[('luke', 190, 12, 45, 30)]),
    # pbr=True: a third picture too, just the PBR pack on plain Rend2; crop: only this part of the 2560x1440 picture
    dict(id='floor', name='Academy, floor slabs up close', map='academy1', pbr=True, crop=(980, 1080, 1620, 1440),
         cam=(-1000, -500, 690, -130, 0), actors=[]),
]

COMMON = dict(r_fullscreen=0, r_mode=-1, r_customwidth=SIZE[0], r_customheight=SIZE[1], in_mouse=0,
              com_maxfps=30, cg_fov=80, cg_fovAspectAdjust=0, cg_drawFPS=0, con_notifytime=-1, s_volume=0, s_musicvolume=0,
              cg_autoswitch=0, r_ext_texture_filter_anisotropic=16, r_picmip=0,
              r_texturebits=32, r_lodbias=0, r_dynamicGlow=1, r_screenshotJpegQuality=95, r_gamma=1)
# the highest settings of the original menu
ORIG = dict(cl_renderer='rdcustomsp-vanilla', cg_SFXSabers=0, cg_shadows=1, r_dynamiclight=1, r_subdivisions=4)
# the best that plain Rend2 has
PBR = dict(cl_renderer='rdcustomsp-rend2', r_normalMapping=1, r_specularMapping=1, r_parallaxMapping=1, r_cubeMapping=1, r_hdr=1,
           r_ssao=1, cg_shadows=4, r_dlightMode=2, r_subdivisions=1)
# the sliders for the look stay as the player has them, quality at maximum
ULTRA = dict(cl_renderer='rdcustomsp-rend2', r_renderScale=1, r_ssr=1, r_ssrScale=1, r_ao=1, r_ssao=1, r_aoScale=1,
             r_dlightMode=2, r_dlightShadows=32, cg_shadows=4, r_shadowMapSize=4096, r_shadowFilter=2,
             r_smaa=1, r_smaa_quality=3, r_taa=1, r_normalMapping=1, r_specularMapping=1, r_parallaxMapping=1,
             r_cubeMapping=1, r_hdr=1, r_subdivisions=1)


def place(cam, forward, right, turn, up=0):
    """Where the player has to stand for a character to appear in the given place (64 in front of them)."""
    x, y, z, yaw, _ = cam
    a = math.radians(yaw)
    px = x + forward * math.cos(a) + right * math.sin(a)
    py = y + forward * math.sin(a) - right * math.cos(a)
    b = yaw + turn
    r = math.radians(b)
    return f'setviewpos {px - 64 * math.cos(r):.0f} {py - 64 * math.sin(r):.0f} {z + up:.0f} {b % 360:.0f}'


def write_cfgs(folder, scenes):
    for i, s in enumerate(scenes):
        cam = s['cam']
        o = ['helpusobi 1', 'wait 300', '+use', 'wait 20', '-use', 'wait 200', 'helpusobi 1', 'god', 'notarget', 'give all', 'wait 20', 'weapon 2', 'wait 60',
             'cg_draw2d 0', 'cg_drawGun 0', 'cg_thirdperson 0', 'cg_drawCrosshair 0', 'noclip', 'wait 20']
        for a in s['actors']:
            if a is s['actors'][-1] and s.get('hostile'): o += ['notarget']
            o += [place(cam, *a[1:]), 'wait 10', f'npc spawn {a[0]}' + (' stand' if s.get('saber_on') else ''), 'wait 16']
        if s.get('saber_on'): o += ['wait 24', 'runscript stand saber_on']
        o += [f'setviewpos {cam[0]} {cam[1]} {cam[2]} {cam[3]}', 'wait 10']
        if cam[4]:
            key = '+lookup' if cam[4] > 0 else '+lookdown'
            o += [key, f'wait {abs(cam[4])}', key.replace('+', '-')]
        o += [f"wait {s.get('wait', 60 if s['actors'] else 200)}"]
        n = s.get('shots', BURST) if s['actors'] else 1
        for k in range(n):
            o += [f"screenshot shot_{s['id']}_{k}", 'wait 24']
        nxt = scenes[i + 1] if i + 1 < len(scenes) else None
        o += [f"devmap {nxt['map']}", f"exec cmp_{nxt['id']}.cfg"] if nxt else ['quit']
        open(f"{folder}/cmp_{s['id']}.cfg", 'w').write('\n'.join(o) + '\n')


def running():
    return subprocess.run(['pgrep', '-x', 'ja_enhanced.arm64'], capture_output=True).returncode == 0


def wait_free():
    free, told = 0, False
    while free < 8:
        if running():
            free = 0
            if not told: print('The game is running, waiting for it to end...', flush=True)
            told = True
        else: free += 1
        time.sleep(0.4)


def link(src, dst):
    if os.path.lexists(dst): os.remove(dst)
    os.symlink(src, dst)


def run(kind, scenes, installed):
    T = f'{OUT}/profile-{kind}'; H = T + '/home'
    shutil.rmtree(T, ignore_errors=True)
    os.makedirs(H + '/base'); os.makedirs(H + '/jaenhanced/screenshots')
    app = T + '/Game.app'
    subprocess.run(['cp', '-Rc', dict(ultra=ULTRA_APP, pbr=PBR_APP).get(kind, ORIG_APP), app], check=True)
    for k, v in (('CFBundleIdentifier', 'local.jaenhanced.comparison'), ('CFBundleName', 'Comparison'), ('CFBundleDisplayName', 'Comparison')):
        subprocess.run(['plutil', '-replace', k, '-string', v, app + '/Contents/Info.plist'], check=True)
    if kind == 'ultra':
        for d in ('base', 'jaenhanced'):
            for f in os.listdir(f'{GAME}/{d}'):
                if f.endswith('.pk3'): link(f'{GAME}/{d}/{f}', f'{H}/{d}/{f}')
        shutil.copy(GAME + '/jaenhanced/jaenhanced_sp.cfg', H + '/jaenhanced/')
        if not installed:
            for f in os.listdir(ROOT + '/build/ultra'):
                if re.fullmatch(r'zZz_ultra_\w+\.pk3', f): link(f'{ROOT}/build/ultra/{f}', f'{H}/jaenhanced/{f}')
            subprocess.run(['zsh', '-c', f'. "$0/tools/ultra/lib.sh"; R="$0"; install_into "$1" Comparison local.jaenhanced.comparison', ROOT, app], check=True)
    else:
        for f in ('assets0.pk3', 'assets1.pk3', 'assets2.pk3', 'assets3.pk3'): link(f'{GAME}/base/{f}', f'{H}/base/{f}')
        if kind == 'pbr':
            for f in os.listdir(GAME + '/base'):
                if re.fullmatch(r'assets8_pbr\d\.pk3', f): link(f'{GAME}/base/{f}', f'{H}/base/{f}')
        # the engine knows more weapons than the original and does not load characters without their list; only numbers, no graphics
        with zipfile.ZipFile(GAME + '/jaenhanced/zZz_ja_enhanced.pk3') as src, zipfile.ZipFile(H + '/jaenhanced/zZz_compare_items.pk3', 'w') as z:
            for f in ('ext_data/items.dat', 'ext_data/weapons.dat'): z.writestr(f, src.read(f))
    if kind != 'ultra' or installed:
        subprocess.run(['codesign', '--force', '-s', '-', app], check=True, capture_output=True)
    write_cfgs(H + '/jaenhanced', scenes)
    # game script: the character stands still and turns the saber on
    with zipfile.ZipFile(H + '/jaenhanced/zZz_compare_script.pk3', 'w') as z:
        z.writestr('scripts/saber_on.ibi', b'IBI\0' + struct.pack('<f', 1.57) + b''.join(
            struct.pack('<iiB', 0x1a, 2, 0) + b''.join(struct.pack('<ii', 4, len(x) + 1) + x + b'\0' for x in p)
            for p in ((b'SET_BEHAVIOR_STATE', b'BS_CINEMATIC'), (b'SET_SABERACTIVE', b'true'))))
    args = [app + '/Contents/MacOS/ja_enhanced.arm64', '+set', 'fs_homepath', H, '+set', 'fs_basepath', H]
    # in a file, because the engine reads at most 32 commands from the command line
    with open(H + '/jaenhanced/autoexec_sp.cfg', 'w') as f:
        for k, v in {**COMMON, **dict(ultra=ULTRA, pbr=PBR).get(kind, ORIG)}.items(): f.write(f'seta {k} "{v}"\n')
    args += ['+devmap', scenes[0]['map'], '+exec', f"cmp_{scenes[0]['id']}.cfg"]
    wait_free()
    print(kind, 'start', flush=True)
    with open(T + '/log.txt', 'w') as log:
        p = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=log, stderr=log)
        try: p.wait(150 + 90 * len(scenes))
        except subprocess.TimeoutExpired: p.kill(); print('Did not finish in time, see', T + '/log.txt')
    shots = H + '/jaenhanced/screenshots'
    dst = f'{OUT}/{kind}'
    if kind == 'ultra' and os.path.exists(dst + '/info.json'):
        old = json.load(open(dst + '/info.json'))['date'].replace(':', '').replace(' ', '_')
        if not os.path.exists(f'{OUT}/history/{old}'): shutil.copytree(dst, f'{OUT}/history/{old}')
    os.makedirs(dst, exist_ok=True); os.makedirs(f'{OUT}/series/{kind}', exist_ok=True)
    for s in scenes:
        F = [f'{shots}/{f}' for f in sorted(os.listdir(shots)) if f.startswith(f"shot_{s['id']}_")]
        if not F: print('NO PICTURES', kind, s['id']); continue
        for f in F: shutil.copy(f, f'{OUT}/series/{kind}/')
        best = max(F, key=lambda f: glow(f, *s.get('crop_x', (0, 1)))); shutil.copy(best, f"{dst}/{s['id']}.jpg")
        if s.get('crop'): Image.open(best).crop(s['crop']).save(f"{dst}/{s['id']}.jpg", quality=95)
        print(kind, s['id'], os.path.basename(best), Image.open(best).size)
    git = subprocess.run(['git', '-C', ROOT, 'log', '-1', '--format=%h %s'], capture_output=True, text=True).stdout.strip()
    json.dump(dict(date=time.strftime('%Y-%m-%d %H:%M'), version=git), open(dst + '/info.json', 'w'), ensure_ascii=False)


def glow(path, left=0, right=1):
    """How many bright, strongly colored pixels are in the picture: sabers, shots, sparks. left and right cut off sides where something flickers."""
    im = Image.open(path).convert('HSV').resize((640, 360)).crop((int(640 * left), 0, int(640 * right), 360))
    return sum(1 for h, s, v in im.getdata() if v > 215 and s > 90)


def page():
    os.makedirs(OUT + '/pairs', exist_ok=True)
    font = ImageFont.truetype('/System/Library/Fonts/Helvetica.ttc', 44)
    items = []
    hist = sorted(os.listdir(OUT + '/history')) if os.path.isdir(OUT + '/history') else []
    for s in SCENES:
        a, b = f"original/{s['id']}.jpg", f"ultra/{s['id']}.jpg"
        if not (os.path.exists(f'{OUT}/{a}') and os.path.exists(f'{OUT}/{b}')): continue
        A, B = Image.open(f'{OUT}/{a}').convert('RGB'), Image.open(f'{OUT}/{b}').convert('RGB')
        row = [('ORIGINAL', A), ('ULTRA', B)]
        if os.path.exists(f"{OUT}/pbr/{s['id']}.jpg"): row.insert(1, ('ONLY THE PBR PACK', Image.open(f"{OUT}/pbr/{s['id']}.jpg").convert('RGB')))
        w, h = A.size; P = Image.new('RGB', ((w + 12) * len(row) - 12, h), 'black'); d = ImageDraw.Draw(P)
        for i, (t, im) in enumerate(row):
            P.paste(im.resize((w, h)), (i * (w + 12), 0))
            d.text((i * (w + 12) + 30, h - 80), t, font=font, fill='white', stroke_width=3, stroke_fill='black')
        P.save(f"{OUT}/pairs/{s['id']}.jpg", quality=92)
        items.append(dict(id=s['id'], name=s['name'], pbr=os.path.exists(f"{OUT}/pbr/{s['id']}.jpg"),
                          old=[x for x in hist if os.path.exists(f"{OUT}/history/{x}/{s['id']}.jpg")]))
    # the pictures are inside the page itself, so it can be opened and sent as one file
    pics = {}
    for s in items:
        for p in [f"original/{s['id']}.jpg", f"ultra/{s['id']}.jpg"] + [f"pbr/{s['id']}.jpg"] * s['pbr'] + [f"history/{x}/{s['id']}.jpg" for x in s['old']]:
            b = io.BytesIO(); Image.open(f'{OUT}/{p}').convert('RGB').resize((1920, 1080), Image.LANCZOS).save(b, 'JPEG', quality=86)
            pics[p] = 'data:image/jpeg;base64,' + base64.b64encode(b.getvalue()).decode()
    info = json.load(open(OUT + '/ultra/info.json')) if os.path.exists(OUT + '/ultra/info.json') else {}
    html = open(os.path.dirname(os.path.abspath(__file__)) + '/page.html').read()
    html = html.replace('/*DATA*/', 'const SCENES=' + json.dumps(items, ensure_ascii=False) + ',INFO=' + json.dumps(info, ensure_ascii=False) + ',IMG=' + json.dumps(pics) + ';')
    open(OUT + '/comparison.html', 'w').write(html); print(OUT + '/comparison.html')


def github():
    d = ROOT + '/docs/images'; os.makedirs(d, exist_ok=True)
    for s in SCENES:
        for kind in ('original', 'pbr', 'ultra'):
            if kind == 'pbr' and not s.get('pbr'): continue
            im = Image.open(f"{OUT}/{kind}/{s['id']}.jpg").convert('RGB').resize((1920, 1080), Image.LANCZOS)
            im.save(f"{d}/{s['id']}-{kind}.jpg", quality=86, optimize=True)
    print(d)


def main():
    opts = {a for a in sys.argv[1:] if a.startswith('--')}; names = [a for a in sys.argv[1:] if not a.startswith('--')]
    bad = opts - {'--original', '--installed', '--page', '--only-original', '--github', '--pbr'} | set(names) - {s['id'] for s in SCENES}
    if bad: sys.exit(f'Unknown: {" ".join(sorted(bad))}\n' + __doc__)
    scenes = [s for s in SCENES if not names or s['id'] in names]
    if not opts & {'--page', '--github'}:
        full = opts & {'--original', '--only-original'}
        missing = [s for s in scenes if full or not os.path.exists(f"{OUT}/original/{s['id']}.jpg")]
        if missing: run('original', missing, True)
        extra = [s for s in scenes if s.get('pbr') and ('--pbr' in opts or not os.path.exists(f"{OUT}/pbr/{s['id']}.jpg"))]
        if extra: run('pbr', extra, True)
        if not opts & {'--only-original', '--pbr'}: run('ultra', scenes, '--installed' in opts)
    page()
    if '--github' in opts: github()


if __name__ == '__main__': main()
