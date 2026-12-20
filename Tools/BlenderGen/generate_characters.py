#!/usr/bin/env python3
"""
KartWorld Procedural Stylized Characters Generator (Phase 2).

Generates all 9 cartoony stylized racers in seated kart-driving pose with
humanoid skeletal rigs, UE5 sockets, clean UVs, materials, and LOD0/1/2
meshes into Content/KartWorld/Meshes/Characters/:
  1. SK_Char_Mountie          (Canada)
  2. SK_Char_Lumberjack       (Canada)
  3. SK_Char_Beaver           (Canada)
  4. SK_Char_HighlandShepherd (Scotland)
  5. SK_Char_Bagpiper         (Scotland)
  6. SK_Char_ThistleKnight    (Scotland)
  7. SK_Char_CarnivalDancer   (Brazil)
  8. SK_Char_BeachFootballer  (Brazil)
  9. SK_Char_JungleExplorer   (Brazil)
"""

from __future__ import annotations

import math
import os
import sys
from typing import Dict, List

_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

from kartworld_bpy_utils import (  # noqa: E402
    KartWorldAssetBuilder,
    parse_cli_args,
    write_category_manifest,
)


def _add_humanoid_rig_and_sockets(b: KartWorldAssetBuilder) -> None:
    """Attach standard seated-driver humanoid rig and UE5 attachment sockets."""
    b.add_bone("Root", (0.0, 0.0, 0.0), (0.0, 0.0, 0.14), None)
    b.add_bone("Pelvis", (0.0, 0.0, 0.14), (0.0, 0.0, 0.34), "Root")
    b.add_bone("Spine", (0.0, 0.0, 0.34), (0.0, 0.0, 0.56), "Pelvis")
    b.add_bone("Chest", (0.0, 0.0, 0.56), (0.0, 0.0, 0.72), "Spine")
    b.add_bone("Neck", (0.0, 0.0, 0.72), (0.0, 0.0, 0.80), "Chest")
    b.add_bone("Head", (0.0, 0.0, 0.80), (0.0, 0.0, 1.14), "Neck")
    for side, tag in ((-1.0, "L"), (1.0, "R")):
        b.add_bone(f"UpperArm_{tag}", (side * 0.24, 0.0, 0.64), (side * 0.26, -0.20, 0.54), "Chest")
        b.add_bone(f"Forearm_{tag}", (side * 0.26, -0.20, 0.54), (side * 0.18, -0.40, 0.56), f"UpperArm_{tag}")
        b.add_bone(f"Hand_{tag}", (side * 0.18, -0.40, 0.56), (side * 0.15, -0.48, 0.56), f"Forearm_{tag}")
        b.add_bone(f"Thigh_{tag}", (side * 0.14, 0.0, 0.16), (side * 0.16, -0.28, 0.16), "Pelvis")
        b.add_bone(f"Calf_{tag}", (side * 0.16, -0.28, 0.16), (side * 0.16, -0.34, -0.10), f"Thigh_{tag}")

    b.add_socket("SOCKET_Attach_Root", (0.0, 0.0, 0.0), parent_bone="Root")
    b.add_socket("SOCKET_Head", (0.0, 0.0, 1.08), parent_bone="Head")
    b.add_socket("SOCKET_Hand_L", (-0.16, -0.44, 0.56), parent_bone="Hand_L")
    b.add_socket("SOCKET_Hand_R", (0.16, -0.44, 0.56), parent_bone="Hand_R")


def _add_stylized_seated_body(
    b: KartWorldAssetBuilder,
    torso_mat: str,
    pants_mat: str,
    skin_mat: str,
    boot_mat: str,
    glove_mat: str,
    head_radius: float = 0.23,
    with_eyes: bool = True,
) -> None:
    """Chunky expressive arcade-racer proportions (large readable head in 4P split-screen)."""
    # Seated pelvis & torso
    b.add_sphere(radius=0.22, location=(0.0, 0.0, 0.18), scale=(1.12, 0.95, 0.78), mat=pants_mat, segments=12, rings=8, name="Pelvis")
    b.add_cylinder(radius=0.21, radius_top=0.24, depth=0.46, location=(0.0, 0.0, 0.46), scale=(1.08, 0.86, 1.0), mat=torso_mat, segments=14, name="Torso")
    # Seated forward-reaching driving arms & mittens/gloves
    for side in (-1.0, 1.0):
        b.add_tube(
            [(side * 0.25, 0.02, 0.62), (side * 0.28, -0.20, 0.54), (side * 0.17, -0.40, 0.56)],
            [0.085, 0.075, 0.065], mat=torso_mat, segments=8, name="Arm",
        )
        b.add_sphere(radius=0.075, location=(side * 0.16, -0.44, 0.56), mat=glove_mat, segments=8, rings=6, name="Hand")
        # Bent seated legs & boots
        b.add_tube(
            [(side * 0.13, -0.02, 0.16), (side * 0.16, -0.28, 0.16), (side * 0.16, -0.34, -0.08)],
            [0.095, 0.085, 0.075], mat=pants_mat, segments=8, name="Leg",
        )
        b.add_sphere(radius=0.09, location=(side * 0.16, -0.38, -0.11), scale=(0.95, 1.35, 0.72), mat=boot_mat, segments=8, rings=6, name="Boot")

    # Expressive oversized stylized cartoon head
    b.add_sphere(radius=head_radius, location=(0.0, -0.02, 0.94), scale=(0.98, 1.02, 1.04), mat=skin_mat, segments=16, rings=10, name="Head")
    if with_eyes:
        b.add_cartoon_eyes((0.0, -0.22, 0.97), spacing=0.14, eye_radius=0.048)
        # Cute stylized nose
        b.add_sphere(radius=0.042, location=(0.0, -0.26, 0.92), mat=skin_mat, segments=8, rings=5, name="Nose")


def build_mountie(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_Mountie", category="Characters", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_ScarletTunic", "mountie_red", roughness=0.55)
    b.define_material("M_Breeches", "navy_blue", roughness=0.65)
    b.define_material("M_Skin", "skin_light", roughness=0.50)
    b.define_material("M_Leather", "dark_wood", roughness=0.45)
    b.define_material("M_Gold", "gold", metallic=0.82, roughness=0.25)
    b.define_material("M_Stetson", "khaki", roughness=0.72)
    b.define_material("M_Mustache", "moose_brown", roughness=0.75)

    _add_stylized_seated_body(b, "M_ScarletTunic", "M_Breeches", "M_Skin", "M_Leather", "M_Leather")
    # Sam Browne diagonal belt + gold buttons
    b.add_box(size=(0.06, 0.44, 0.48), location=(0.0, -0.02, 0.48), rotation_deg=(0.0, 36.0, 0.0), mat="M_Leather", name="SamBrowneBelt")
    for bz in (0.36, 0.48, 0.60):
        b.add_sphere(radius=0.025, location=(0.0, -0.21, bz), mat="M_Gold", segments=8, rings=4, name="GoldButton")
    # Heroic curling handlebar mustache
    for side in (-1.0, 1.0):
        b.add_tube([(0.0, -0.25, 0.87), (side * 0.10, -0.26, 0.85), (side * 0.18, -0.22, 0.89)], [0.036, 0.032, 0.015], mat="M_Mustache", segments=6, name="Mustache")
    # Wide-brimmed Mountie campaign Stetson hat
    b.add_cylinder(radius=0.38, depth=0.035, location=(0.0, -0.02, 1.12), mat="M_Stetson", segments=18, name="HatBrim")
    b.add_cone(radius_bottom=0.21, radius_top=0.07, depth=0.24, location=(0.0, -0.02, 1.24), mat="M_Stetson", segments=12, name="HatCrown")
    b.add_torus(major_radius=0.20, minor_radius=0.025, location=(0.0, -0.02, 1.15), mat="M_Leather", major_segments=14, minor_segments=6, name="HatBand")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_lumberjack(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_Lumberjack", category="Characters", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_FlannelRed", "flannel_red", roughness=0.78)
    b.define_material("M_FlannelBlack", "charcoal", roughness=0.78)
    b.define_material("M_Denim", "navy_blue", roughness=0.80)
    b.define_material("M_Skin", "skin_light", roughness=0.52)
    b.define_material("M_Beard", "dark_wood", roughness=0.85)
    b.define_material("M_Boot", "moose_brown", roughness=0.65)
    b.define_material("M_Steel", "steel", metallic=0.82, roughness=0.28)
    b.define_material("M_Cedar", "cedar_wood", roughness=0.68)

    _add_stylized_seated_body(b, "M_FlannelRed", "M_Denim", "M_Skin", "M_Boot", "M_Boot")
    # Plaid chest bands & suspenders
    b.add_box(size=(0.48, 0.40, 0.08), location=(0.0, 0.0, 0.44), mat="M_FlannelBlack", name="PlaidStripe")
    for sx in (-0.12, 0.12):
        b.add_box(size=(0.05, 0.42, 0.44), location=(sx, 0.0, 0.48), mat="M_FlannelBlack", name="Suspender")
    # Giant bushy cartoon lumberjack beard
    b.add_sphere(radius=0.21, location=(0.0, -0.14, 0.80), scale=(1.05, 0.88, 1.08), mat="M_Beard", segments=12, rings=8, name="BushyBeard")
    # Knitted red Canadian toque beanie with pom-pom
    b.add_sphere(radius=0.24, location=(0.0, -0.02, 1.06), scale=(1.02, 1.04, 0.88), mat="M_FlannelRed", segments=14, rings=8, name="ToqueCap")
    b.add_torus(major_radius=0.23, minor_radius=0.055, location=(0.0, -0.02, 1.05), mat="M_FlannelBlack", major_segments=14, minor_segments=6, name="ToqueCuff")
    b.add_sphere(radius=0.075, location=(0.0, 0.04, 1.29), mat="M_FlannelRed", segments=8, rings=6, name="ToquePom")
    # Mini lumber axe strapped to back
    b.add_cylinder(radius=0.025, depth=0.62, location=(0.06, 0.24, 0.56), rotation_deg=(0.0, 28.0, 0.0), mat="M_Cedar", segments=8, name="AxeHandle")
    b.add_box(size=(0.20, 0.05, 0.14), location=(0.20, 0.24, 0.78), rotation_deg=(0.0, 28.0, 0.0), mat="M_Steel", bevel=0.015, name="AxeHead")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_beaver(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_Beaver", category="Characters", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_BeaverFur", "beaver_brown", roughness=0.82)
    b.define_material("M_BellyTan", "antler_tan", roughness=0.78)
    b.define_material("M_TailDark", "dark_wood", roughness=0.55)
    b.define_material("M_Teeth", "snow_white", roughness=0.20)
    b.define_material("M_CapRed", "flannel_red", roughness=0.70)
    b.define_material("M_Nose", "charcoal", roughness=0.30)

    _add_stylized_seated_body(b, "M_BeaverFur", "M_BeaverFur", "M_BeaverFur", "M_TailDark", "M_TailDark", head_radius=0.25)
    # Plump tan belly patch
    b.add_sphere(radius=0.19, location=(0.0, -0.14, 0.44), scale=(0.95, 0.68, 1.15), mat="M_BellyTan", segments=12, rings=8, name="BeaverBelly")
    # Big chubby cheeks, button nose & giant buck teeth!
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.10, location=(side * 0.11, -0.22, 0.88), mat="M_BellyTan", segments=10, rings=6, name="BeaverCheek")
        b.add_sphere(radius=0.065, location=(side * 0.21, -0.02, 1.12), mat="M_BeaverFur", segments=8, rings=5, name="BeaverEar")
        b.add_box(size=(0.048, 0.03, 0.11), location=(side * 0.032, -0.28, 0.80), mat="M_Teeth", bevel=0.008, name="BuckTooth")
    b.add_sphere(radius=0.055, location=(0.0, -0.30, 0.93), scale=(1.2, 0.9, 0.85), mat="M_Nose", segments=8, rings=5, name="BeaverNose")
    # Iconic flat paddle tail sticking out behind seat
    b.add_sphere(radius=0.24, location=(0.0, 0.36, 0.16), scale=(0.75, 1.48, 0.18), rotation_deg=(18.0, 0.0, 0.0), mat="M_TailDark", segments=12, rings=6, name="PaddleTail")
    # Cheeky miniature lumberjack cap
    b.add_sphere(radius=0.17, location=(0.0, -0.02, 1.14), scale=(1.0, 1.0, 0.72), mat="M_CapRed", segments=10, rings=6, name="MiniCap")
    b.add_box(size=(0.18, 0.14, 0.025), location=(0.0, -0.16, 1.13), mat="M_TailDark", name="CapVisor")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_highland_shepherd(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_HighlandShepherd", category="Characters", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_WoolSweater", "cream", roughness=0.88)
    b.define_material("M_TartanGreen", "tartan_green", roughness=0.72)
    b.define_material("M_TartanRed", "tartan_red", roughness=0.72)
    b.define_material("M_Skin", "skin_light", roughness=0.50)
    b.define_material("M_Hair", "toucan_orange", roughness=0.75)
    b.define_material("M_WoodCrook", "cedar_wood", roughness=0.65)
    b.define_material("M_Boot", "dark_wood", roughness=0.60)

    _add_stylized_seated_body(b, "M_WoolSweater", "M_TartanGreen", "M_Skin", "M_Boot", "M_Skin")
    # Plaid tartan sash across torso + flared kilt skirt
    b.add_box(size=(0.09, 0.44, 0.48), location=(0.0, 0.0, 0.48), rotation_deg=(0.0, -32.0, 0.0), mat="M_TartanRed", name="TartanSash")
    b.add_cone(radius_bottom=0.28, radius_top=0.20, depth=0.22, location=(0.0, 0.0, 0.20), mat="M_TartanRed", segments=14, name="Kilt")
    # Bushy ginger eyebrows & mustache
    for side in (-1.0, 1.0):
        b.add_box(size=(0.09, 0.04, 0.03), location=(side * 0.08, -0.24, 1.04), rotation_deg=(0.0, side * 12.0, 0.0), mat="M_Hair", name="Eyebrow")
    b.add_sphere(radius=0.12, location=(0.0, -0.24, 0.87), scale=(1.4, 0.55, 0.55), mat="M_Hair", segments=10, rings=6, name="GingerMustache")
    # Classic Tam o' Shanter Scottish beret with red pom-pom
    b.add_sphere(radius=0.29, location=(0.02, 0.0, 1.12), scale=(1.12, 1.08, 0.42), rotation_deg=(0.0, 10.0, 0.0), mat="M_TartanGreen", segments=16, rings=8, name="TamBeret")
    b.add_sphere(radius=0.065, location=(0.04, 0.0, 1.26), mat="M_TartanRed", segments=8, rings=6, name="TamPom")
    # Shepherd wooden crook slung on back
    b.add_tube([(0.12, 0.25, 0.22), (0.12, 0.25, 0.96), (0.18, 0.25, 1.10), (0.28, 0.25, 1.06), (0.28, 0.25, 0.96)], [0.026] * 5, mat="M_WoodCrook", segments=8, name="ShepherdCrook")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_bagpiper(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_Bagpiper", category="Characters", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_Doublet", "charcoal", roughness=0.58)
    b.define_material("M_TartanRed", "tartan_red", roughness=0.68)
    b.define_material("M_Silver", "chrome", metallic=0.88, roughness=0.22)
    b.define_material("M_Skin", "skin_light", roughness=0.48)
    b.define_material("M_RosyCheek", "coral_pink", roughness=0.45)
    b.define_material("M_Feather", "snow_white", roughness=0.60)
    b.define_material("M_Sporran", "cream", roughness=0.85)

    _add_stylized_seated_body(b, "M_Doublet", "M_TartanRed", "M_Skin", "M_Doublet", "M_Skin")
    # Silver ceremonial tunic buttons & shoulder epaulettes
    for side in (-1.0, 1.0):
        b.add_box(size=(0.14, 0.12, 0.04), location=(side * 0.25, 0.0, 0.69), mat="M_Silver", bevel=0.01, name="Epaulette")
        # Comedically puffed-up rosy bagpiper cheeks!
        b.add_sphere(radius=0.085, location=(side * 0.14, -0.20, 0.89), mat="M_RosyCheek", segments=10, rings=6, name="PuffedCheek")
    b.add_sphere(radius=0.11, location=(0.0, -0.22, 0.24), scale=(0.95, 0.6, 1.1), mat="M_Sporran", segments=10, rings=6, name="Sporran")
    # Tall feathered Highland bonnet (ostrich-plume style!)
    b.add_cylinder(radius=0.25, radius_top=0.29, depth=0.30, location=(0.0, 0.0, 1.22), mat="M_Doublet", segments=14, name="FeatherBonnet")
    b.add_torus(major_radius=0.24, minor_radius=0.04, location=(0.0, 0.0, 1.09), mat="M_TartanRed", major_segments=14, minor_segments=6, name="BonnetBand")
    b.add_sphere(radius=0.10, location=(-0.22, -0.06, 1.32), scale=(0.6, 0.8, 1.6), mat="M_Feather", segments=8, rings=6, name="HacklePlume")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_thistle_knight(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_ThistleKnight", category="Characters", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_SteelPlate", "steel", metallic=0.85, roughness=0.28)
    b.define_material("M_DarkVisor", "charcoal", metallic=0.40, roughness=0.35)
    b.define_material("M_AngryGlow", "neon_orange", roughness=0.20, emissive=(1.0, 0.35, 0.05), emissive_strength=1.5)
    b.define_material("M_ThistlePurple", "thistle_purple", roughness=0.45)
    b.define_material("M_ThistleGreen", "tartan_green", roughness=0.55)
    b.define_material("M_ArgyleGold", "argyle_gold", metallic=0.70, roughness=0.30)

    _add_stylized_seated_body(b, "M_SteelPlate", "M_SteelPlate", "M_SteelPlate", "M_SteelPlate", "M_SteelPlate", head_radius=0.25, with_eyes=False)
    # Chunky spiked armored pauldrons
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.16, location=(side * 0.28, 0.0, 0.66), scale=(1.1, 1.0, 0.85), mat="M_SteelPlate", segments=10, rings=6, name="Pauldron")
        b.add_cone(radius_bottom=0.04, radius_top=0.008, depth=0.12, location=(side * 0.38, 0.0, 0.72), rotation_deg=(0.0, side * 55.0, 0.0), mat="M_ArgyleGold", segments=8, name="PauldronSpike")
    # Bucket knight helmet + fierce V-shaped angry glowing visor slit!
    b.add_cylinder(radius=0.25, radius_top=0.23, depth=0.36, location=(0.0, -0.02, 0.98), mat="M_SteelPlate", segments=14, name="KnightHelm")
    b.add_box(size=(0.30, 0.08, 0.09), location=(0.0, -0.24, 0.98), mat="M_DarkVisor", name="VisorSlit")
    for side in (-1.0, 1.0):
        b.add_box(size=(0.09, 0.04, 0.03), location=(side * 0.075, -0.28, 0.98), rotation_deg=(0.0, side * 22.0, 0.0), mat="M_AngryGlow", name="AngryEyeSlit")
    # Iconic giant spiky purple Scottish Thistle crest plume on helmet!
    b.add_sphere(radius=0.14, location=(0.0, 0.0, 1.22), mat="M_ThistleGreen", segments=10, rings=6, name="ThistleBulb")
    for idx in range(7):
        ang = -45.0 + idx * 15.0
        b.add_cone(radius_bottom=0.045, radius_top=0.008, depth=0.26, location=(math.sin(math.radians(ang)) * 0.10, -0.02, 1.38), rotation_deg=(0.0, ang, 0.0), mat="M_ThistlePurple", segments=6, name="ThistleSpike")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_carnival_dancer(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_CarnivalDancer", category="Characters", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_Skin", "skin_warm", roughness=0.45)
    b.define_material("M_SequinMagenta", "carnival_magenta", metallic=0.45, roughness=0.25)
    b.define_material("M_FeatherTeal", "carnival_teal", roughness=0.40)
    b.define_material("M_Gold", "gold", metallic=0.85, roughness=0.22)
    b.define_material("M_Yellow", "brazil_yellow", roughness=0.35)
    b.define_material("M_Hair", "charcoal", roughness=0.65)

    _add_stylized_seated_body(b, "M_SequinMagenta", "M_SequinMagenta", "M_Skin", "M_Gold", "M_Skin")
    # Golden carnival crown headband + dazzling wide feathered fan headdress!
    b.add_torus(major_radius=0.23, minor_radius=0.035, location=(0.0, -0.02, 1.08), mat="M_Gold", major_segments=14, minor_segments=6, name="CrownBand")
    for idx in range(9):
        ang = -64.0 + idx * 16.0
        mat_f = ("M_FeatherTeal", "M_SequinMagenta", "M_Yellow")[idx % 3]
        fx = math.sin(math.radians(ang)) * 0.34
        fz = 1.18 + math.cos(math.radians(ang)) * 0.30
        b.add_sphere(radius=0.09, location=(fx, 0.04, fz), scale=(0.55, 0.25, 2.4), rotation_deg=(0.0, ang, 0.0), mat=mat_f, segments=8, rings=5, name="HeadFeather")
    # Back carnival samba feather backpack wings
    for side in (-1.0, 1.0):
        for j in range(3):
            b.add_sphere(
                radius=0.11,
                location=(side * (0.28 + j * 0.12), 0.24, 0.62 + j * 0.12),
                scale=(1.6, 0.25, 0.55),
                rotation_deg=(0.0, side * (-20.0 - j * 14.0), 0.0),
                mat="M_FeatherTeal" if j % 2 == 0 else "M_Yellow",
                segments=8, rings=5, name="BackPlume",
            )
    _add_humanoid_rig_and_sockets(b)
    return b


def build_beach_footballer(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_BeachFootballer", category="Characters", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_JerseyYellow", "brazil_yellow", roughness=0.52)
    b.define_material("M_TrimGreen", "brazil_green", roughness=0.52)
    b.define_material("M_ShortsBlue", "brazil_blue", roughness=0.58)
    b.define_material("M_Skin", "skin_warm", roughness=0.48)
    b.define_material("M_Hair", "charcoal", roughness=0.65)
    b.define_material("M_Shades", "neon_cyan", metallic=0.65, roughness=0.15)
    b.define_material("M_Cleat", "snow_white", roughness=0.40)

    _add_stylized_seated_body(b, "M_JerseyYellow", "M_ShortsBlue", "M_Skin", "M_Cleat", "M_Skin")
    # Green jersey collar & chest stripe
    b.add_torus(major_radius=0.14, minor_radius=0.035, location=(0.0, 0.0, 0.70), mat="M_TrimGreen", major_segments=12, minor_segments=6, name="JerseyCollar")
    b.add_box(size=(0.46, 0.39, 0.08), location=(0.0, 0.0, 0.50), mat="M_TrimGreen", name="JerseyStripe")
    # Sporty sunglasses & spiky cartoon hair + green headband
    for side in (-1.0, 1.0):
        b.add_box(size=(0.11, 0.04, 0.07), location=(side * 0.08, -0.25, 0.97), mat="M_Shades", bevel=0.01, name="SunglassLens")
    b.add_torus(major_radius=0.23, minor_radius=0.032, location=(0.0, -0.02, 1.06), mat="M_TrimGreen", major_segments=14, minor_segments=6, name="Headband")
    for idx in range(5):
        ang = -36.0 + idx * 18.0
        b.add_cone(radius_bottom=0.075, radius_top=0.012, depth=0.20, location=(math.sin(math.radians(ang)) * 0.14, -0.02, 1.19), rotation_deg=(12.0, ang, 0.0), mat="M_Hair", segments=6, name="HairSpike")
    _add_humanoid_rig_and_sockets(b)
    return b


def build_jungle_explorer(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SK_Char_JungleExplorer", category="Characters", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_Khaki", "khaki", roughness=0.72)
    b.define_material("M_Leather", "dark_wood", roughness=0.52)
    b.define_material("M_ScarfRed", "coral_pink", roughness=0.65)
    b.define_material("M_Skin", "skin_deep", roughness=0.48)
    b.define_material("M_GoggleGlass", "sky_cyan", metallic=0.45, roughness=0.15)
    b.define_material("M_Brass", "brass", metallic=0.80, roughness=0.28)

    _add_stylized_seated_body(b, "M_Khaki", "M_Leather", "M_Skin", "M_Leather", "M_Leather")
    # Explorer neckerchief & pocket straps
    b.add_torus(major_radius=0.16, minor_radius=0.045, location=(0.0, -0.02, 0.72), mat="M_ScarfRed", major_segments=12, minor_segments=6, name="Neckerchief")
    b.add_box(size=(0.36, 0.22, 0.36), location=(0.0, 0.24, 0.48), mat="M_Leather", bevel=0.04, name="SafariBackpack")
    # Classic dome pith helmet with strapped adventure goggles on front!
    b.add_sphere(radius=0.27, location=(0.0, -0.02, 1.12), scale=(1.02, 1.14, 0.72), mat="M_Khaki", segments=14, rings=8, name="PithDome")
    b.add_cylinder(radius=0.33, depth=0.035, location=(0.0, -0.02, 1.07), scale=(0.95, 1.15, 1.0), mat="M_Khaki", segments=16, name="PithBrim")
    for side in (-1.0, 1.0):
        b.add_cylinder(radius=0.065, depth=0.06, location=(side * 0.085, -0.26, 1.13), rotation_deg=(90.0, 0.0, 0.0), mat="M_Brass", segments=10, name="GoggleRim")
        b.add_sphere(radius=0.052, location=(side * 0.085, -0.29, 1.13), mat="M_GoggleGlass", segments=8, rings=5, name="GoggleLens")
    _add_humanoid_rig_and_sockets(b)
    return b


def generate_all_characters(output_dir: str, use_standalone: bool = False) -> List[Dict[str, object]]:
    builders = [
        build_mountie,
        build_lumberjack,
        build_beaver,
        build_highland_shepherd,
        build_bagpiper,
        build_thistle_knight,
        build_carnival_dancer,
        build_beach_footballer,
        build_jungle_explorer,
    ]
    results = []
    for fn in builders:
        builder = fn(use_standalone=use_standalone)
        meta = builder.export("Characters", output_dir)
        print(f"[Characters] Exported {meta['name']} ({meta['backend']}) | LOD0={meta['lods']['LOD0']} tris | Bones={len(meta['bones'])}")
        results.append(meta)
    return results


def main() -> None:
    args = parse_cli_args()
    entries = generate_all_characters(args.output_dir, use_standalone=args.standalone_export)
    write_category_manifest(args.manifest_out, entries)


if __name__ == "__main__":
    main()
