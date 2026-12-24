# Run inside UnrealEditor-Cmd. Makes only M_Machine: painted metal with worn paint, dust and grime. Touches no other asset.
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
PATH = "/Game/Mat/M_Machine"

if EAL.does_asset_exist(PATH):
    EAL.delete_asset(PATH)
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Machine", "/Game/Mat", unreal.Material, unreal.MaterialFactoryNew())


def ex(cls, y, **kw):
    e = MEL.create_material_expression(m, cls, -900, y)
    for k, v in kw.items():
        e.set_editor_property(k, v)
    return e


def custom(y, code, kind, inputs):
    e = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -400, y)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", kind)
    arr = []
    for n, _, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        arr.append(ci)
    e.set_editor_property("inputs", arr)
    for n, src, pin in inputs:
        if not MEL.connect_material_expressions(src, pin, e, n):
            unreal.log_error("KOP connect failed " + n)
    return e


def out(e, pin, prop):
    if not MEL.connect_material_property(e, pin, prop):
        unreal.log_error("KOP property failed %s" % prop)


vc = ex(unreal.MaterialExpressionVertexColor, 0)
u1 = ex(unreal.MaterialExpressionTextureCoordinate, 300, coordinate_index=1)
glow = ex(unreal.MaterialExpressionScalarParameter, 500, parameter_name="Glow", default_value=1.0)
pos = ex(unreal.MaterialExpressionLocalPosition, 650)
nor = ex(unreal.MaterialExpressionVertexNormalWS, 800)
tex = ex(unreal.MaterialExpressionTextureObject, 950, texture=EAL.load_asset("/Game/Tex/T_Rock"),
         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)

# x = fine grain, y = big stains
wear = custom(700, """
float3 w=pow(abs(N),4.0); w/=(w.x+w.y+w.z); float3 q=P/100.0;
float a=Tex.Sample(TexSampler,q.yz*0.9).r*w.x+Tex.Sample(TexSampler,q.xz*0.9).r*w.y+Tex.Sample(TexSampler,q.xy*0.9).r*w.z;
float b=Tex.Sample(TexSampler,q.xy*0.17+q.z*0.13).r;
return float3(a,b,0);
""", F3, [("P", pos, ""), ("N", nor, ""), ("Tex", tex, "")])
inp = [("C", vc, ""), ("A", vc, "A"), ("U", u1, ""), ("W", wear, ""), ("N", nor, ""), ("P", pos, "")]
out(custom(0, """
float3 c=C*lerp(0.72,1.18,W.x)*lerp(0.8,1.12,W.y);
float chip=smoothstep(0.66,0.74,W.x*0.75+W.y*0.35)*saturate(U.x*2.5);
c=lerp(c,float3(0.20,0.19,0.18)*lerp(0.7,1.3,W.x),chip*0.75);
float dust=saturate(N.z)*smoothstep(0.42,0.75,W.y)*0.32;
c=lerp(c,float3(0.17,0.145,0.115),dust*(1-A));
return c*lerp(0.68,1.0,saturate(P.z/45.0+0.35));
""", F3, inp), "", MP.MP_BASE_COLOR)
out(custom(200, "return C*A*G*14.0;", F3, [("C", vc, ""), ("A", vc, "A"), ("G", glow, "")]), "", MP.MP_EMISSIVE_COLOR)
out(custom(350, "return U.x*0.7;", F1, [("U", u1, "")]), "", MP.MP_METALLIC)
out(custom(450, "return saturate(lerp(0.82,0.34,U.x)+(W.x-0.5)*0.45);", F1, [("U", u1, ""), ("W", wear, "")]), "", MP.MP_ROUGHNESS)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log("KOP machine material done")
