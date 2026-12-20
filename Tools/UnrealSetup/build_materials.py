#!/usr/bin/env python3
"""
KartWorld UE5 Stylized Toon/PBR Material & Post-Process Builder (Phase 4).

Constructs the stylized art pipeline inside UE5 via `unreal.MaterialEditingLibrary`:
  - Material Functions:
      * /Game/KartWorld/Materials/Functions/MF_KW_ToonRamp
      * /Game/KartWorld/Materials/Functions/MF_KW_TartanArgyle
      * /Game/KartWorld/Materials/Functions/MF_KW_TrackFX
  - Master Materials (all with explicit CustomInput pins & parameter wiring):
      * /Game/KartWorld/Materials/M_KW_ToonMaster         (3-band cel-ramp, 0 Lumen cost)
      * /Game/KartWorld/Materials/M_KW_TartanArgyleMaster (Procedural Tartan/Argyle + ToonRamp)
      * /Game/KartWorld/Materials/M_KW_TrackFXMaster      (Syrup/Ice/BoostPad/CarnivalFX)
      * /Game/KartWorld/Materials/PP_KW_ToonOutline       (Depth+Normal Sobel ink post-process)
  - 31 Material Instances (`MI_KW_*`) covering all themes, karts, mounts,
    characters, Scottish tartan/argyle patterns, maple syrup flow, icy river
    shimmer, animated boost pads, and Brazil carnival glitter.

Supports `--dry-run` validation on Linux/CI without Unreal installed (audits
every HLSL `.ush` file in `Shaders/KartWorld/` and verifies all parent/param
mappings across all 31 Material Instances).
"""

from __future__ import annotations

import argparse
import os
import sys
from typing import Dict, List, Tuple

try:
    import unreal  # type: ignore
    HAS_UNREAL = True
except ImportError:
    unreal = None
    HAS_UNREAL = False


REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SHADERS_DIR = os.path.join(REPO_ROOT, "Shaders", "KartWorld")

REQUIRED_SHADER_FUNCTIONS: Dict[str, List[str]] = {
    "KartWorld_ToonRamp.ush": [
        "KW_ComputeToonBand",
        "KW_ComputeToonDiffuse",
        "KW_ComputeStylizedRim",
        "KW_ComputeToonSpecular",
        "KW_EvaluateToonShading",
    ],
    "KartWorld_InkOutline.ush": [
        "KW_DepthSobelEdge",
        "KW_NormalSobelEdge",
        "KW_OutlineDistanceFade",
        "KW_GetSplitScreenOutlineThickness",
        "KW_CompositeInkOutline",
    ],
    "KartWorld_TartanArgyle.ush": [
        "KW_ProceduralTartan",
        "KW_ProceduralArgyle",
    ],
    "KartWorld_TrackFX.ush": [
        "KW_MapleSyrupFlow",
        "KW_IcyRiverShimmer",
        "KW_BoostPadChevronScroll",
        "KW_CarnivalConfettiGlitter",
    ],
}

# Master material parameter schema (used both for UE5 node creation and dry-run validation)
MASTER_MATERIAL_SCHEMAS: Dict[str, Dict[str, object]] = {
    "M_KW_ToonMaster": {
        "vectors": {
            "BaseColor": (0.85, 0.85, 0.88, 1.0),
            "ShadowTint": (0.18, 0.28, 0.45, 1.0),
            "RimColor": (0.95, 0.97, 1.0, 1.0),
        },
        "scalars": {
            "Roughness": 0.45,
            "Metallic": 0.0,
            "ShadowThreshold": 0.12,
            "MidThreshold": 0.56,
            "RimIntensity": 0.65,
            "SplitScreenLumaBoost": 0.0,
        },
    },
    "M_KW_TartanArgyleMaster": {
        "vectors": {
            "BaseColor": (0.12, 0.20, 0.42, 1.0),
            "PrimaryColor": (0.74, 0.11, 0.16, 1.0),
            "SecondaryColor": (0.09, 0.36, 0.22, 1.0),
            "AccentColor": (0.08, 0.14, 0.30, 1.0),
            "OvercheckColor": (0.95, 0.78, 0.16, 1.0),
            "DiamondColorA": (0.56, 0.20, 0.68, 1.0),
            "DiamondColorB": (0.92, 0.88, 0.78, 1.0),
            "RakerLineColor": (0.96, 0.76, 0.16, 1.0),
            "ShadowTint": (0.16, 0.24, 0.38, 1.0),
            "RimColor": (0.92, 0.96, 1.0, 1.0),
        },
        "scalars": {
            "PatternMode": 0.0,  # 0 = Tartan, 1 = Argyle
            "TileScale": 4.0,
            "WeaveScale": 18.0,
            "EmissiveBoost": 0.0,
            "Roughness": 0.55,
            "Metallic": 0.05,
        },
    },
    "M_KW_TrackFXMaster": {
        "vectors": {
            "BaseColor": (0.20, 0.08, 0.04, 1.0),
            "DeepAmber": (0.56, 0.22, 0.02, 1.0),
            "GoldenHighlight": (0.98, 0.62, 0.10, 1.0),
            "BaseIceColor": (0.45, 0.84, 0.98, 1.0),
            "SparkleColor": (0.96, 0.99, 1.0, 1.0),
            "ChevronColor": (1.0, 0.48, 0.06, 1.0),
        },
        "scalars": {
            "FXMode": 0.0,  # 0=Syrup, 1=Ice, 2=BoostPad, 3=CarnivalGlitter
            "FlowSpeed": 0.45,
            "ScrollSpeed": 2.4,
            "ChevronCount": 3.0,
            "EmissiveBoost": 2.0,
            "Density": 24.0,
            "Roughness": 0.12,
        },
    },
}

MATERIAL_INSTANCES_SPEC: List[Dict[str, object]] = [
    # Theme Base Toon Instances
    {"name": "MI_KW_Toon_Canada", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.82, 0.14, 0.14, 1.0), "ShadowTint": (0.17, 0.28, 0.45, 1.0), "RimColor": (0.85, 0.94, 1.0, 1.0)}, "scalars": {"ShadowThreshold": 0.12, "MidThreshold": 0.56, "RimIntensity": 0.65}},
    {"name": "MI_KW_Toon_Scotland", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.12, 0.40, 0.24, 1.0), "ShadowTint": (0.15, 0.23, 0.35, 1.0), "RimColor": (0.78, 0.88, 1.0, 1.0)}, "scalars": {"ShadowThreshold": 0.10, "MidThreshold": 0.54, "RimIntensity": 0.72}},
    {"name": "MI_KW_Toon_Brazil", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.98, 0.84, 0.08, 1.0), "ShadowTint": (0.20, 0.24, 0.46, 1.0), "RimColor": (1.0, 0.94, 0.72, 1.0)}, "scalars": {"ShadowThreshold": 0.14, "MidThreshold": 0.58, "RimIntensity": 0.75}},
    {"name": "MI_KW_Toon_Global", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.90, 0.90, 0.92, 1.0), "ShadowTint": (0.20, 0.26, 0.40, 1.0), "RimColor": (1.0, 1.0, 1.0, 1.0)}, "scalars": {"ShadowThreshold": 0.12, "MidThreshold": 0.55, "RimIntensity": 0.60}},
    # Procedural Scottish Tartan & Argyle
    {"name": "MI_KW_Tartan_HighlandRed", "parent": "M_KW_TartanArgyleMaster", "shader_fn": "KW_ProceduralTartan", "vectors": {"PrimaryColor": (0.74, 0.11, 0.16, 1.0), "SecondaryColor": (0.09, 0.36, 0.22, 1.0), "OvercheckColor": (0.95, 0.78, 0.16, 1.0)}, "scalars": {"PatternMode": 0.0, "TileScale": 4.0, "WeaveScale": 18.0}},
    {"name": "MI_KW_Argyle_ThistleNavy", "parent": "M_KW_TartanArgyleMaster", "shader_fn": "KW_ProceduralArgyle", "vectors": {"BaseColor": (0.12, 0.20, 0.42, 1.0), "DiamondColorA": (0.56, 0.20, 0.68, 1.0), "DiamondColorB": (0.92, 0.88, 0.78, 1.0), "RakerLineColor": (0.96, 0.76, 0.16, 1.0)}, "scalars": {"PatternMode": 1.0, "TileScale": 3.5}},
    {"name": "MI_KW_Tartan_ShieldGlow", "parent": "M_KW_TartanArgyleMaster", "shader_fn": "KW_ProceduralArgyle", "vectors": {"BaseColor": (0.08, 0.75, 0.96, 1.0), "RakerLineColor": (0.98, 0.82, 0.18, 1.0)}, "scalars": {"PatternMode": 1.0, "TileScale": 5.0, "EmissiveBoost": 1.6}},
    # TrackFX Materials
    {"name": "MI_KW_MapleSyrup", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_MapleSyrupFlow", "vectors": {"DeepAmber": (0.56, 0.22, 0.02, 1.0), "GoldenHighlight": (0.98, 0.62, 0.10, 1.0)}, "scalars": {"FXMode": 0.0, "FlowSpeed": 0.45}},
    {"name": "MI_KW_IceRiver", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_IcyRiverShimmer", "vectors": {"BaseIceColor": (0.45, 0.84, 0.98, 1.0), "SparkleColor": (0.96, 0.99, 1.0, 1.0)}, "scalars": {"FXMode": 1.0, "Roughness": 0.08}},
    {"name": "MI_KW_BoostPad_Canada", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_BoostPadChevronScroll", "vectors": {"BaseColor": (0.20, 0.08, 0.04, 1.0), "ChevronColor": (1.0, 0.48, 0.06, 1.0)}, "scalars": {"FXMode": 2.0, "ScrollSpeed": 2.4, "ChevronCount": 3.0, "EmissiveBoost": 2.2}},
    {"name": "MI_KW_BoostPad_ScotlandTartan", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_BoostPadChevronScroll", "vectors": {"BaseColor": (0.09, 0.34, 0.20, 1.0), "ChevronColor": (0.98, 0.80, 0.14, 1.0)}, "scalars": {"FXMode": 2.0, "ScrollSpeed": 2.6, "ChevronCount": 3.0, "EmissiveBoost": 2.4}},
    {"name": "MI_KW_BoostPad_BrazilSamba", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_BoostPadChevronScroll", "vectors": {"BaseColor": (0.06, 0.24, 0.68, 1.0), "ChevronColor": (0.28, 1.0, 0.20, 1.0)}, "scalars": {"FXMode": 2.0, "ScrollSpeed": 2.8, "ChevronCount": 3.0, "EmissiveBoost": 2.5}},
    {"name": "MI_KW_CarnivalGlitter", "parent": "M_KW_TrackFXMaster", "shader_fn": "KW_CarnivalConfettiGlitter", "vectors": {"BaseColor": (0.92, 0.12, 0.54, 1.0)}, "scalars": {"FXMode": 3.0, "Density": 24.0}},
    # Dedicated Kart Instances
    {"name": "MI_KW_Kart_MiningCart", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.22, 0.24, 0.28, 1.0), "RimColor": (1.0, 0.82, 0.25, 1.0)}, "scalars": {"Metallic": 0.60, "Roughness": 0.40}},
    {"name": "MI_KW_Kart_LogFlume", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.48, 0.25, 0.12, 1.0), "RimColor": (0.55, 0.90, 1.0, 1.0)}, "scalars": {"Roughness": 0.68}},
    {"name": "MI_KW_Kart_SoccerTurbo", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.96, 0.98, 1.0, 1.0), "RimColor": (0.10, 0.95, 1.0, 1.0)}, "scalars": {"Roughness": 0.26}},
    {"name": "MI_KW_Kart_CocoBuggy", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.34, 0.20, 0.10, 1.0), "RimColor": (0.10, 0.82, 0.78, 1.0)}, "scalars": {"Roughness": 0.52}},
    # Dedicated Mount Instances
    {"name": "MI_KW_Mount_Moose", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.31, 0.19, 0.11, 1.0)}, "scalars": {"Roughness": 0.76}},
    {"name": "MI_KW_Mount_GrizzlyBear", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.36, 0.22, 0.12, 1.0)}, "scalars": {"Roughness": 0.80}},
    {"name": "MI_KW_Mount_ScottishSheep", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.94, 0.91, 0.85, 1.0)}, "scalars": {"Roughness": 0.90}},
    {"name": "MI_KW_Mount_Toucan", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.98, 0.46, 0.06, 1.0)}, "scalars": {"Roughness": 0.34}},
    {"name": "MI_KW_Mount_Capybara", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.52, 0.36, 0.22, 1.0)}, "scalars": {"Roughness": 0.78}},
    # Dedicated Character Instances
    {"name": "MI_KW_Char_Mountie", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.82, 0.09, 0.11, 1.0)}, "scalars": {"RimIntensity": 0.78}},
    {"name": "MI_KW_Char_Lumberjack", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.72, 0.08, 0.10, 1.0)}, "scalars": {"RimIntensity": 0.75}},
    {"name": "MI_KW_Char_Beaver", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.42, 0.25, 0.13, 1.0)}, "scalars": {"RimIntensity": 0.75}},
    {"name": "MI_KW_Char_HighlandShepherd", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.09, 0.36, 0.22, 1.0)}, "scalars": {"RimIntensity": 0.75}},
    {"name": "MI_KW_Char_Bagpiper", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.74, 0.11, 0.16, 1.0)}, "scalars": {"RimIntensity": 0.78}},
    {"name": "MI_KW_Char_ThistleKnight", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.56, 0.20, 0.68, 1.0)}, "scalars": {"Metallic": 0.72, "RimIntensity": 0.82}},
    {"name": "MI_KW_Char_CarnivalDancer", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.92, 0.12, 0.54, 1.0)}, "scalars": {"RimIntensity": 0.85}},
    {"name": "MI_KW_Char_BeachFootballer", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.99, 0.84, 0.07, 1.0)}, "scalars": {"RimIntensity": 0.80}},
    {"name": "MI_KW_Char_JungleExplorer", "parent": "M_KW_ToonMaster", "vectors": {"BaseColor": (0.69, 0.61, 0.42, 1.0)}, "scalars": {"RimIntensity": 0.75}},
]


def validate_hlsl_shaders() -> List[str]:
    errors: List[str] = []
    for fname, req_fns in REQUIRED_SHADER_FUNCTIONS.items():
        path = os.path.join(SHADERS_DIR, fname)
        if not os.path.isfile(path):
            errors.append(f"Missing HLSL shader file: {path}")
            continue
        text = open(path, "r", encoding="utf-8").read()
        if text.count("{") != text.count("}"):
            errors.append(f"Unbalanced braces in {fname}")
        if text.count("#ifndef") != text.count("#endif"):
            errors.append(f"Unbalanced #ifndef/#endif include guards in {fname}")
        for fn in req_fns:
            if fn not in text:
                errors.append(f"Missing required HLSL function '{fn}' in {fname}")

    # Verify every MI references a valid master material and valid parameter names
    for spec in MATERIAL_INSTANCES_SPEC:
        parent = str(spec["parent"])
        if parent not in MASTER_MATERIAL_SCHEMAS:
            errors.append(f"{spec['name']} references unknown master material '{parent}'")
            continue
        schema = MASTER_MATERIAL_SCHEMAS[parent]
        for vparam in dict(spec.get("vectors", {})).keys():
            if vparam not in schema["vectors"]:
                errors.append(f"{spec['name']} overrides undeclared vector param '{vparam}' on {parent}")
        for sparam in dict(spec.get("scalars", {})).keys():
            if sparam not in schema["scalars"]:
                errors.append(f"{spec['name']} overrides undeclared scalar param '{sparam}' on {parent}")
    return errors


def _wire_custom_node_params(
    mat: object,
    custom_node: object,
    vectors: Dict[str, Tuple[float, float, float, float]],
    scalars: Dict[str, float],
    extra_exprs: Dict[str, object],
) -> None:
    """Declare unreal.CustomInput pins and connect Vector/Scalar/Builtin expressions."""
    mel = unreal.MaterialEditingLibrary
    input_names = list(vectors.keys()) + list(scalars.keys()) + list(extra_exprs.keys())
    custom_inputs = []
    for name in input_names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        custom_inputs.append(ci)
    custom_node.set_editor_property("inputs", custom_inputs)

    y_cursor = -400
    for name, rgba in vectors.items():
        vp = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -680, y_cursor)
        vp.set_editor_property("parameter_name", name)
        vp.set_editor_property("default_value", unreal.LinearColor(*rgba))
        mel.connect_material_expressions(vp, "", custom_node, name)
        y_cursor += 140

    for name, val in scalars.items():
        sp = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -680, y_cursor)
        sp.set_editor_property("parameter_name", name)
        sp.set_editor_property("default_value", float(val))
        mel.connect_material_expressions(sp, "", custom_node, name)
        y_cursor += 90

    for name, expr in extra_exprs.items():
        mel.connect_material_expressions(expr, "", custom_node, name)


def _create_master_materials_ue5() -> Dict[str, object]:
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat_factory = unreal.MaterialFactoryNew()
    mel = unreal.MaterialEditingLibrary
    created: Dict[str, object] = {}

    def _get_or_create_mat(name: str) -> object:
        path = f"/Game/KartWorld/Materials/{name}"
        m = unreal.EditorAssetLibrary.load_asset(path)
        if m is None:
            m = asset_tools.create_asset(name, "/Game/KartWorld/Materials", unreal.Material, mat_factory)
        mel.delete_all_material_expressions(m)
        return m

    # 1. M_KW_ToonMaster
    toon_mat = _get_or_create_mat("M_KW_ToonMaster")
    toon_mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    toon_custom = mel.create_material_expression(toon_mat, unreal.MaterialExpressionCustom, -260, 0)
    toon_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    toon_custom.set_editor_property("description", "KW_ToonShading")
    toon_custom.set_editor_property("include_file_paths", ["/Project/KartWorld/KartWorld_ToonRamp.ush"])
    toon_custom.set_editor_property(
        "code",
        "return KW_EvaluateToonShading(BaseColor.rgb, ShadowTint.rgb, NormalWS, ViewDirWS, "
        "float3(0.45, 0.35, 0.82), float3(1.0, 0.97, 0.90), Roughness, Metallic, "
        "ShadowThreshold, MidThreshold, 0.04, RimIntensity, RimColor.rgb, SplitScreenLumaBoost);",
    )
    _wire_custom_node_params(
        toon_mat,
        toon_custom,
        MASTER_MATERIAL_SCHEMAS["M_KW_ToonMaster"]["vectors"],
        MASTER_MATERIAL_SCHEMAS["M_KW_ToonMaster"]["scalars"],
        {
            "NormalWS": mel.create_material_expression(toon_mat, unreal.MaterialExpressionPixelNormalWS, -520, 320),
            "ViewDirWS": mel.create_material_expression(toon_mat, unreal.MaterialExpressionCameraVectorWS, -520, 420),
        },
    )
    mel.connect_material_property(toon_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(toon_mat)
    unreal.EditorAssetLibrary.save_loaded_asset(toon_mat)
    created["M_KW_ToonMaster"] = toon_mat

    # 2. M_KW_TartanArgyleMaster
    ta_mat = _get_or_create_mat("M_KW_TartanArgyleMaster")
    ta_mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    ta_custom = mel.create_material_expression(ta_mat, unreal.MaterialExpressionCustom, -260, 0)
    ta_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ta_custom.set_editor_property("description", "KW_TartanArgyle")
    ta_custom.set_editor_property(
        "include_file_paths",
        ["/Project/KartWorld/KartWorld_TartanArgyle.ush", "/Project/KartWorld/KartWorld_ToonRamp.ush"],
    )
    ta_custom.set_editor_property(
        "code",
        "float3 pat = (PatternMode < 0.5f) "
        "? KW_ProceduralTartan(UV, TileScale, PrimaryColor.rgb, SecondaryColor.rgb, AccentColor.rgb, OvercheckColor.rgb, WeaveScale) "
        ": KW_ProceduralArgyle(UV, TileScale, float2(1.0f, 1.45f), BaseColor.rgb, DiamondColorA.rgb, DiamondColorB.rgb, RakerLineColor.rgb); "
        "float3 lit = KW_EvaluateToonShading(pat, ShadowTint.rgb, NormalWS, ViewDirWS, "
        "float3(0.45, 0.35, 0.82), float3(1.0, 0.97, 0.90), Roughness, Metallic, 0.12, 0.56, 0.04, 0.65, RimColor.rgb, 0.0); "
        "return lit + pat * EmissiveBoost;",
    )
    _wire_custom_node_params(
        ta_mat,
        ta_custom,
        MASTER_MATERIAL_SCHEMAS["M_KW_TartanArgyleMaster"]["vectors"],
        MASTER_MATERIAL_SCHEMAS["M_KW_TartanArgyleMaster"]["scalars"],
        {
            "UV": mel.create_material_expression(ta_mat, unreal.MaterialExpressionTextureCoordinate, -520, 220),
            "NormalWS": mel.create_material_expression(ta_mat, unreal.MaterialExpressionPixelNormalWS, -520, 320),
            "ViewDirWS": mel.create_material_expression(ta_mat, unreal.MaterialExpressionCameraVectorWS, -520, 420),
        },
    )
    mel.connect_material_property(ta_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(ta_mat)
    unreal.EditorAssetLibrary.save_loaded_asset(ta_mat)
    created["M_KW_TartanArgyleMaster"] = ta_mat

    # 3. M_KW_TrackFXMaster
    fx_mat = _get_or_create_mat("M_KW_TrackFXMaster")
    fx_mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fx_custom = mel.create_material_expression(fx_mat, unreal.MaterialExpressionCustom, -260, 0)
    fx_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    fx_custom.set_editor_property("description", "KW_TrackFX")
    fx_custom.set_editor_property("include_file_paths", ["/Project/KartWorld/KartWorld_TrackFX.ush"])
    fx_custom.set_editor_property(
        "code",
        "float outR = Roughness; "
        "if (FXMode < 0.5f) return KW_MapleSyrupFlow(UV, TimeSec, FlowSpeed, DeepAmber.rgb, GoldenHighlight.rgb, outR); "
        "if (FXMode < 1.5f) return KW_IcyRiverShimmer(UV, NormalWS, ViewDirWS, TimeSec, BaseIceColor.rgb, SparkleColor.rgb); "
        "if (FXMode < 2.5f) return KW_BoostPadChevronScroll(UV, TimeSec, ScrollSpeed, ChevronCount, BaseColor.rgb, ChevronColor.rgb, EmissiveBoost); "
        "return KW_CarnivalConfettiGlitter(UV, ViewDirWS, TimeSec, Density, BaseColor.rgb);",
    )
    _wire_custom_node_params(
        fx_mat,
        fx_custom,
        MASTER_MATERIAL_SCHEMAS["M_KW_TrackFXMaster"]["vectors"],
        MASTER_MATERIAL_SCHEMAS["M_KW_TrackFXMaster"]["scalars"],
        {
            "UV": mel.create_material_expression(fx_mat, unreal.MaterialExpressionTextureCoordinate, -520, 140),
            "TimeSec": mel.create_material_expression(fx_mat, unreal.MaterialExpressionTime, -520, 220),
            "NormalWS": mel.create_material_expression(fx_mat, unreal.MaterialExpressionPixelNormalWS, -520, 300),
            "ViewDirWS": mel.create_material_expression(fx_mat, unreal.MaterialExpressionCameraVectorWS, -520, 380),
        },
    )
    mel.connect_material_property(fx_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(fx_mat)
    unreal.EditorAssetLibrary.save_loaded_asset(fx_mat)
    created["M_KW_TrackFXMaster"] = fx_mat

    # 4. PP_KW_ToonOutline (Post-Process 3x3 Depth + WorldNormal Sobel Ink Outline)
    pp_mat = _get_or_create_mat("PP_KW_ToonOutline")
    pp_mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    pp_mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_BEFORE_TONEMAPPING)
    pp_custom = mel.create_material_expression(pp_mat, unreal.MaterialExpressionCustom, -260, 0)
    pp_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pp_custom.set_editor_property("description", "KW_SobelInkOutline")
    pp_custom.set_editor_property("include_file_paths", ["/Project/KartWorld/KartWorld_InkOutline.ush"])
    pp_custom.set_editor_property(
        "code",
        "float2 centerUV = GetDefaultSceneTextureUV(Parameters, 1);\n"
        "float thickness = KW_GetSplitScreenOutlineThickness(BaseThicknessPx, ActiveViewportCount);\n"
        "float2 texel = View.BufferSizeAndInvSize.zw * thickness;\n"
        "float d[9];\n"
        "float3 n[9];\n"
        "int idx = 0;\n"
        "[unroll]\n"
        "for (int oy = -1; oy <= 1; ++oy)\n"
        "{\n"
        "    [unroll]\n"
        "    for (int ox = -1; ox <= 1; ++ox)\n"
        "    {\n"
        "        float2 uv = centerUV + float2((float)ox, (float)oy) * texel;\n"
        "        d[idx] = SceneTextureLookup(uv, 1, false).r;\n"
        "        n[idx] = SceneTextureLookup(uv, 8, false).rgb;\n"
        "        idx++;\n"
        "    }\n"
        "}\n"
        "float depthEdge = KW_DepthSobelEdge(d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], DepthThreshold, GrazingScale);\n"
        "float normalEdge = KW_NormalSobelEdge(n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], n[8], NormalThreshold);\n"
        "float stencilMask = SceneTextureLookup(centerUV, 25, false).r;\n"
        "return KW_CompositeInkOutline(SceneColor.rgb, depthEdge, normalEdge, d[4], InkColor.rgb, InkOpacity, 4500.0f, 14000.0f, stencilMask);",
    )
    scene_col = mel.create_material_expression(pp_mat, unreal.MaterialExpressionSceneTexture, -640, -180)
    scene_col.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    _wire_custom_node_params(
        pp_mat,
        pp_custom,
        {"InkColor": (0.08, 0.10, 0.16, 1.0)},
        {
            "BaseThicknessPx": 2.0,
            "ActiveViewportCount": 1.0,
            "DepthThreshold": 0.18,
            "NormalThreshold": 0.65,
            "GrazingScale": 1.0,
            "InkOpacity": 0.85,
        },
        {"SceneColor": scene_col},
    )
    mel.connect_material_property(pp_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(pp_mat)
    unreal.EditorAssetLibrary.save_loaded_asset(pp_mat)
    created["PP_KW_ToonOutline"] = pp_mat

    # 5. Material Functions (MF_KW_ToonRamp, MF_KW_TartanArgyle, MF_KW_TrackFX)
    mf_factory = unreal.MaterialFunctionFactoryNew()
    for mf_name in ("MF_KW_ToonRamp", "MF_KW_TartanArgyle", "MF_KW_TrackFX"):
        mf_path = f"/Game/KartWorld/Materials/Functions/{mf_name}"
        if not unreal.EditorAssetLibrary.does_asset_exist(mf_path):
            mf = asset_tools.create_asset(mf_name, "/Game/KartWorld/Materials/Functions", unreal.MaterialFunction, mf_factory)
            unreal.EditorAssetLibrary.save_loaded_asset(mf)
    return created


def build_all_materials(dry_run: bool = False) -> Tuple[bool, Dict[str, object]]:
    errors = validate_hlsl_shaders()
    if HAS_UNREAL and not dry_run and not errors:
        masters = _create_master_materials_ue5()
        asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
        mi_factory = unreal.MaterialInstanceConstantFactoryNew()
        mel = unreal.MaterialEditingLibrary

        for spec in MATERIAL_INSTANCES_SPEC:
            mi_name = str(spec["name"])
            mi_pkg = "/Game/KartWorld/Materials/Instances"
            mi_full = f"{mi_pkg}/{mi_name}"
            mi = unreal.EditorAssetLibrary.load_asset(mi_full)
            if mi is None:
                mi = asset_tools.create_asset(mi_name, mi_pkg, unreal.MaterialInstanceConstant, mi_factory)
            mel.set_material_instance_parent(mi, masters[str(spec["parent"])])
            for k, rgba in dict(spec.get("vectors", {})).items():
                mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*rgba))
            for k, val in dict(spec.get("scalars", {})).items():
                mel.set_material_instance_scalar_parameter_value(mi, k, float(val))
            unreal.EditorAssetLibrary.save_loaded_asset(mi)

    summary = {
        "mode": "unreal_editor" if (HAS_UNREAL and not dry_run) else "dry_run",
        "shaders_verified": len(REQUIRED_SHADER_FUNCTIONS),
        "material_functions": ["MF_KW_ToonRamp", "MF_KW_TartanArgyle", "MF_KW_TrackFX"],
        "master_materials": ["M_KW_ToonMaster", "M_KW_TartanArgyleMaster", "M_KW_TrackFXMaster", "PP_KW_ToonOutline"],
        "material_instances": len(MATERIAL_INSTANCES_SPEC),
        "errors": errors,
    }
    return len(errors) == 0, summary


def main() -> int:
    parser = argparse.ArgumentParser(description="KartWorld UE5 Material & Shader Pipeline Builder")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    ok, summary = build_all_materials(dry_run=args.dry_run or (not HAS_UNREAL))
    print(f"[build_materials] mode={summary['mode']} shaders={summary['shaders_verified']} "
          f"masters={len(summary['master_materials'])} instances={summary['material_instances']} ok={ok}")
    if not ok:
        for err in summary["errors"]:
            print(f"  ERROR: {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
