import json, os, shutil, sys
T = os.environ['TEMP']; src = T + '/bench_mj2'; variant = sys.argv[1]; dst = T + '/vol_' + variant
shutil.rmtree(dst, ignore_errors=True); os.makedirs(dst + '/Scenes'); shutil.copy(src + '/project.json', dst)
s = json.load(open(src + '/Scenes/Main.scene.json', encoding='utf8'))
tr = lambda p, sc=(1, 1, 1), r=(0, 0, 0): {"pos": list(p), "rot": list(r), "scale": list(sc)}
def box(n, p, sc, c=(0.55, 0.5, 0.45)):
    return {"name": n, "tags": [], "transform": tr(p, sc), "mesh": {"castShadow": True, "receiveShadow": True, "color": list(c), "metallic": 0, "roughness": 0.85, "opacity": 1, "shape": 0, "model": "", "node": -1, "texture": ""}}
E = [box('Floor', (0, -0.1, 0), (8.4, .2, 10.4), (.4, .3, .22)), box('Ceil', (0, 4.1, 0), (8.4, .2, 10.4)), box('Back', (0, 2, -5.1), (8.4, 4.4, .2)), box('Front', (0, 2, 5.1), (8.4, 4.4, .2)), box('Right', (4.1, 2, 0), (.2, 4.4, 10.4))]
# parede esquerda com janela (z -2.4..-0.8, y 1.2..3.0) e tres frestas verticais (z 0.6.., 0.12 m)
x = -4.1
def wall(z0, z1, y0, y1): E.append(box('Left', (x, (y0 + y1) / 2, (z0 + z1) / 2), (.2, y1 - y0, z1 - z0)))
wall(-5.2, -2.4, -.2, 4.2); wall(-2.4, -0.8, -.2, 1.2); wall(-2.4, -0.8, 3.0, 4.2)
zs = [-0.8, 0.6, 1.0, 1.4, 5.2]
wall(-0.8, 0.6, -.2, 4.2)
for k in range(3):
    a = 0.6 + k * 0.4
    wall(a, a + .12, -.2, 1.0); wall(a, a + .12, 3.2, 4.2); wall(a + .12, a + .4, -.2, 4.2)
wall(1.8, 5.2, -.2, 4.2)
E += [box('BarV', (x, 2.1, -1.6), (.08, 1.8, .08), (.2, .2, .2)), box('BarH', (x, 2.1, -1.6), (.08, .08, 1.6), (.2, .2, .2)), box('Table', (0.2, .45, -1.8), (1.2, .9, 1.2), (.35, .2, .12))]
sun = {"ambient": [.05, .055, .07], "azimuth": float(os.environ.get('AZ', '100')), "castShadow": True, "color": [1, .9, .7, 1], "dayHours": 24, "dynamic": False, "elevation": 32, "intensity": 2.6, "secondsPerHour": 60, "skyKeys": []}
R = s['render']['lighting']
for k in list(R):
    if k.startswith('vol') or k.startswith('tyndall'): del R[k]
R['rtShadows'] = False
if variant in ('global', 'dust'): R['volumetric'] = True
if variant == 'dust': R['volDust'] = 0.8; R['volDustScale'] = 0.4
if variant == 'old': R['tyndall'] = True
if variant == 'window':
    E.append({"name": "Light Window", "tags": [], "transform": tr((x, 2.1, -1.6), (1, 1, 1), (0, 90, 0)), "lightWindow": {"width": 1.6, "height": 1.8, "vol": json.loads(os.environ.get('WV', '{}'))}})
if variant in ('spot', 'spotoff'):
    sun['intensity'] = 0.0
    E.append({"name": "Spot", "tags": [], "transform": tr((1.5, 3.8, -2.5)), "light": {"type": 2, "color": [1, .75, .45], "intensity": 25, "range": 8, "direction": [-.25, -1, 0], "castShadow": True, "innerAngle": .3, "outerAngle": .42, "volMode": 2, "vol": {"intensity": 1, "density": .06, "anisotropy": .3, "distance": 0}}})
    E.append({"name": "Point", "tags": [], "transform": tr((-2.2, 1.6, -3.0)), "light": {"type": 1, "color": [.4, .6, 1], "intensity": 3, "range": 5, "direction": [0, -1, 0], "castShadow": True, "volMode": 2, "vol": {"intensity": 1, "density": .05, "anisotropy": 0, "distance": 0}}})
if variant == 'spotoff':
    for e in E:
        if 'light' in e: e['light']['volMode'] = 0
if variant == 'gi':
    for e in E:
        if e['name'] == 'Back': e['mesh']['color'] = [.75, .72, .68]
        if e['name'] == 'Right': e['mesh']['color'] = [.7, .08, .05]
        if e['name'] == 'Floor': e['mesh']['color'] = [.6, .56, .5]
    E.append(box('Box2', (2.2, .6, -3.2), (1.2, 1.2, 1.2), (.8, .8, .8))); E.append(box('Shelf', (-1.5, 1.4, -4.8), (2.2, .1, .5), (.8, .8, .8)))
    sun['ambient'] = [.22, .25, .32]; sun['intensity'] = 4.0
E.append({"name": "Global Light", "tags": [], "transform": tr((0, 6, 0)), "globalLight": sun})
cam = next(e for e in s['entities'] if 'camera' in e)
cam['transform'] = tr((1.9, 1.7, 4.6), (1, 1, 1), (-2, 18, 0)); cam['camera']['fov'] = 65; E.append(cam)
s['entities'] = E; s['assets'] = []
json.dump(s, open(dst + '/Scenes/Main.scene.json', 'w', encoding='utf8'))
print(dst, {k: R[k] for k in ('rtGi', 'rtReflections', 'rtAo', 'ssao', 'rayTracing', 'shadowDistance', 'bloom') if k in R})
