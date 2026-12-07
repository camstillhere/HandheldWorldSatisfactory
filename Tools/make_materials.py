"""Creates the HandheldWorld materials (M_MiniColored, M_MiniHolo, M_MiniView) in the plugin content."""
import unreal

ROOT = "/HandheldWorld/Materials"

def setp(obj, name, value):
    """set_editor_property that logs instead of aborting when a property name differs in this engine version."""
    try:
        obj.set_editor_property(name, value)
    except Exception as ex:  # noqa: BLE001
        unreal.log_warning(f"MAKE_MATERIALS_SKIPPED {type(obj).__name__}.{name}: {ex}")


mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def new_material(name):
    full = f"{ROOT}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    mat = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError(f"could not create {full} (is the plugin content root mounted?)")
    # Needed so the material can be used on instanced static mesh components in a cooked build.
    setp(mat, "used_with_instanced_static_meshes", True)
    setp(mat, "used_with_static_lighting", False)
    return mat


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def link(a, b, b_in, a_out=""):
    mel.connect_material_expressions(a, a_out, b, b_in)


# ----------------------------------------------------------------------------------------
# M_MiniColored: colour from per-instance custom data
# ----------------------------------------------------------------------------------------
m = new_material("M_MiniColored")
chan = []
for i in range(3):
    e = expr(m, unreal.MaterialExpressionPerInstanceCustomData, -900, i * 120)
    setp(e, "data_index", i)
    setp(e, "const_default", 0.5)
    chan.append(e)
rg = expr(m, unreal.MaterialExpressionAppendVector, -600, 0)
link(chan[0], rg, "A")
link(chan[1], rg, "B")
rgb = expr(m, unreal.MaterialExpressionAppendVector, -400, 60)
link(rg, rgb, "A")
link(chan[2], rgb, "B")
mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = expr(m, unreal.MaterialExpressionConstant, -400, 260)
setp(rough, "r", 0.9)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)

# ----------------------------------------------------------------------------------------
# M_MiniHolo: Matrix green, additive, unlit
# ----------------------------------------------------------------------------------------
h = new_material("M_MiniHolo")
setp(h, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
setp(h, "blend_mode", unreal.BlendMode.BLEND_OPAQUE)
setp(h, "two_sided", True)

tint = expr(h, unreal.MaterialExpressionVectorParameter, -1200, -200)
setp(tint, "parameter_name", "Tint")
setp(tint, "default_value", unreal.LinearColor(0.1, 0.65, 1.0, 1.0))

glitch = expr(h, unreal.MaterialExpressionScalarParameter, -1200, 100)
setp(glitch, "parameter_name", "Glitch")
setp(glitch, "default_value", 0.0)

# Fresnel rim light
fres = expr(h, unreal.MaterialExpressionFresnel, -1200, -20)
setp(fres, "exponent", 2.5)

# Scanlines: sin(worldZ * k + time * speed)
wp = expr(h, unreal.MaterialExpressionWorldPosition, -1200, 300)
zmask = expr(h, unreal.MaterialExpressionComponentMask, -1000, 300)
setp(zmask, "r", False)
setp(zmask, "g", False)
setp(zmask, "b", True)
link(wp, zmask, "")
k = expr(h, unreal.MaterialExpressionConstant, -1000, 400)
setp(k, "r", 0.6)
zk = expr(h, unreal.MaterialExpressionMultiply, -800, 320)
link(zmask, zk, "A")
link(k, zk, "B")
tm = expr(h, unreal.MaterialExpressionTime, -1000, 500)
sp = expr(h, unreal.MaterialExpressionConstant, -1000, 580)
setp(sp, "r", 6.0)
ts = expr(h, unreal.MaterialExpressionMultiply, -800, 520)
link(tm, ts, "A")
link(sp, ts, "B")
sum_ = expr(h, unreal.MaterialExpressionAdd, -600, 420)
link(zk, sum_, "A")
link(ts, sum_, "B")
sine = expr(h, unreal.MaterialExpressionSine, -450, 420)
link(sum_, sine, "")
half = expr(h, unreal.MaterialExpressionConstant, -450, 520)
setp(half, "r", 0.5)
sm = expr(h, unreal.MaterialExpressionMultiply, -300, 420)
link(sine, sm, "A")
link(half, sm, "B")
sa = expr(h, unreal.MaterialExpressionAdd, -150, 420)
link(sm, sa, "A")
link(half, sa, "B")  # 0..1 scanline

# brightness = 0.35 + 0.65*scanline + 1.5*fresnel, flickered by Glitch
base = expr(h, unreal.MaterialExpressionConstant, -300, 120)
setp(base, "r", 0.10)
sc = expr(h, unreal.MaterialExpressionMultiply, -100, 300)
link(sa, sc, "A")
c065 = expr(h, unreal.MaterialExpressionConstant, -300, 220)
setp(c065, "r", 0.22)
link(c065, sc, "B")
b1 = expr(h, unreal.MaterialExpressionAdd, 50, 200)
link(base, b1, "A")
link(sc, b1, "B")
fscale = expr(h, unreal.MaterialExpressionConstant, -900, 60)
setp(fscale, "r", 0.6)
fm = expr(h, unreal.MaterialExpressionMultiply, -700, 0)
link(fres, fm, "A")
link(fscale, fm, "B")
b2 = expr(h, unreal.MaterialExpressionAdd, 200, 150)
link(b1, b2, "A")
link(fm, b2, "B")

# Glitch: fast flicker term  (sin(time*90) squared) added in proportion to Glitch
fast = expr(h, unreal.MaterialExpressionConstant, -1000, 700)
setp(fast, "r", 90.0)
tf = expr(h, unreal.MaterialExpressionMultiply, -800, 680)
link(tm, tf, "A")
link(fast, tf, "B")
sf = expr(h, unreal.MaterialExpressionSine, -650, 680)
link(tf, sf, "")
sq = expr(h, unreal.MaterialExpressionMultiply, -500, 680)
link(sf, sq, "A")
link(sf, sq, "B")
gl = expr(h, unreal.MaterialExpressionMultiply, -350, 640)
link(sq, gl, "A")
link(glitch, gl, "B")
gscale = expr(h, unreal.MaterialExpressionConstant, -350, 740)
setp(gscale, "r", 1.0)
gl2 = expr(h, unreal.MaterialExpressionMultiply, -200, 680)
link(gl, gl2, "A")
link(gscale, gl2, "B")
b3 = expr(h, unreal.MaterialExpressionAdd, 350, 200)
link(b2, b3, "A")
link(gl2, b3, "B")

emis = expr(h, unreal.MaterialExpressionMultiply, 500, 100)
link(tint, emis, "A")
link(b3, emis, "B")
mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(h)
unreal.EditorAssetLibrary.save_loaded_asset(h)


# M_MiniView: scene capture on a disc; params View, Holo, Glitch, Tint, Brightness.
# UVs come from local position (plane +-50 uu): image right = +Y, up = +X.
v = new_material("M_MiniView")
setp(v, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
setp(v, "blend_mode", unreal.BlendMode.BLEND_MASKED)
setp(v, "two_sided", True)
setp(v, "opacity_mask_clip_value", 0.5)

try:
    lp = expr(v, unreal.MaterialExpressionLocalPosition, -1800, 0)
    unreal.log("MAKE_MATERIALS: using LocalPosition node")
except Exception as ex:  # noqa: BLE001
    unreal.log_warning(f"MAKE_MATERIALS: no LocalPosition node ({ex}); falling back to TransformPosition")
    wpn = expr(v, unreal.MaterialExpressionWorldPosition, -2000, 0)
    lp = expr(v, unreal.MaterialExpressionTransformPosition, -1800, 0)
    setp(lp, "transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORM_POSSOURCE_WORLD)
    setp(lp, "transform_type", unreal.MaterialPositionTransformSource.TRANSFORM_POSSOURCE_LOCAL)
    link(wpn, lp, "")

def mask1(src, ch, x, y):
    m = expr(v, unreal.MaterialExpressionComponentMask, x, y)
    setp(m, "r", ch == 0); setp(m, "g", ch == 1); setp(m, "b", ch == 2)
    link(src, m, "")
    return m

def const(val, x, y):
    c = expr(v, unreal.MaterialExpressionConstant, x, y)
    setp(c, "r", val)
    return c

def mul(a, b, x, y):
    m = expr(v, unreal.MaterialExpressionMultiply, x, y)
    link(a, m, "A"); link(b, m, "B")
    return m

def add_(a, b, x, y):
    m = expr(v, unreal.MaterialExpressionAdd, x, y)
    link(a, m, "A"); link(b, m, "B")
    return m

def sub(a, b, x, y):
    m = expr(v, unreal.MaterialExpressionSubtract, x, y)
    link(a, m, "A"); link(b, m, "B")
    return m

mx = mask1(lp, 0, -1600, -100)   # local X
my = mask1(lp, 1, -1600, 100)    # local Y

# uv: u = y/100 + 0.5 ; v = 0.5 - x/100
u0 = add_(mul(my, const(0.01, -1500, 220), -1400, 100), const(0.5, -1500, 300), -1250, 100)
v0 = sub(const(0.5, -1400, -250), mul(mx, const(0.01, -1500, -180), -1400, -100), -1250, -100)

# circular mask: ((x^2 + y^2) * 0.0001) < 0.25
r2 = mul(add_(mul(mx, mx, -1400, -400), mul(my, my, -1400, -330), -1250, -360), const(0.0001, -1400, -280), -1100, -360)
clip = expr(v, unreal.MaterialExpressionSaturate, -700, -360)
link(mul(sub(const(0.25, -1100, -460), r2, -900, -400), const(1000.0, -1100, -520), -800, -400), clip, "")

# glitch: shift u by sin(v*60 + time*40) * Glitch * 0.04, in bands
tm2 = expr(v, unreal.MaterialExpressionTime, -1250, 500)
gl = expr(v, unreal.MaterialExpressionScalarParameter, -1250, 650)
setp(gl, "parameter_name", "Glitch"); setp(gl, "default_value", 0.0)
band = expr(v, unreal.MaterialExpressionSine, -900, 520)
link(add_(mul(v0, const(60.0, -1250, 560), -1100, 520), mul(tm2, const(40.0, -1250, 600), -1100, 600), -1000, 540), band, "")
shift = mul(mul(band, gl, -750, 560), const(0.04, -750, 640), -600, 580)
u1 = add_(u0, shift, -450, 100)
uv = expr(v, unreal.MaterialExpressionAppendVector, -300, 0)
link(u1, uv, "A"); link(v0, uv, "B")

tex = expr(v, unreal.MaterialExpressionTextureSampleParameter2D, 0, 0)
setp(tex, "parameter_name", "View")
link(uv, tex, "Coordinates")
rgb_out = tex

dtex = expr(v, unreal.MaterialExpressionTextureSampleParameter2D, 0, -500)
setp(dtex, "parameter_name", "Depth")
link(uv, dtex, "Coordinates")
dep = mask1(dtex, 0, 200, -500)
camh = expr(v, unreal.MaterialExpressionScalarParameter, 200, -650)
setp(camh, "parameter_name", "CamHeight"); setp(camh, "default_value", 50000.0)
lvl = expr(v, unreal.MaterialExpressionScalarParameter, 200, -750)
setp(lvl, "parameter_name", "Level"); setp(lvl, "default_value", -10000000.0)
rel = sub(camh, dep, 400, -600)
hm = expr(v, unreal.MaterialExpressionSaturate, 800, -600)
link(add_(mul(sub(rel, lvl, 500, -650), const(0.05, 500, -720), 650, -650), const(0.5, 650, -720), 750, -650), hm, "")
mn = expr(v, unreal.MaterialExpressionMin, 1000, -500)
link(clip, mn, "A"); link(hm, mn, "B")
mz = mask1(lp, 2, 1000, -900)
cull = expr(v, unreal.MaterialExpressionScalarParameter, 1000, -1000)
setp(cull, "parameter_name", "Cull"); setp(cull, "default_value", 0.0)
keep = expr(v, unreal.MaterialExpressionSaturate, 1300, -900)
link(sub(const(1.0, 1000, -1100), mul(mul(mz, cull, 1100, -900), const(100.0, 1100, -1000), 1200, -900), 1250, -950), keep, "")
mn2 = expr(v, unreal.MaterialExpressionMin, 1500, -600)
link(mn, mn2, "A"); link(keep, mn2, "B")
mel.connect_material_property(mn2, "", unreal.MaterialProperty.MP_OPACITY_MASK)

# hologram colour: Tint * (0.15 + luminance*1.2) * (0.85 + 0.15*scanline)
lumk = expr(v, unreal.MaterialExpressionConstant3Vector, 0, 250)
setp(lumk, "constant", unreal.LinearColor(0.30, 0.59, 0.11, 0.0))
lum = expr(v, unreal.MaterialExpressionDotProduct, 200, 250)
link(rgb_out, lum, "A"); link(lumk, lum, "B")
scan = expr(v, unreal.MaterialExpressionSine, 200, 450)
link(add_(mul(v0, const(300.0, 0, 480), 0, 450), mul(tm2, const(4.0, 0, 530), 0, 520), 100, 480), scan, "")
scanf = add_(mul(scan, const(0.15, 100, 560), 250, 520), const(0.85, 100, 600), 350, 540)
lumf = add_(mul(lum, const(1.2, 200, 330), 350, 300), const(0.15, 200, 380), 480, 330)
tint = expr(v, unreal.MaterialExpressionVectorParameter, 300, 150)
setp(tint, "parameter_name", "Tint"); setp(tint, "default_value", unreal.LinearColor(0.05, 1.0, 0.18, 1.0))
def lum_at(du, dv, x, y):
    off = expr(v, unreal.MaterialExpressionConstant2Vector, x, y)
    setp(off, "r", du); setp(off, "g", dv)
    t = expr(v, unreal.MaterialExpressionTextureSampleParameter2D, x + 150, y)
    setp(t, "parameter_name", "View")
    link(add_(uv, off, x + 80, y), t, "Coordinates")
    d = expr(v, unreal.MaterialExpressionDotProduct, x + 300, y)
    link(t, d, "A"); link(lumk, d, "B")
    return d

lr = lum_at(0.003, 0.0, -400, 1200)
ll = lum_at(-0.003, 0.0, -400, 1400)
lu = lum_at(0.0, 0.003, -400, 1600)
ld = lum_at(0.0, -0.003, -400, 1800)
ex = expr(v, unreal.MaterialExpressionAbs, 100, 1250); link(sub(lr, ll, 0, 1250), ex, "")
ey = expr(v, unreal.MaterialExpressionAbs, 100, 1650); link(sub(lu, ld, 0, 1650), ey, "")
edge = expr(v, unreal.MaterialExpressionSaturate, 400, 1450)
link(mul(add_(ex, ey, 250, 1450), const(7.0, 250, 1550), 330, 1450), edge, "")
edgec = expr(v, unreal.MaterialExpressionVectorParameter, 400, 1600)
setp(edgec, "parameter_name", "EdgeColor"); setp(edgec, "default_value", unreal.LinearColor(0.55, 0.95, 1.0, 1.0))
holo_col = add_(mul(mul(tint, lumf, 650, 250), scanf, 800, 300), mul(mul(edgec, edge, 600, 1500), const(1.6, 600, 1600), 700, 1500), 900, 300)
holo = expr(v, unreal.MaterialExpressionScalarParameter, 650, 80)
setp(holo, "parameter_name", "Holo"); setp(holo, "default_value", 0.0)
mix = expr(v, unreal.MaterialExpressionLinearInterpolate, 950, 150)
link(rgb_out, mix, "A"); link(holo_col, mix, "B"); link(holo, mix, "Alpha")
bright = expr(v, unreal.MaterialExpressionScalarParameter, 950, 330)
setp(bright, "parameter_name", "Brightness"); setp(bright, "default_value", 1.0)
final = mul(mix, bright, 1150, 200)
mel.connect_material_property(final, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(v)
unreal.EditorAssetLibrary.save_loaded_asset(v)

unreal.log("MAKE_MATERIALS_DONE: " + ", ".join(unreal.EditorAssetLibrary.list_assets(ROOT)))


# M_MiniBase: lit metal/ceramic with an etched lattice. Params BaseColor, EtchColor, EtchAmount, Metal, TilesU, TilesV.
b = new_material("M_MiniBase")
setp(b, "blend_mode", unreal.BlendMode.BLEND_MASKED)
setp(b, "two_sided", True)

def bp(name, val, x, y):
    p = expr(b, unreal.MaterialExpressionScalarParameter, x, y)
    setp(p, "parameter_name", name); setp(p, "default_value", val)
    return p

def bc(name, col, x, y):
    p = expr(b, unreal.MaterialExpressionVectorParameter, x, y)
    setp(p, "parameter_name", name); setp(p, "default_value", col)
    return p

def bm(a, c, x, y, cls=unreal.MaterialExpressionMultiply):
    n = expr(b, cls, x, y)
    link(a, n, "A"); link(c, n, "B")
    return n

tc = expr(b, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
cu = expr(b, unreal.MaterialExpressionComponentMask, -1200, -60)
setp(cu, "r", True); setp(cu, "g", False); setp(cu, "b", False)
link(tc, cu, "")
cv = expr(b, unreal.MaterialExpressionComponentMask, -1200, 60)
setp(cv, "r", False); setp(cv, "g", True); setp(cv, "b", False)
link(tc, cv, "")
tu = bp("TilesU", 12.0, -1200, -200)
tv = bp("TilesV", 3.0, -1200, 200)
half = expr(b, unreal.MaterialExpressionConstant, -1000, 300)
setp(half, "r", 0.5)

def tri(src, tiles, y):
    f = expr(b, unreal.MaterialExpressionFrac, -800, y)
    link(bm(src, tiles, -950, y), f, "")
    a = expr(b, unreal.MaterialExpressionAbs, -650, y)
    link(bm(f, half, -750, y, unreal.MaterialExpressionSubtract), a, "")
    return a

d = bm(tri(cu, tu, -100), tri(cv, tv, 100), -500, 0, unreal.MaterialExpressionAdd)
lim = expr(b, unreal.MaterialExpressionConstant, -500, -150)
setp(lim, "r", 0.34)
sharp = expr(b, unreal.MaterialExpressionConstant, -350, -150)
setp(sharp, "r", 14.0)
sat = expr(b, unreal.MaterialExpressionSaturate, -150, 0)
link(bm(bm(lim, d, -420, -50, unreal.MaterialExpressionSubtract), sharp, -280, -50), sat, "")
amt = bp("EtchAmount", 1.0, -150, 160)
mask = bm(sat, amt, 0, 0)

col = expr(b, unreal.MaterialExpressionLinearInterpolate, 300, 0)
link(bc("BaseColor", unreal.LinearColor(0.55, 0.32, 0.12, 1.0), 0, -250), col, "A")
link(bc("EtchColor", unreal.LinearColor(0.15, 0.07, 0.03, 1.0), 0, -120), col, "B")
link(mask, col, "Alpha")
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(bp("Metal", 0.8, 300, 200), "", unreal.MaterialProperty.MP_METALLIC)
rl = expr(b, unreal.MaterialExpressionLinearInterpolate, 300, 320)
c1 = expr(b, unreal.MaterialExpressionConstant, 100, 300); setp(c1, "r", 0.28)
c2 = expr(b, unreal.MaterialExpressionConstant, 100, 380); setp(c2, "r", 0.65)
link(c1, rl, "A"); link(c2, rl, "B"); link(mask, rl, "Alpha")
mel.connect_material_property(rl, "", unreal.MaterialProperty.MP_ROUGHNESS)
blp = expr(b, unreal.MaterialExpressionLocalPosition, 600, 500)
bz = expr(b, unreal.MaterialExpressionComponentMask, 800, 500)
setp(bz, "r", False); setp(bz, "g", False); setp(bz, "b", True)
link(blp, bz, "")
bcut = bp("CutTop", 0.0, 800, 620)
bk = expr(b, unreal.MaterialExpressionConstant, 800, 700); setp(bk, "r", 49.5)
bkk = expr(b, unreal.MaterialExpressionConstant, 800, 780); setp(bkk, "r", 100.0)
bone = expr(b, unreal.MaterialExpressionConstant, 800, 860); setp(bone, "r", 1.0)
bkeep = expr(b, unreal.MaterialExpressionSaturate, 1300, 600)
link(bm(bone, bm(bm(bm(bz, bk, 950, 500, unreal.MaterialExpressionSubtract), bcut, 1050, 560), bkk, 1150, 600), 1250, 600, unreal.MaterialExpressionSubtract), bkeep, "")
mel.connect_material_property(bkeep, "", unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(b)
unreal.EditorAssetLibrary.save_loaded_asset(b)


# M_MiniGlass: faint translucent glass, brighter at the rim only.
g = new_material("M_MiniGlass")
setp(g, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
setp(g, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
gf = expr(g, unreal.MaterialExpressionFresnel, -600, 0)
setp(gf, "exponent", 3.0)
gk = expr(g, unreal.MaterialExpressionConstant, -600, 150)
setp(gk, "r", 0.3)
go = expr(g, unreal.MaterialExpressionMultiply, -400, 0)
link(gf, go, "A"); link(gk, go, "B")
gc = expr(g, unreal.MaterialExpressionConstant3Vector, -400, 200)
setp(gc, "constant", unreal.LinearColor(0.75, 0.9, 1.0, 1.0))
ge = expr(g, unreal.MaterialExpressionMultiply, -200, 100)
link(gc, ge, "A"); link(go, ge, "B")
mel.connect_material_property(ge, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(go, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(g)
unreal.EditorAssetLibrary.save_loaded_asset(g)


# M_MiniSnow: soft glowing round flake (unlit, translucent, opacity falls off toward the rim).
sn = new_material("M_MiniSnow")
setp(sn, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
setp(sn, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
pn = expr(sn, unreal.MaterialExpressionPixelNormalWS, -800, 0)
cvec = expr(sn, unreal.MaterialExpressionCameraVectorWS, -800, 150)
dt = expr(sn, unreal.MaterialExpressionDotProduct, -600, 60)
link(pn, dt, "A"); link(cvec, dt, "B")
ab = expr(sn, unreal.MaterialExpressionAbs, -450, 60)
link(dt, ab, "")
pw = expr(sn, unreal.MaterialExpressionPower, -300, 60)
pexp = expr(sn, unreal.MaterialExpressionConstant, -450, 160); setp(pexp, "r", 1.6)
link(ab, pw, "Base"); link(pexp, pw, "Exponent")
op = expr(sn, unreal.MaterialExpressionMultiply, -150, 60)
k9 = expr(sn, unreal.MaterialExpressionConstant, -300, 160); setp(k9, "r", 0.95)
link(pw, op, "A"); link(k9, op, "B")
em = expr(sn, unreal.MaterialExpressionConstant3Vector, -150, -100)
setp(em, "constant", unreal.LinearColor(2.2, 2.3, 2.6, 1.0))
mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(sn)
unreal.EditorAssetLibrary.save_loaded_asset(sn)
