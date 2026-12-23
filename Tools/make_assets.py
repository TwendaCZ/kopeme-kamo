# Spousti se v UnrealEditor-Cmd: importuje textury a zvuky, vyrobi materialy a mapy.
import glob
import os
import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Intermediate", "RawAssets")
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty


def imp(path, dest):
    if EAL.does_asset_exist(dest + '/' + os.path.splitext(os.path.basename(path))[0]) and '-reimport' not in unreal.SystemLibrary.get_command_line():
        return
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = dest
    t.automated = True
    t.replace_existing = True
    t.save = True
    AT.import_asset_tasks([t])


for p in glob.glob(os.path.join(RAW, "*.png")):
    imp(p, "/Game/Tex")
for p in glob.glob(os.path.join(RAW, "*.wav")):
    imp(p, "/Game/Audio")

for name, comp in (("T_Rock", unreal.TextureCompressionSettings.TC_MASKS), ("T_RockN", unreal.TextureCompressionSettings.TC_MASKS)):
    t = EAL.load_asset("/Game/Tex/" + name)
    t.set_editor_property("srgb", False)
    t.set_editor_property("compression_settings", comp)
    EAL.save_loaded_asset(t)


def new_mat(name):
    path = "/Game/Mat/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return AT.create_asset(name, "/Game/Mat", unreal.Material, unreal.MaterialFactoryNew())


def ex(m, cls, x, y, **kw):
    e = MEL.create_material_expression(m, cls, x, y)
    for k, v in kw.items():
        e.set_editor_property(k, v)
    return e


def custom(m, x, y, code, outtype, inputs):
    e = ex(m, unreal.MaterialExpressionCustom, x, y, code=code, output_type=outtype)
    arr = []
    for n, _, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        arr.append(ci)
    e.set_editor_property("inputs", arr)
    for n, src, pin in inputs:
        if not MEL.connect_material_expressions(src, pin, e, n):
            unreal.log_error("KOP connect failed %s.%s" % (m.get_name(), n))
    return e


def out(e, pin, prop):
    if not MEL.connect_material_property(e, pin, prop):
        unreal.log_error("KOP property failed %s" % prop)


def done(m):
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

# ---- teren: triplanarni skala, barva a AO z vrcholu, pozice v UV
m = new_mat("M_Terrain")
m.set_editor_property("tangent_space_normal", False)
vc = ex(m, unreal.MaterialExpressionVertexColor, -900, 0)
uv0 = ex(m, unreal.MaterialExpressionTextureCoordinate, -900, 200, coordinate_index=0)
uv1 = ex(m, unreal.MaterialExpressionTextureCoordinate, -900, 300, coordinate_index=1)
vn = ex(m, unreal.MaterialExpressionVertexNormalWS, -900, 400)
tr = ex(m, unreal.MaterialExpressionTextureObject, -900, 500, texture=EAL.load_asset("/Game/Tex/T_Rock"),
        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
tn = ex(m, unreal.MaterialExpressionTextureObject, -900, 700, texture=EAL.load_asset("/Game/Tex/T_RockN"),
        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
SAMP = """
float3 P=float3(A.x,A.y,B.x); float3 w=pow(abs(N),4.0); w/=(w.x+w.y+w.z);
"""
col = custom(m, -400, 0, SAMP + """
float d=Tex.Sample(TexSampler,P.yz*0.42).r*w.x+Tex.Sample(TexSampler,P.xz*0.42).r*w.y+Tex.Sample(TexSampler,P.xy*0.42).r*w.z;
float m=Tex.Sample(TexSampler,P.xy*0.05+P.z*0.03).r;
d=lerp(0.5,d,B.y); float3 c=C*lerp(0.55,1.4,d)*lerp(0.82,1.18,m);
return c*AO;
""", F3, [("A", uv0, ""), ("B", uv1, ""), ("N", vn, ""), ("Tex", tr, ""), ("C", vc, ""), ("AO", vc, "A")])
nrm = custom(m, -400, 400, SAMP + """
float3 a=Tex.Sample(TexSampler,P.yz*0.42).xyz*2-1; float3 b=Tex.Sample(TexSampler,P.xz*0.42).xyz*2-1; float3 c=Tex.Sample(TexSampler,P.xy*0.42).xyz*2-1;
float3 o=float3(0,a.x,a.y)*w.x+float3(b.x,0,b.y)*w.y+float3(c.x,c.y,0)*w.z;
return normalize(N+o*0.75*K*B.y);
""", F3, [("A", uv0, ""), ("B", uv1, ""), ("N", vn, ""), ("Tex", tn, ""), ("K", ex(m, unreal.MaterialExpressionConstant, -900, 900, r=1.0), "")])
out(col, "", MP.MP_BASE_COLOR)
out(nrm, "", MP.MP_NORMAL)
out(ex(m, unreal.MaterialExpressionConstant, -200, 200, r=0.88), "", MP.MP_ROUGHNESS)
out(ex(m, unreal.MaterialExpressionConstant, -200, 260, r=0.25), "", MP.MP_SPECULAR)
out(vc, "A", MP.MP_AMBIENT_OCCLUSION)
done(m)


# ---- predmety: barva z vrcholu, A = zareni, UV1 = (kov, vitr)
def prop(name, wind):
    m = new_mat(name)
    vc = ex(m, unreal.MaterialExpressionVertexColor, -900, 0)
    u1 = ex(m, unreal.MaterialExpressionTextureCoordinate, -900, 300, coordinate_index=1)
    mul = ex(m, unreal.MaterialExpressionScalarParameter, -900, 500, parameter_name="Glow", default_value=1.0)
    out(vc, "", MP.MP_BASE_COLOR)
    out(custom(m, -400, 200, "return C*A*G*14.0;", F3, [("C", vc, ""), ("A", vc, "A"), ("G", mul, "")]), "", MP.MP_EMISSIVE_COLOR)
    out(custom(m, -400, 350, "return U.x*0.35;", F1, [("U", u1, "")]), "", MP.MP_METALLIC)
    out(custom(m, -400, 450, "return lerp(0.72,0.36,U.x);", F1, [("U", u1, "")]), "", MP.MP_ROUGHNESS)
    if wind:
        t = ex(m, unreal.MaterialExpressionTime, -900, 700)
        u0 = ex(m, unreal.MaterialExpressionTextureCoordinate, -900, 800, coordinate_index=0)
        out(custom(m, -400, 700, "float s=sin(T*1.7+P.x*3.0+P.y*2.0)+0.5*sin(T*3.9+P.x*7.0); return float3(s,s*0.6,0)*U.y;", F3,
                   [("T", t, ""), ("P", u0, ""), ("U", u1, "")]), "", MP.MP_WORLD_POSITION_OFFSET)
    done(m)


prop("M_Prop", False)
prop("M_Foliage", True)

# ---- duch pro staveni
m = new_mat("M_Ghost")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)  # prusvitnost tecky po teckach: vidim jen predni stranu modelu
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
c = ex(m, unreal.MaterialExpressionVectorParameter, -500, 0, parameter_name="Color", default_value=unreal.LinearColor(.2, 1, .4, 1))
vc = ex(m, unreal.MaterialExpressionVertexColor, -900, 0)
vn = ex(m, unreal.MaterialExpressionVertexNormalWS, -900, 200)
mx = ex(m, unreal.MaterialExpressionScalarParameter, -900, 400, parameter_name="Mix", default_value=0.3)
op = ex(m, unreal.MaterialExpressionScalarParameter, -900, 500, parameter_name="Opacity", default_value=0.62)
out(custom(m, -300, 0, "float s=0.4+0.8*saturate(dot(N,normalize(float3(-0.5,0.4,0.75)))); return lerp(V*1.5+0.02,T*0.7,K)*s;", F3,
           [("N", vn, ""), ("V", vc, ""), ("T", c, ""), ("K", mx, "")]), "", MP.MP_EMISSIVE_COLOR)
out(custom(m, -300, 300, "float2 p=Parameters.SvPosition.xy+5.588238*float(View.StateFrameIndexMod8); return frac(52.9829189*frac(dot(p,float2(0.06711056,0.00583715))))<O?1:0;", F1,
           [("O", op, "")]), "", MP.MP_OPACITY_MASK)
done(m)

# ---- obláček prachu a koure
m = new_mat("M_Puff")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
c = ex(m, unreal.MaterialExpressionVectorParameter, -700, 0, parameter_name="Color", default_value=unreal.LinearColor(.5, .45, .4, 1))
o = ex(m, unreal.MaterialExpressionScalarParameter, -700, 250, parameter_name="Opacity", default_value=0.5)
fr = ex(m, unreal.MaterialExpressionFresnel, -700, 350)
out(c, "", MP.MP_BASE_COLOR)
out(custom(m, -350, 250, "return O*pow(saturate(1.0-F),2.0);", F1, [("O", o, ""), ("F", fr, "")]), "", MP.MP_OPACITY)
done(m)

for name in ("Menu", "Dul"):
    w = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    ok = unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/Maps/" + name)
    unreal.log("KOP map %s %s" % (name, ok))
unreal.log("KOP assets done")
