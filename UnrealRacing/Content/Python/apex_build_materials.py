"""Builds Neon Redline's materials and bakes its maps. Runs in the Unreal Editor.

Tools > Execute Python Script > this file (init_unreal.py also runs it on first open).
Safe to run again: everything under /Game/Generated is rebuilt.
"""
import os
import unreal

GEN = "/Game/Generated"
TEX = "/Game/Textures"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
P = unreal.MaterialProperty
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def import_textures():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Textures")
    tasks = []
    for name in sorted(os.listdir(folder)):
        if name.lower().endswith((".jpg", ".png")):
            t = unreal.AssetImportTask()
            t.filename, t.destination_path = os.path.join(folder, name), TEX
            t.automated = t.replace_existing = t.save = True
            tasks.append(t)
    TOOLS.import_asset_tasks(tasks)
    for name in ("Asphalt", "Grass", "Sand", "Rock", "Concrete", "Earth", "Brick", "Stone", "Paving", "Bark"):
        n = unreal.load_asset(f"{TEX}/T_{name}_N")
        n.set_editor_property("srgb", False)
        n.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        EAL.save_loaded_asset(n)


# Raise this whenever meshes, material slots or graphs change: older baked content is then rebuilt.
BAKE_VERSION = 5
STAMP = unreal.Paths.project_content_dir() + "Generated/bake_version.txt"


def up_to_date():
    try:
        with open(STAMP) as f:
            return f.read().strip() == str(BAKE_VERSION)
    except OSError:
        return False


class Graph:
    """Small helper: one material, with short calls for the node types used here."""

    def __init__(self, name):
        path = f"{GEN}/{name}"
        if EAL.does_asset_exist(path):
            self.m = unreal.load_asset(path)
            for _ in range(8):  # one pass can leave nodes behind
                MEL.delete_all_material_expressions(self.m)
                if MEL.get_num_material_expressions(self.m) == 0:
                    break
        else:
            self.m = TOOLS.create_asset(name, GEN, unreal.Material, unreal.MaterialFactoryNew())
        self.y = 0

    def node(self, cls, **props):
        e = MEL.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), -700, self.y)
        self.y += 130
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def vector(self, name, r, g, b):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1))

    def texture(self, name, normal=False):
        kind = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        return self.node("TextureObject", texture=unreal.load_asset(f"{TEX}/T_{name}_{'N' if normal else 'C'}"), sampler_type=kind)

    def world(self):
        """World position in metres-friendly single precision; the maps are only a few km wide."""
        w = self.node("WorldPosition")
        if hasattr(unreal, "MaterialExpressionTruncateLWC"):
            t = self.node("TruncateLWC")
            MEL.connect_material_expressions(w, "", t, "")
            return t
        return w

    def hlsl(self, code, size, **inputs):
        """Custom HLSL node. `inputs` are other nodes, by the name the code uses."""
        kind = unreal.CustomMaterialOutputType
        c = self.node("Custom", code=code, output_type={1: kind.CMOT_FLOAT1, 3: kind.CMOT_FLOAT3}[size])
        pins = []
        for name in inputs:
            i = unreal.CustomInput()
            i.set_editor_property("input_name", name)
            pins.append(i)
        c.set_editor_property("inputs", pins)
        for name, src in inputs.items():
            if not MEL.connect_material_expressions(src, "", c, name):
                raise RuntimeError(f"could not connect {name} in {self.m.get_name()}")
        return c

    def out(self, prop, node):
        MEL.connect_material_property(node, "", prop)

    def done(self, instanced=False, nanite=True):
        self.m.set_editor_property("used_with_instanced_static_meshes", instanced)
        self.m.set_editor_property("used_with_nanite", nanite)
        MEL.recompile_material(self.m)
        EAL.save_loaded_asset(self.m)


# Shared HLSL. Value noise for dirt, wear and puddles.
NOISE = """
struct F {
  float h(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
  float n(float3 x) { float3 i = floor(x), f = frac(x); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
                lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z); }
  float fbm(float3 p) { return n(p) * .5 + n(p * 2.1) * .3 + n(p * 4.3) * .2; }
} f;
"""


def surface():
    """Painted metal, rubber, plastics: never perfectly uniform."""
    g = Graph("M_Surface")
    w, n = g.world(), g.node("VertexNormalWS")
    col, rough, metal = g.vector("Color", .5, .5, .5), g.scalar("Roughness", .5), g.scalar("Metallic", 0)
    dirt = g.hlsl(NOISE + "return saturate(f.fbm(P * .013) * 1.7 - .72) * (.45 + .55 * saturate(N.z));", 1, P=w, N=n)
    g.out(P.MP_BASE_COLOR, g.hlsl("return lerp(C, float3(.17, .145, .115), D * .30);", 3, C=col, D=dirt))
    g.out(P.MP_ROUGHNESS, g.hlsl(NOISE + "return saturate(R + D * .28 + (f.fbm(P * .11) - .5) * .12);", 1, R=rough, D=dirt, P=w))
    g.out(P.MP_METALLIC, g.hlsl("return M * (1 - D * .5);", 1, M=metal, D=dirt))
    g.out(P.MP_EMISSIVE_COLOR, g.hlsl("return G * S;", 3, G=g.vector("Glow", 0, 0, 0), S=g.scalar("GlowStrength", 0)))
    g.done()


# Fine relief of people, in metres, by M_Cloth's Kind: knit, woven, leather, shell, fleece, -, hair.
RELIEF = NOISE + """
struct R { float crest(float n) { return max(0, 1 - abs(2 * n - 1)); }
  float at(float3 o, float kind, float near) {
    float3 p = o + .006 * sin(o.yzx * 70 + o.zxy * 31);
    if (kind > 5.5) return f.n(float3(o.xy * 900, o.z * 70)) * .0011 * near + f.n(float3(o.xy * 260, o.z * 22)) * .0022;
    if (kind > 4.5) return f.fbm(p * 190) * .00042 + f.n(p * 1300) * .00016 * near;
    p = float3(dot(p, float3(.80, .36, -.48)), dot(p, float3(-.60, .48, .64)), dot(p, float3(0, .80, -.60)));
    if (kind > 3.5) return crest(f.fbm(p * float3(20, 16, 20))) * .0032 + f.n(p * 620) * .0005 * near;
    if (kind > 2.5) return pow(crest(f.fbm(p * float3(38, 24, 38))), 2) * .0040 + pow(crest(f.n(p * 95)), 3) * .0007;
    if (kind > 1.5) return pow(crest(f.fbm(p * float3(34, 27, 34))), 2) * .0026 + crest(f.n(p * 420)) * .0003 * near;
    if (kind > .5) return crest(f.fbm(p * float3(30, 22, 30))) * .0030 + sin((o.z + (o.x + o.y) * .6) * 3400) * .00012 * near;
    return crest(f.fbm(p * float3(26, 19, 26))) * .0017 + sin(o.z * 2900) * sin((o.x + o.y) * 2900) * .00012 * near; }
} r;
"""


def person(name, skin):
    """Skin, or cloth, leather and hair. Vertex red darkens creases and overlaps, green is wear."""
    g = Graph(name)
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE if skin else unreal.MaterialShadingModel.MSM_CLOTH)
    g.m.set_editor_property("tangent_space_normal", False)
    # Local space, so the weave stays on the garment while the wearer moves.
    w, n, v = g.node("LocalPosition"), g.node("VertexNormalWS"), g.node("VertexColor")
    col, rough, depth = g.vector("Color", .5, .5, .5), g.scalar("Roughness", .5), g.node("PixelDepth")
    kind = g.node("Constant", r=5) if skin else g.scalar("Kind", 1)
    ways = unreal.MaterialVectorCoordTransformSource, unreal.MaterialVectorCoordTransform
    local = g.node("Transform", transform_source_type=ways[0].TRANSFORMSOURCE_WORLD, transform_type=ways[1].TRANSFORM_LOCAL)
    MEL.connect_material_expressions(n, "", local, "")
    bent = g.hlsl(RELIEF + """
float3 p = P * .01, m = normalize(N), t = normalize(abs(m.z) < .9 ? cross(m, float3(0, 0, 1)) : cross(m, float3(1, 0, 0))), b = cross(m, t);
float near = smoothstep(320, 90, Z), e = lerp(.0014, .00035, near), h = r.at(p, K, near);
return normalize(m - Deep * (t * (r.at(p + t * e, K, near) - h) + b * (r.at(p + b * e, K, near) - h)) / e);""", 3, P=w, N=local, Z=depth, K=kind, Deep=g.node("Constant", r=.7 if skin else 1))
    world = g.node("Transform", transform_source_type=ways[0].TRANSFORMSOURCE_LOCAL, transform_type=ways[1].TRANSFORM_WORLD)
    MEL.connect_material_expressions(bent, "", world, "")
    g.out(P.MP_NORMAL, world)
    if skin:
        base = g.hlsl(NOISE + "return C * lerp(1, float3(1.07, .93, .90), f.fbm(P * .30)) * lerp(1, float3(.52, .33, .28), S.r);", 3, C=col, P=w, S=v)
        g.out(P.MP_SUBSURFACE_COLOR, g.hlsl("return C * float3(.85, .30, .20);", 3, C=col))
        g.out(P.MP_OPACITY, g.node("Constant", r=.75))  # lower lets more light through
    else:
        base = g.hlsl(NOISE + """
if (K > 5.5) return C * (.55 + .85 * f.n(float3(P.xy * 7, P.z * .5))) * (1 - .75 * S.r) * (1 + .5 * S.g);
float3 c = C * (.84 + .30 * f.fbm(P * float3(.24, .24, .14))) * (1 - .68 * S.r);
return lerp(c, c * 1.35 + float3(.05, .055, .06), S.g * (K > .5 && K < 2.5 ? .75 : .30));""", 3, C=col, K=kind, P=w, S=v)
        g.out(P.MP_SUBSURFACE_COLOR, g.hlsl("return lerp(C, 1, .3) * (K > 3.5 && K < 4.5 ? .5 : K < 1.5 ? .25 : .04);", 3, C=col, K=kind))  # fuzz
        g.out(P.MP_CUSTOM_DATA0, g.hlsl("return K < 1.5 || (K > 3.5 && K < 4.5) ? .8 : .1;", 1, K=kind))  # how much of a cloth it is
    g.out(P.MP_BASE_COLOR, base)
    g.out(P.MP_ROUGHNESS, g.hlsl(NOISE + "float r = " + ("R" if skin else "K > 5.5 ? .46 : K > 2.5 && K < 3.5 ? .50 : K > 1.5 && K < 2.5 ? .46 : .90") + "; return saturate(r * (.84 + .36 * f.n(P * .8)));", 1, P=w, **({"R": rough} if skin else {"K": kind})))
    g.out(P.MP_AMBIENT_OCCLUSION, g.hlsl("return 1 - .65 * S.r;", 1, S=v))
    g.done()


def paint():
    """Metallic flake under a clear coat, with orange peel, road film and fine swirl marks."""
    g = Graph("M_Paint")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    # Object space, so flakes and dirt stay fixed to the moving body.
    w, n, v = g.node("LocalPosition"), g.node("VertexNormalWS"), g.node("CameraVectorWS")
    col, rough, metal = g.vector("Color", .6, .05, .03), g.scalar("Roughness", .3), g.scalar("Metallic", .4)
    film = g.hlsl(NOISE + "float low = saturate(1 - (P.z + 25) / 45); return saturate(low * low * (.35 + f.fbm(P * .05)) * .7 + saturate(f.fbm(P * .021) - .62));", 1, P=w)
    g.out(P.MP_BASE_COLOR, g.hlsl(NOISE + """
float face = saturate(dot(N, V));
float flake = step(.965, f.h(floor(P * 9))) * M;
float3 c = C * lerp(.62, 1.08, face) + flake * .10 * (C + .25);
return lerp(c, float3(.15, .125, .10), D * .55);""", 3, C=col, N=n, V=v, P=w, M=metal, D=film))
    g.out(P.MP_ROUGHNESS, g.hlsl("return saturate(R + D * .4);", 1, R=rough, D=film))
    g.out(P.MP_METALLIC, g.hlsl("return M * (1 - D);", 1, M=metal, D=film))
    g.out(P.MP_CUSTOM_DATA0, g.hlsl("return K * (1 - D * .8);", 1, D=film, K=g.scalar("Coat", 1)))
    g.out(P.MP_CUSTOM_DATA1, g.hlsl(NOISE + "return saturate(.025 + D * .5 + .05 * f.fbm(P * .7));", 1, D=film, P=w))
    g.done()


# Triplanar choice by dominant axis. Two rotated scales hide the tiling.
UV = """
float3 a = abs(N);
float2 q = (a.z > .6 ? P.xy : a.x > a.y ? P.yz : P.xz) / Size;
float far = smoothstep(1200, 12000, length(P - Eye));
"""


def ground(name, metres, bump, rough, asphalt=False):
    g = Graph("M_" + name)
    w, n, eye = g.world(), g.node("VertexNormalWS"), None
    c = g.node("CameraPositionWS")
    if hasattr(unreal, "MaterialExpressionTruncateLWC"):
        eye = g.node("TruncateLWC")
        MEL.connect_material_expressions(c, "", eye, "")
    else:
        eye = c
    size = g.node("Constant", r=metres * 100.0)
    tc, tn = g.texture(name), g.texture(name, True)
    soil = name in ("Grass", "Sand")  # these wear through to bare earth
    earth = {"E": g.texture("Earth")} if soil else {}
    earth_n = {"EN": g.texture("Earth", True)} if soil else {}
    tint, shade, wet = g.vector("Color", 1, 1, 1), g.node("VertexColor"), g.scalar("Wetness", 0)
    # VertexColor's unnamed output is RGB; red carries tyre rubber on the racing line.
    water = g.hlsl(NOISE + """
float flat_ = smoothstep(.93, .995, N.z);
float pool = smoothstep(.50, .66, f.fbm(P * .0021) * .8 + f.fbm(P * .009) * .2);
return saturate(W) * flat_ * pool;""", 1, P=w, N=n, W=wet)
    base = """
float3 t = lerp(Texture2DSample(T, TSampler, q).rgb, Texture2DSample(T, TSampler, q.yx * .61 + .37).rgb, .35 + .4 * far);
t *= lerp(1, .62 + .76 * f.fbm(float3(P.xy * .0007, 0)), .6); // slow tone change, no visible repeat
t = lerp(t, dot(t, .3333), Grey);
"""
    grey = "float g = t.g / max(.001, Texture2DSampleLevel(T, TSampler, .5, 12).g);"
    # Vertex red: tyre rubber on asphalt; bare, trodden earth on grass and sand; grime elsewhere.
    extra = "t *= 1.9 * (1 - .60 * S.r);" if asphalt else (
        grey + """
float2 e = q * Size / 315.;
float3 soil = lerp(Texture2DSample(E, ESampler, e).rgb, Texture2DSample(E, ESampler, e.yx * .43 + .2).rgb, .3 + .4 * far);
t = lerp(t, soil, .9 * smoothstep(.25, .75, S.r + (g - 1) * .35));"""
        if soil else """
float ly = P.z * .0042 + f.fbm(P * .0005) * 2.2; // layered beds, only where the rock is red
float bed = f.fbm(float3(ly, 3.3, 7.7));
t *= lerp(lerp(float3(.60, .52, .50), float3(1.34, 1.20, 1.05), smoothstep(.25, .75, bed)), 1, Grey) * (1 - .4 * S.r);""" if name == "Rock" else "t *= 1 - .4 * S.r;")
    g.out(P.MP_BASE_COLOR, g.hlsl(NOISE + UV + base + extra + "return t * C * lerp(1, .52, saturate(W)) * lerp(1, .55, Pool);", 3,
                                  T=tc, P=w, N=n, Eye=eye, Size=size, C=tint, S=shade, W=wet, Pool=water, Grey=g.scalar("Grey", 0), **earth))
    g.out(P.MP_ROUGHNESS, g.hlsl(NOISE + "float r = R - .20 * S.r + (f.fbm(P * .02) - .5) * .10; r = lerp(r, r * .45, saturate(W)); return lerp(r, .03, Pool);", 1,
                                 P=w, R=g.node("Constant", r=rough), S=shade, W=wet, Pool=water))
    g.out(P.MP_SPECULAR, g.hlsl("return lerp(.35, .5, saturate(W));", 1, W=wet))
    g.m.set_editor_property("tangent_space_normal", False)
    g.out(P.MP_NORMAL, g.hlsl(UV + """
float3 m = UnpackNormalMap(Texture2DSample(T, TSampler, q)).xyz;
""" + ("m = lerp(m, UnpackNormalMap(Texture2DSample(EN, ENSampler, q * Size / 315.)).xyz, smoothstep(.25, .75, S.r));" if soil else "") + """
m.xy *= B * (1 - .85 * far) * (1 - Pool);
float3 o = a.z > .6 ? float3(m.xy, 0) : a.x > a.y ? float3(0, m.xy) : float3(m.x, 0, m.y);
return normalize(N + o);""", 3, T=tn, P=w, N=n, Eye=eye, Size=size, B=g.node("Constant", r=bump), Pool=water, S=shade, **earth_n))
    g.done(instanced=name == "Bark")  # tree trunks are instanced


def city():
    """Shop signs and lit rooms from one original picture. Vertex red dims a window."""
    g = Graph("M_City")
    t = g.node("TextureSample", texture=unreal.load_asset(f"{TEX}/T_City"))
    g.out(P.MP_BASE_COLOR, g.hlsl("return T * .35;", 3, T=t))
    g.out(P.MP_ROUGHNESS, g.scalar("Roughness", .8))
    g.out(P.MP_EMISSIVE_COLOR, g.hlsl("return T * G * K * (1 - S.r);", 3, T=t, G=g.vector("Glow", 1, 1, 1), K=g.scalar("GlowStrength", 4), S=g.node("VertexColor")))
    g.done()


def foliage():
    """Leaves and grass let light through, which is what stops them looking like card."""
    g = Graph("M_Foliage")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g.m.set_editor_property("two_sided", True)
    w = g.world()
    col = g.hlsl(NOISE + "float k = f.fbm(P * .004), d = f.fbm(P * .03); return C * lerp(.65, 1.25, d) * lerp(float3(1.25, 1.02, .70), float3(.88, 1, .95), k);", 3,
                 C=g.vector("Color", .05, .10, .02), P=w)
    g.out(P.MP_BASE_COLOR, col)
    g.out(P.MP_SUBSURFACE_COLOR, g.hlsl("return C * float3(1.3, 1.5, .5);", 3, C=col))
    g.out(P.MP_ROUGHNESS, g.scalar("Roughness", .75))
    g.out(P.MP_SPECULAR, g.node("Constant", r=.25))
    # Breeze: sways with height above the pivot, so roots stay planted.
    g.out(P.MP_WORLD_POSITION_OFFSET, g.hlsl("float h = saturate(L.z / 60); return float3(sin(T * 1.7 + P.x * .011), cos(T * 1.3 + P.y * .013), 0) * 1.6 * h;", 3,
                                             P=w, L=g.node("LocalPosition"), T=g.node("Time")))
    g.done(instanced=True)


def leaves(name, texture):
    """Alpha cards. The crown's rounded normals are kept on both faces, so a tree shades as one volume."""
    g = Graph(name)
    m = g.m
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", .42)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("two_sided", True)
    t = g.node("TextureSample", texture=unreal.load_asset(f"{TEX}/{texture}"))
    w = g.world()
    col = g.hlsl(NOISE + """float hue = f.n(P * .0011), lit = f.n(P * .006);
return T * lerp(float3(1.04, 1, .66), float3(.74, .98, .84), hue) * (B + .45 * lit) * (1 - .68 * S.r);""", 3, T=t, P=w, S=g.node("VertexColor"), B=g.node("Constant", r=1.25 if "Needle" in name else .82))
    g.out(P.MP_BASE_COLOR, col)
    g.out(P.MP_SUBSURFACE_COLOR, g.hlsl("return C * float3(1.1, 1.25, .5);", 3, C=col))
    MEL.connect_material_property(t, "A", P.MP_OPACITY_MASK)
    g.out(P.MP_ROUGHNESS, g.scalar("Roughness", .75))
    g.out(P.MP_SPECULAR, g.node("Constant", r=.2))
    g.out(P.MP_NORMAL, g.hlsl("return float3(0, 0, F);", 3, F=g.node("TwoSidedSign")))
    g.out(P.MP_WORLD_POSITION_OFFSET, g.hlsl("float h = saturate((L.z - 150) / 900); return float3(sin(T * .9 + P.x * .004), cos(T * .7 + P.y * .005), .3 * sin(T * 2.3 + P.x * .02)) * 5 * h * h;", 3,
                                             P=w, L=g.node("LocalPosition"), T=g.node("Time")))
    g.done(instanced=True)


def glass():
    """Tinted, see-through car glass with a road-film haze near its edges."""
    g = Graph("M_Glass")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    g.m.set_editor_property("screen_space_reflections", True)
    p = g.node("LocalPosition")
    film = g.hlsl(NOISE + "return saturate(f.fbm(P * .06) * 1.6 - .85);", 1, P=p)
    g.out(P.MP_BASE_COLOR, g.hlsl("return lerp(C, float3(.12, .11, .10), D * .3);", 3, C=g.vector("Color", .002, .003, .004), D=film))
    g.out(P.MP_ROUGHNESS, g.hlsl("return .03 + D * .22;", 1, D=film))
    g.out(P.MP_SPECULAR, g.node("Constant", r=.6))
    g.out(P.MP_OPACITY, g.hlsl("float k = pow(1 - saturate(abs(dot(N, V))), 4); return saturate(T + .5 * k + D * .10);", 1, T=g.scalar("Tint", .40),
                               N=g.node("VertexNormalWS"), V=g.node("CameraVectorWS"), D=film))
    g.done(nanite=False)


def road_paint():
    """Lane lines and kerbs, chipped and greyed by traffic."""
    g = Graph("M_RoadPaint")
    w = g.world()
    chip = g.hlsl(NOISE + "return smoothstep(.60, .70, f.fbm(P * .09) * .6 + f.fbm(P * .013) * .4);", 1, P=w)
    g.out(P.MP_BASE_COLOR, g.hlsl(NOISE + "return lerp(C * (.74 + .26 * f.fbm(P * .027)), .05, K * .8);", 3, C=g.vector("Color", .7, .7, .7), P=w, K=chip))
    g.out(P.MP_ROUGHNESS, g.hlsl("return lerp(R * lerp(1, .5, saturate(W)), .9, K);", 1, R=g.scalar("Roughness", .65), W=g.scalar("Wetness", 0), K=chip))
    g.done()


def water():
    g = Graph("M_Water")
    w, t = g.world(), g.node("Time")
    g.m.set_editor_property("tangent_space_normal", False)
    g.out(P.MP_BASE_COLOR, g.vector("Color", .003, .02, .035))
    g.out(P.MP_ROUGHNESS, g.scalar("Roughness", .06))
    g.out(P.MP_NORMAL, g.hlsl("""
float2 s = 0;
for (int i = 0; i < 7; i++) { float an = i * 2.4; float2 d = float2(cos(an), sin(an)); float k = .0045 * pow(1.65, i);
  s += d * cos(dot(P.xy, d) * k + T * sqrt(k * 981)) * .055 / (1 + i * .35); }
return normalize(float3(-s, 1));""", 3, P=w, T=t))
    g.done()


def decal(name, code, color, lit):
    """Translucent instanced quad; per-instance value 0 is its opacity."""
    g = Graph(name)
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("two_sided", True)
    if lit:
        g.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    g.out(P.MP_BASE_COLOR, g.node("Constant3Vector", constant=unreal.LinearColor(*color, 1)))
    g.out(P.MP_ROUGHNESS, g.node("Constant", r=.8))
    g.out(P.MP_OPACITY, g.hlsl(NOISE + code, 1, U=g.node("TextureCoordinate"), A=g.node("PerInstanceCustomData", data_index=0, const_default_value=0.0), P=g.world()))
    g.done(instanced=True)


def detail(editor, path, mesh):
    """Nanite for scenery, ordinary levels of detail for cars."""
    if "SM_Car" in path or "SM_Wheel" in path:
        # Glass cannot be Nanite, so cars use ordinary levels of detail.
        steps = [(1.0, 1.0), (.45, .30), (.15, .12), (.05, .04)]
        options = unreal.StaticMeshReductionOptions(
            auto_compute_lod_screen_size=False,
            reduction_settings=[unreal.StaticMeshReductionSettings(percent_triangles=t, screen_size=z) for t, z in steps])
        editor.set_lods(mesh, options)
    elif "_Road" not in path and "_Wall" not in path and "SM_Tuft" not in path:
        # Roads and walls keep exact triangles, because cars collide with them.
        s = editor.get_nanite_settings(mesh)
        s.set_editor_property("enabled", True)
        if "SM_Plant" in path:  # crowns stay full as they shrink
            if hasattr(unreal, "NaniteShapePreservation"):
                s.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
            else:
                s.set_editor_property("preserve_area", True)
        editor.set_nanite_settings(mesh, s, apply_changes=True)


def bake():
    """Geometry as assets, so Nanite, distance fields and Lumen's surface cache all work."""
    lib = unreal.ApexBakeLibrary
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if EAL.does_directory_exist(GEN + "/Meshes"):
        EAL.delete_directory(GEN + "/Meshes")  # generated files only; stale pieces must not linger
    with unreal.ScopedSlowTask(4, "Baking Neon Redline") as task:
        task.make_dialog(True)
        for index in range(4):
            task.enter_progress_frame(1, "Baking cars and plants" if index == 0 else f"Baking map {index} of 3")
            for path in lib.bake_shared() if index == 0 else lib.bake_map(index - 1):
                path = str(path)
                mesh = unreal.load_asset(path)
                try:
                    detail(editor, path, mesh)
                except Exception as error:  # an optional setting must not cost the whole map
                    unreal.log_error(f"Neon Redline: detail settings failed for {path}: {error}")
                EAL.save_loaded_asset(mesh)


def run(with_bake=True):
    EAL.make_directory(GEN)
    import_textures()
    surface()
    person("M_Skin", True)
    person("M_Cloth", False)
    paint()
    ground("Asphalt", 1.6, .8, .88, asphalt=True)
    ground("Grass", 4, .9, .92)
    ground("Sand", 4, .8, .95)
    ground("Rock", 9, 1.0, .9)
    ground("Concrete", 5, .5, .82)
    ground("Brick", 2.2, .9, .88)
    ground("Stone", 2.6, .8, .80)
    ground("Paving", 3.6, .7, .82)
    ground("Bark", 1.1, 1.1, .95)
    city()
    foliage()
    leaves("M_Leaf", "T_Leaf")
    leaves("M_Needle", "T_Needle")
    glass()
    road_paint()
    water()
    decal("M_Smoke", "float r = length(U - .5) * 2; return A * saturate(1 - r) * saturate(1 - r) * lerp(.45, 1.35, f.fbm(P * .035));", (.75, .75, .76), True)
    decal("M_Skid", "float e = smoothstep(0, .18, U.y) * smoothstep(1, .82, U.y); return A * e * lerp(.55, 1, f.fbm(P * .25));", (.012, .012, .013), False)
    if with_bake:
        bake()
        with open(STAMP, "w") as f:
            f.write(str(BAKE_VERSION))
    unreal.log("Neon Redline: materials and maps are ready. Press Play.")


if __name__ == "__main__":
    run()
