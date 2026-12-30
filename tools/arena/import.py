"""Author Unreal materials from the procedural stadium source textures."""

import unreal as u
import os
from pathlib import Path

folder = "/Game/Yard/Foundry"
root = (
    Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).parents[1]
    / "art/Arena"
)
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
m = u.MaterialEditingLibrary
textures = {}
market_only = os.getenv("FOUNDRY_MARKET_ONLY")
wear_only = os.getenv("FOUNDRY_WEAR_ONLY")
impact_only = os.getenv("FOUNDRY_IMPACT_ONLY")
for path in [*sorted(root.glob("*.png")), *sorted((root/"mud").glob("*.jpg"))]:
    if market_only and path.stem!="Market": continue
    if os.getenv("FOUNDRY_ENDZONES_ONLY") and path.stem!="Endzones": continue
    if os.getenv("FOUNDRY_PITCH_ONLY") and path.stem!="Pitch": continue
    name = "T_" + path.stem
    if impact_only:
        textures[path.stem] = lib.load_asset(folder + "/" + name)
        continue
    if wear_only and path.suffix!=".jpg":
        if path.stem in ("Pitch","Endzones","Fibre","Filament","Clean","Soil"):
            textures[path.stem] = lib.load_asset(folder + "/" + name)
            assert textures[path.stem], name
        continue
    task = u.AssetImportTask()
    for key, value in dict(
        filename=str(path),
        destination_path=folder,
        destination_name=name,
        automated=True,
        replace_existing=True,
        save=True,
    ).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    t = lib.load_asset(folder + "/" + name)
    assert t, name
    bump = path.stem in ("Fibre","brown_mud_03_nor_dx_2k")
    packed = path.stem in ("Clean","Soil","brown_mud_03_arm_2k")
    t.set_editor_property("srgb", not (bump or packed))
    t.set_editor_property(
        "compression_settings",
        u.TextureCompressionSettings.TC_NORMALMAP
        if bump
        else u.TextureCompressionSettings.TC_MASKS if packed
        else u.TextureCompressionSettings.TC_DEFAULT,
    )
    t.set_editor_property("never_stream", True)
    lib.save_loaded_asset(t, False)
    textures[path.stem] = t
for key in (
    "Pitch",
    "Endzones",
    "Apron",
    "Board",
    "Market",
    "FieldPaint",
    "Windows",
    "Dusk",
    "Structure",
    "Fans",
    "Light",
    "GameKit",
    "Mist",
):
    if impact_only and key not in ("Pitch","Endzones","FieldPaint","Mist"): continue
    if os.getenv("FOUNDRY_PITCH_ONLY") or os.getenv("FOUNDRY_ENDZONES_ONLY"): break
    if market_only and key not in ("Market","Fans"): continue
    if wear_only and key not in ("Pitch","Endzones","GameKit","FieldPaint"): continue
    name = "M_" + key
    if lib.does_asset_exist(folder + "/" + name):
        mat = lib.load_asset(folder + "/" + name)
        m.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())

    def node(kind, x, y, **args):
        n = m.create_material_expression(
            mat, getattr(u, "MaterialExpression" + kind), x, y
        )
        for k, v in args.items():
            n.set_editor_property(k, v)
        return n

    def connect(a, b, channel="A", src=""):
        assert m.connect_material_expressions(a, src, b, channel), str((a, b, channel))

    def prop(n, p):
        assert m.connect_material_property(
            n, "", getattr(u.MaterialProperty, "MP_" + p)
        )

    def mul(a, b, x, y):
        q = node("Multiply", x, y)
        connect(a, q)
        connect(b, q, "B")
        return q

    def gain(a, f, x, y):
        q = node("Multiply", x, y, const_b=float(f))
        connect(a, q)
        return q

    def shader(label,code,inputs,kind=u.CustomMaterialOutputType.CMOT_FLOAT3):
        pins=[]
        for arg in inputs:
            pin=u.CustomInput()
            pin.set_editor_property("input_name",arg)
            pins.append(pin)
        result=node("Custom",-480,1500,description=label,code=code,inputs=pins,output_type=kind)
        for arg,src in inputs.items():
            assert m.connect_material_expressions(src,"",result,arg),arg
        return result

    masks=u.MaterialSamplerType.SAMPLERTYPE_MASKS
    if key=="Mist":
        mat.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property("two_sided",True)
        uv=node("TextureCoordinate",-1220,500)
        state=node("TextureCoordinate",-1220,800,coordinate_index=1)
        # A bead is a transparent lens with a narrow reflection of the
        # stadium lights. Larger drops keep a dim underside and a bright rim.
        lens=shader("Liquid lens and reflection", """
float2 q=UV*2.-1.;
float r2=dot(q,q);
float z=sqrt(saturate(1.-r2));
float rim=pow(1.-z,2.);
float glint=exp2(-12.*dot(q-float2(-.25,-.36),q-float2(-.25,-.36)));
float lower=exp2(-8.*dot(q-float2(.15,.58),q-float2(.15,.58)));
float sheen=glint+.43*lower+.29*rim;
float edge=1.-smoothstep(.52,1.,r2);
float3 water=float3(.19,.23,.25)+float3(1.1,1.21,1.31)*sheen;
float3 red=float3(.092,.0018,.0035)*(.54+.63*z)+.31*glint;
return float4(lerp(water,red,State.y),State.x*edge*lerp(.16+.76*sheen,.89,State.y));
""",dict(UV=uv,State=state),u.CustomMaterialOutputType.CMOT_FLOAT4)
        prop(shader("Reflected light","return Lens.rgb;",dict(Lens=lens)),"EMISSIVE_COLOR")
        prop(shader("Droplet coverage","return Lens.a;",dict(Lens=lens),u.CustomMaterialOutputType.CMOT_FLOAT1),"OPACITY")
        lib.save_loaded_asset(mat,False)
        u.log("FOUNDRY " + name)
        continue
    if key=="GameKit":
        mat.set_editor_property("used_with_skeletal_mesh",True)
        tint=node("VectorParameter",-930,0,parameter_name="Color",default_value=u.LinearColor(1,1,1,1))
        tile=node("VectorParameter",-930,330,parameter_name="WearTile",default_value=u.LinearColor(0,0,0,0))
        marks=node("TextureObjectParameter",-930,630,parameter_name="WearAtlas",
                   texture=textures["Clean"],sampler_type=masks)
        pos=node("PreSkinnedPosition",-1320,950)
        rest=node("VertexInterpolator",-1060,950)
        connect(pos,rest,"")
        soil=node("TextureObject",-940,1210,texture=textures["Soil"],sampler_type=masks)
        dye=shader("Grass rub and wet earth", """
// One 128 x 192 cm player tile. X faces forward in the shared bind pose.
// Hidden kits and printed numbers take the clean path. Keep the weave normal.
if (Tile.z<=0.) return Shirt;
float2 p=clamp(float2(P.y+64.,P.z),float2(.5,.5),float2(127.5,191.5));
float2 uv=(Tile.xy+p)/float2(512.,960.);
float4 rub=Texture2DSampleLevel(Transfer,TransferSampler,uv,0.);
float front=smoothstep(-3.,6.,P.x);
float2 load=lerp(rub.ga,rub.rb,front);
// The microtexture breaks up the brush edges and follows the same folds
// in the fabric throughout the play. The mask supplies all actual coverage.
float2 cloth=float2(P.y+.51*P.x,P.z+.17*P.x)*.019+Tile.xy*.011;
float3 n=Texture2DSample(Grain,GrainSampler,cloth).rgb;
float pores=smoothstep(.15,.86,.52*n.r+.29*n.g+.19*n.b);
float lift=saturate(.13+.95*pores+.17*n.g);
float3 grass=Shirt*float3(.54,.65,.32)+float3(.034,.049,.009);
float3 clay=float3(.100,.049,.018)*(.47+n.r*.82+n.g*.35);
float3 stain=lerp(Shirt,grass,saturate(load.x*lift));
return lerp(stain,clay,saturate(load.y*lift*.94));
""",dict(P=rest,Tile=tile,Transfer=marks,Grain=soil,Shirt=tint))
        prop(dye,"BASE_COLOR")
        prop(gain(dye,.115,-260,-270),"EMISSIVE_COLOR")
        for param,val in (("Roughness",.62),("Metallic",0.)):
            prop(node("ScalarParameter",-310,150,parameter_name=param,default_value=val),param.upper())
        weave=node("TextureSample",-330,510,texture=lib.load_asset("/Game/Yard/Pro/T_Weave_N"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        prop(weave,"NORMAL")
        lib.save_loaded_asset(mat,False)
        continue

    light = key in ("Board", "Market", "Windows", "Dusk", "Light")
    mat.set_editor_property("two_sided", True)
    if light:
        mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    color = node("VertexColor", -1390, 120)
    if key in textures:
        albedo = node("TextureSample", -1400, -170, texture=textures[key])
        color = mul(albedo, color, -930, -160)
    if key in ("Pitch", "Apron", "Endzones", "FieldPaint"):
        coord = node("TextureCoordinate", -1660, 450, coordinate_index=1)
        normal = node(
            "TextureSample",
            -1100,
            510,
            texture=textures["Fibre"],
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
        )
        connect(coord, normal, "UVs")

        grain = node("TextureSample", -1120, 1360, texture=textures["Filament"])
        connect(coord, grain, "UVs")
        v = node("Add", -700, 1360, const_b=0.63)
        connect(gain(grain, 0.92, -950, 1360), v)
        color = mul(color, v, -600, -70)
        if key!="Apron":
            # XY remain in world centimetres through painted yard lines and both
            # end zones. Reconstruct shoulders from accumulated soil, not time.
            stamp=node("TextureObjectParameter",-1250,1640,texture=textures["Clean"],
                       parameter_name="Tracks",sampler_type=masks)
            uv=shader("Field registration","return clamp((Coord*242.+float2(1059.2,2816.))/float2(11264.,5632.),.00015,.99985);",
                      dict(Coord=coord),u.CustomMaterialOutputType.CMOT_FLOAT2)
            field=shader("Stud pressure, shear and grain",
                         "return Texture2DSampleLevel(Map,MapSampler,UV,0.);",
                         dict(Map=stamp,UV=uv),u.CustomMaterialOutputType.CMOT_FLOAT4)
            relief=shader("Wet bed slope and displaced sod","""
float2 stepUV=float2(2.4/4096.,2.4/2048.);
float l=Texture2DSampleLevel(Map,MapSampler,UV-stepUV*float2(1.,0.),0.).g;
float r=Texture2DSampleLevel(Map,MapSampler,UV+stepUV*float2(1.,0.),0.).g;
float b=Texture2DSampleLevel(Map,MapSampler,UV-stepUV*float2(0.,1.),0.).g;
float t=Texture2DSampleLevel(Map,MapSampler,UV+stepUV*float2(0.,1.),0.).g;
// Displaced wet soil forms a continuous lip just outside a deep rut.
// Crossing the ridge again cuts it down and pushes the lip farther out.
float crest=max(max(l,r),max(b,t));
float bank=smoothstep(.15,.68,crest-Dent.g)*smoothstep(.28,.76,crest);
return float3(r-l,t-b,bank);
""",dict(Map=stamp,UV=uv,Dent=field))
            # Brown Mud 03, Rob Tuytel / Poly Haven CC0. The three maps
            # share world UVs so that cuts don't swim when the camera moves.
            clayuv=gain(coord,2.23,-1520,2140)
            def mudmap(slot,kind,y):
                n=node("TextureSample",-1080,y,texture=textures["brown_mud_03_"+slot+"_2k"],
                       sampler_type=kind)
                connect(clayuv,n,"UVs")
                return n
            albedo=mudmap("diff",u.MaterialSamplerType.SAMPLERTYPE_COLOR,2050)
            nrm=mudmap("nor_dx",u.MaterialSamplerType.SAMPLERTYPE_NORMAL,2310)
            arm=mudmap("arm",masks,2600)
            scalar=u.CustomMaterialOutputType.CMOT_FLOAT1
            # A shared wear alpha covers grass AND paint, including white
            # boundaries and dark logos. A deep cut removes 100% of the paint.
            mask=shader("Continuous smear and paint loss","""
float grain=saturate(.41*Blade.r+.44*Detail.r+.27*Detail.g);
float loosened=Dent.g*(.74+.58*grain)+Bank.z*(.18+.24*grain);
// Let fine, torn edges retain flecks of grass. A loaded centre
// must always reach full coverage on repeated passes over a line.
float fray=clamp((Clay.r-.09)*1.9,-.12,.14);
return smoothstep(.013,.32,loosened*(1.+fray*2.));
""",dict(Dent=field,Bank=relief,Detail=arm,Blade=grain,Clay=albedo),scalar)
            wet=shader("Water in compressed earth","""
float depth=smoothstep(.09,.67,Dent.g);
float smoothness=1.-Detail.g;
return saturate(Exposed*(.23+.64*depth+.46*smoothness+.13*Dent.r));
""",dict(Dent=field,Detail=arm,Exposed=mask),scalar)
            view=node("CameraVectorWS",-1190,2860)
            color=shader("Scuffed field and soaked earth","""
float fibre=saturate(Blade.r*1.4);
float2 drag=(Dent.ba*2.-1.)*Dent.r;
float lay=dot(drag,float2(.68,-.45));
float3 pressed=Grass*(1.-Dent.r*(.37-.16*fibre)+.24*lay);
float3 earth=Clay*float3(1.27,.91,.61)*(.61+.56*Detail.r);
// A thin film catches a cool reflection at grazing angles in the
// compressed, darkest troughs. Preserve the dry clay on the raised lip.
float pools=smoothstep(.52,.79,Dent.g)*smoothstep(.015,.15,.17-Clay.r);
float glancing=pow(saturate(1.-abs(Eye.z)),3.);
float3 soaked=earth*(1.14-.64*Water)*(1.-.26*pools);
soaked+=float3(.094,.13,.175)*glancing*Water*(.1+.90*pools);
return lerp(pressed,soaked,Exposed);
""",dict(Dent=field,Grass=color,Blade=grain,Clay=albedo,Detail=arm,Exposed=mask,Water=wet,Eye=view))
            normal=shader("Soft mud and directional turf","""
float2 drag=(Dent.ba*2.-1.)*Dent.r;
float2 grass=Fibre.xy*(1.-.57*Dent.r)+drag*.42;
float2 clay=Detail.xy*(.89-.49*Water);
return normalize(float3(lerp(grass,clay,Exposed)+Bank.xy*.29,lerp(Fibre.z,1.,Exposed)));
""",dict(Dent=field,Fibre=normal,Bank=relief,Detail=nrm,Exposed=mask,Water=wet))
            # Two independent channels store retained pigment and the
            # short-lived surface film. Both follow the same displaced turf.
            stain=node("TextureObjectParameter",-1200,3150,texture=textures["Clean"],
                       parameter_name="Stains",sampler_type=masks)
            film=shader("Capillary edges on grass blades","""
float2 film=Texture2DSampleLevel(Stain,StainSampler,UV,0.).rg;
float fibre=saturate(.48+1.45*(Blade.r-.45)+.42*Normal.x-.33*Normal.y);
float transfer=saturate(film.x*(.66+.75*fibre));
return float2(smoothstep(.018,.82,transfer),film.y*(.52+.48*fibre));
""",dict(Stain=stain,UV=uv,Blade=grain,Normal=normal),u.CustomMaterialOutputType.CMOT_FLOAT2)
            color=shader("Pigment beneath grass tips","""
float light=dot(Surface,float3(.28,.58,.14));
float3 pigment=lerp(float3(.038,.006,.0027),float3(.116,.0016,.0031),Film.y);
float3 dyed=pigment*(.35+1.95*sqrt(saturate(light)))*(.45+Blade.r);
float3 below=Surface*float3(.41,.055,.043);
return lerp(Surface,dyed+below*(1.-.85*Film.y),Film.x);
""",dict(Surface=color,Film=film,Blade=grain))
            prop(shader("Wet clay roughness",
                        "return lerp(lerp(.94,lerp(.37+.34*Detail.g,.105+.08*Detail.g,Water),Exposed),.21,Film.y);",
                        dict(Detail=arm,Water=wet,Exposed=mask,Film=film),scalar),"ROUGHNESS")
            prop(shader("Water glints","return lerp(.076,.61,max(Water,Film.y));",dict(Water=wet,Film=film),scalar),"SPECULAR")
            if key=="Pitch":
                prop(shader("Divot depth","return float3(0.,0.,-.50*Dent.r-1.84*Dent.g+.90*Bank.z);",
                            dict(Dent=field,Bank=relief)),"WORLD_POSITION_OFFSET")
        else:
            prop(node("Constant", -250, 570, r=0.076), "SPECULAR")
        prop(normal, "NORMAL")
    if key == "Fans":
        # Independent tempos per seat with a shared swell. Extra wrist
        # weight gives short cheers without carrying the feet off the tread.
        uv=node("TextureCoordinate",-1480,800)
        time=node("Time",-1460,510)
        prop(shader("Stand reactions","""
float phase=Seat.x*6.283185;
float pace=Clock*(2.2+.75*cos(phase*7.))+phase;
float swell=sin(Clock*1.71+phase*.32);
float cheer=smoothstep(.42,1.,sin(Clock*2.7+phase*3.));
return Seat.y * float3(3.4*sin(pace),2.9*cos(pace*.92+phase),2.3*swell+2.8*sin(pace*1.83))
    + max(0.,Seat.y-1.)*float3(3.*cos(pace),0.,9.*cheer);
""",dict(Seat=uv,Clock=time)),"WORLD_POSITION_OFFSET")
    if not light:
        prop(color, "BASE_COLOR")
        if key not in ("Pitch","Endzones","FieldPaint"):
            prop(node("Constant", -350, 170, r=0.94 if key != "Structure" else 0.63), "ROUGHNESS")
    strength = dict(
        Board=1.08, Market=1.53, Light=40, Windows=0.78, Dusk=1.0, Structure=0.12, Fans=0.17
    ).get(key, 0.095)
    prop(gain(color, strength, -365, -360), "EMISSIVE_COLOR")
    lib.save_loaded_asset(mat, False)
    u.log("FOUNDRY " + name)
u.log("FOUNDRY MATERIALS COMPLETE")
