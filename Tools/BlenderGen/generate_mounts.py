#!/usr/bin/env python3
"""
KartWorld Procedural Ridable Mounts Generator (Phase 2).

Generates all 5 stylized comedic ridable animal mounts with full skeletal rigs,
saddle/rider sockets, unified kart-compatible contact sockets, UVs, and
LOD0/LOD1/LOD2 meshes into Content/KartWorld/Meshes/Mounts/:
  1. SK_Mount_Moose          (Canada  — Ridable Moose with huge antlers)
  2. SK_Mount_GrizzlyBear    (Canada  — Ridable Grizzly Bear with plaid saddle)
  3. SK_Mount_ScottishSheep  (Scotland — Fluffy Scottish Blackface Sheep)
  4. SK_Mount_Toucan         (Brazil  — Colorful Carnival Toucan)
  5. SK_Mount_Capybara       (Brazil  — Chill Capybara with head tangerine)
"""

from __future__ import annotations

import math
import os
import sys
from typing import Dict, List, Tuple

_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

from kartworld_bpy_utils import (  # noqa: E402
    KartWorldAssetBuilder,
    parse_cli_args,
    write_category_manifest,
)


def _add_quadruped_rig(
    b: KartWorldAssetBuilder,
    body_z: float,
    front_y: float,
    rear_y: float,
    leg_x: float,
    head_pos: Tuple[float, float, float],
) -> None:
    b.add_bone("Root", (0.0, 0.0, 0.0), (0.0, 0.0, body_z * 0.4), None)
    b.add_bone("Pelvis", (0.0, rear_y * 0.7, body_z), (0.0, 0.0, body_z), "Root")
    b.add_bone("Spine", (0.0, 0.0, body_z), (0.0, front_y * 0.5, body_z + 0.06), "Pelvis")
    b.add_bone("Chest", (0.0, front_y * 0.5, body_z + 0.06), (0.0, front_y, body_z + 0.12), "Spine")
    b.add_bone("Neck", (0.0, front_y, body_z + 0.12), (0.0, head_pos[1] + 0.15, head_pos[2] - 0.12), "Chest")
    b.add_bone("Head", (0.0, head_pos[1] + 0.15, head_pos[2] - 0.12), head_pos, "Neck")
    b.add_bone("Tail", (0.0, rear_y, body_z), (0.0, rear_y + 0.35, body_z - 0.10), "Pelvis")
    for tag, sx, sy, parent in (
        ("FL", -leg_x, front_y, "Chest"),
        ("FR", leg_x, front_y, "Chest"),
        ("RL", -leg_x, rear_y, "Pelvis"),
        ("RR", leg_x, rear_y, "Pelvis"),
    ):
        b.add_bone(f"Leg_{tag}_Upper", (sx, sy, body_z - 0.08), (sx, sy, body_z * 0.48), parent)
        b.add_bone(f"Leg_{tag}_Lower", (sx, sy, body_z * 0.48), (sx, sy, 0.04), f"Leg_{tag}_Upper")


def _add_mount_sockets(
    b: KartWorldAssetBuilder,
    leg_x: float,
    front_y: float,
    rear_y: float,
    saddle_loc: Tuple[float, float, float],
    head_loc: Tuple[float, float, float],
) -> None:
    b.add_socket("SOCKET_Wheel_FL", (-leg_x, front_y, 0.08))
    b.add_socket("SOCKET_Wheel_FR", (leg_x, front_y, 0.08))
    b.add_socket("SOCKET_Wheel_RL", (-leg_x, rear_y, 0.08))
    b.add_socket("SOCKET_Wheel_RR", (leg_x, rear_y, 0.08))
    b.add_socket("SOCKET_Saddle", saddle_loc, parent_bone="Spine")
    b.add_socket("SOCKET_RiderSeat", (saddle_loc[0], saddle_loc[1], saddle_loc[2] + 0.08), parent_bone="Spine")
    b.add_socket("SOCKET_Head", head_loc, parent_bone="Head")
    b.add_socket("SOCKET_Exhaust_L", (-leg_x * 0.8, rear_y + 0.25, 0.25))
    b.add_socket("SOCKET_Exhaust_R", (leg_x * 0.8, rear_y + 0.25, 0.25))
    b.add_socket("SOCKET_ItemMount", (0.0, rear_y + 0.55, saddle_loc[2] - 0.15))


def _add_saddle(b: KartWorldAssetBuilder, y_pos: float, z_pos: float, width: float, mat_main: str, mat_trim: str) -> None:
    b.add_box(size=(width, 0.54, 0.10), location=(0.0, y_pos, z_pos), mat=mat_main, bevel=0.03, name="SaddleBlanket")
    b.add_box(size=(width * 0.78, 0.10, 0.18), location=(0.0, y_pos - 0.24, z_pos + 0.10), mat=mat_trim, bevel=0.03, name="SaddlePommel")
    b.add_box(size=(width * 0.78, 0.10, 0.20), location=(0.0, y_pos + 0.24, z_pos + 0.11), mat=mat_trim, bevel=0.03, name="SaddleCantle")


def build_moose(use_standalone: bool) -> KartWorldAssetBuilder:
    """Canada: Ridable Moose with shoulder hump, bulbous snout, massive branching antlers & Mountie saddle."""
    b = KartWorldAssetBuilder("SK_Mount_Moose", category="Mounts", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_MooseFur", "moose_brown", roughness=0.78)
    b.define_material("M_MooseSnout", "dark_wood", roughness=0.68)
    b.define_material("M_Antler", "antler_tan", roughness=0.52)
    b.define_material("M_Hoof", "charcoal", roughness=0.45)
    b.define_material("M_SaddleRed", "mountie_red", roughness=0.55)
    b.define_material("M_Brass", "brass", metallic=0.80, roughness=0.28)

    # Bulky torso + iconic moose shoulder hump
    b.add_sphere(radius=0.52, location=(0.0, 0.04, 1.05), scale=(0.88, 1.48, 0.92), mat="M_MooseFur", segments=16, rings=10, name="Torso")
    b.add_sphere(radius=0.42, location=(0.0, -0.44, 1.32), scale=(0.86, 0.92, 0.95), mat="M_MooseFur", segments=14, rings=8, name="ShoulderHump")
    # Neck, dewlap bell, and oversized comedic bulbous snout
    b.add_cylinder(radius=0.28, radius_top=0.22, depth=0.58, location=(0.0, -0.82, 1.36), rotation_deg=(58.0, 0.0, 0.0), mat="M_MooseFur", segments=12, name="Neck")
    b.add_sphere(radius=0.14, location=(0.0, -0.94, 1.12), scale=(0.6, 0.7, 1.3), mat="M_MooseFur", segments=8, rings=6, name="DewlapBell")
    b.add_sphere(radius=0.24, location=(0.0, -1.06, 1.54), scale=(0.88, 1.15, 0.92), mat="M_MooseFur", segments=14, rings=8, name="Head")
    b.add_sphere(radius=0.22, location=(0.0, -1.36, 1.44), scale=(0.95, 1.25, 0.85), mat="M_MooseSnout", segments=14, rings=8, name="BulbousSnout")
    b.add_cartoon_eyes((0.0, -1.16, 1.62), spacing=0.28, eye_radius=0.055)

    # Floppy ears & massive palmated branching antlers!
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.12, location=(side * 0.28, -0.98, 1.68), scale=(1.5, 0.5, 0.6), rotation_deg=(0.0, side * -25.0, 0.0), mat="M_MooseFur", segments=8, rings=5, name="Ear")
        b.add_tube(
            [(side * 0.14, -1.02, 1.72), (side * 0.42, -1.06, 1.88), (side * 0.74, -1.00, 2.08), (side * 0.92, -0.90, 2.24)],
            [0.055, 0.085, 0.11, 0.04], mat="M_Antler", segments=8, name="AntlerBeam",
        )
        # Antler tines
        for tx, ty, tz in ((0.48, -1.18, 2.12), (0.68, -1.14, 2.28), (0.86, -1.04, 2.38)):
            b.add_cone(radius_bottom=0.045, radius_top=0.012, depth=0.30, location=(side * tx, ty, tz), rotation_deg=(-18.0, side * 22.0, 0.0), mat="M_Antler", segments=8, name="AntlerTine")

    # 4 tall sturdy legs with dark hooves
    for sx, sy in ((-0.36, -0.52), (0.36, -0.52), (-0.36, 0.54), (0.36, 0.54)):
        b.add_cylinder(radius=0.12, radius_top=0.16, depth=0.92, location=(sx, sy, 0.52), mat="M_MooseFur", segments=10, name="Leg")
        b.add_cylinder(radius=0.13, radius_top=0.10, depth=0.14, location=(sx, sy, 0.07), mat="M_Hoof", segments=10, name="Hoof")

    b.add_sphere(radius=0.11, location=(0.0, 0.80, 1.08), scale=(0.7, 1.2, 0.8), mat="M_MooseFur", segments=8, rings=5, name="Tail")
    _add_saddle(b, y_pos=0.06, z_pos=1.50, width=0.66, mat_main="M_SaddleRed", mat_trim="M_Brass")

    _add_quadruped_rig(b, body_z=1.05, front_y=-0.52, rear_y=0.54, leg_x=0.36, head_pos=(0.0, -1.20, 1.56))
    b.add_bone("Antler_L", (-0.14, -1.02, 1.72), (-0.85, -0.95, 2.22), "Head")
    b.add_bone("Antler_R", (0.14, -1.02, 1.72), (0.85, -0.95, 2.22), "Head")
    _add_mount_sockets(b, leg_x=0.36, front_y=-0.52, rear_y=0.54, saddle_loc=(0.0, 0.06, 1.56), head_loc=(0.0, -1.12, 1.66))
    return b


def build_grizzly_bear(use_standalone: bool) -> KartWorldAssetBuilder:
    """Canada: Hulking Ridable Grizzly Bear with chunky paws, round ears & flannel saddle."""
    b = KartWorldAssetBuilder("SK_Mount_GrizzlyBear", category="Mounts", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_BearFur", "grizzly_brown", roughness=0.84)
    b.define_material("M_BearSnout", "antler_tan", roughness=0.72)
    b.define_material("M_Claw", "charcoal", roughness=0.40)
    b.define_material("M_PlaidRed", "flannel_red", roughness=0.70)
    b.define_material("M_Leather", "dark_wood", roughness=0.60)

    # Massive chunky bear barrel torso + broad shoulders
    b.add_sphere(radius=0.64, location=(0.0, 0.06, 0.86), scale=(1.04, 1.38, 0.92), mat="M_BearFur", segments=16, rings=10, name="BearTorso")
    b.add_sphere(radius=0.54, location=(0.0, -0.44, 1.02), scale=(1.06, 0.86, 0.92), mat="M_BearFur", segments=14, rings=8, name="BearShoulders")

    # Round bear head, muzzle, nose, round ears
    b.add_sphere(radius=0.36, location=(0.0, -0.96, 1.08), scale=(1.05, 1.02, 0.96), mat="M_BearFur", segments=14, rings=10, name="BearHead")
    b.add_sphere(radius=0.18, location=(0.0, -1.28, 1.00), scale=(0.95, 1.10, 0.84), mat="M_BearSnout", segments=12, rings=8, name="BearMuzzle")
    b.add_sphere(radius=0.075, location=(0.0, -1.44, 1.05), scale=(1.2, 0.9, 0.8), mat="M_Claw", segments=8, rings=5, name="BearNose")
    b.add_cartoon_eyes((0.0, -1.24, 1.18), spacing=0.28, eye_radius=0.055)
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.11, location=(side * 0.28, -0.94, 1.38), scale=(0.8, 0.6, 1.0), mat="M_BearFur", segments=10, rings=6, name="RoundEar")

    # 4 thick pillar legs + wide clawed paws
    for sx, sy in ((-0.44, -0.50), (0.44, -0.50), (-0.44, 0.56), (0.44, 0.56)):
        b.add_cylinder(radius=0.19, radius_top=0.24, depth=0.68, location=(sx, sy, 0.38), mat="M_BearFur", segments=12, name="BearLeg")
        b.add_sphere(radius=0.22, location=(sx, sy - 0.06, 0.11), scale=(0.95, 1.25, 0.52), mat="M_BearFur", segments=10, rings=6, name="BearPaw")
        for c in (-0.08, 0.0, 0.08):
            b.add_cone(radius_bottom=0.025, radius_top=0.005, depth=0.10, location=(sx + c, sy - 0.28, 0.06), rotation_deg=(-80.0, 0.0, 0.0), mat="M_Claw", segments=6, name="Claw")

    b.add_sphere(radius=0.13, location=(0.0, 0.92, 0.88), mat="M_BearFur", segments=8, rings=5, name="StubbyTail")
    _add_saddle(b, y_pos=0.08, z_pos=1.42, width=0.80, mat_main="M_PlaidRed", mat_trim="M_Leather")

    _add_quadruped_rig(b, body_z=0.86, front_y=-0.50, rear_y=0.56, leg_x=0.44, head_pos=(0.0, -1.16, 1.10))
    _add_mount_sockets(b, leg_x=0.44, front_y=-0.50, rear_y=0.56, saddle_loc=(0.0, 0.08, 1.48), head_loc=(0.0, -1.04, 1.32))
    return b


def build_scottish_sheep(use_standalone: bool) -> KartWorldAssetBuilder:
    """Scotland: Fluffy Scottish Blackface Sheep — poofy wool cloud body, black face, curled ram horns & tartan saddle."""
    b = KartWorldAssetBuilder("SK_Mount_ScottishSheep", category="Mounts", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_Wool", "sheep_wool", roughness=0.92)
    b.define_material("M_Blackface", "charcoal", roughness=0.58)
    b.define_material("M_Horn", "antler_tan", roughness=0.48)
    b.define_material("M_TartanRed", "tartan_red", roughness=0.68)
    b.define_material("M_BrassBell", "brass", metallic=0.85, roughness=0.25)

    # Overlapping cloud-like wool puffs forming super-fluffy cartoon sheep silhouette!
    wool_puffs = [
        (0.0, 0.0, 0.78, 0.56),
        (-0.34, -0.32, 0.80, 0.36), (0.34, -0.32, 0.80, 0.36),
        (-0.36, 0.28, 0.78, 0.38), (0.36, 0.28, 0.78, 0.38),
        (0.0, -0.48, 0.88, 0.38), (0.0, 0.52, 0.80, 0.38),
        (-0.22, 0.0, 1.02, 0.32), (0.22, 0.0, 1.02, 0.32),
        (0.0, 0.76, 0.72, 0.20),  # fluffy tail
    ]
    for wx, wy, wz, rad in wool_puffs:
        b.add_sphere(radius=rad, location=(wx, wy, wz), mat="M_Wool", segments=12, rings=8, name="WoolPuff")

    # Iconic Scottish Blackface head + wool topknot + curled spiral ram horns!
    b.add_sphere(radius=0.26, location=(0.0, -0.92, 0.96), scale=(0.86, 1.24, 0.92), mat="M_Blackface", segments=14, rings=8, name="BlackfaceHead")
    b.add_sphere(radius=0.18, location=(0.0, -0.84, 1.18), scale=(1.1, 0.9, 0.7), mat="M_Wool", segments=10, rings=6, name="WoolTopknot")
    b.add_cartoon_eyes((0.0, -1.12, 1.02), spacing=0.24, eye_radius=0.06)

    for side in (-1.0, 1.0):
        # Curled ram horn
        pts = [
            (side * 0.16, -0.88, 1.14),
            (side * 0.34, -0.82, 1.20),
            (side * 0.44, -0.92, 1.06),
            (side * 0.42, -1.06, 0.92),
            (side * 0.30, -1.08, 0.94),
        ]
        b.add_tube(pts, [0.065, 0.058, 0.048, 0.036, 0.022], mat="M_Horn", segments=8, name="CurledHorn")
        # Droopy black ears
        b.add_sphere(radius=0.09, location=(side * 0.24, -0.86, 0.96), scale=(1.4, 0.45, 0.6), rotation_deg=(0.0, side * 30.0, 0.0), mat="M_Blackface", segments=8, rings=5, name="SheepEar")

    # Brass collar bell under chin
    b.add_cone(radius_bottom=0.09, radius_top=0.04, depth=0.13, location=(0.0, -0.78, 0.68), mat="M_BrassBell", segments=10, name="SheepBell")

    # 4 slender jet-black legs
    for sx, sy in ((-0.32, -0.44), (0.32, -0.44), (-0.32, 0.44), (0.32, 0.44)):
        b.add_cylinder(radius=0.085, radius_top=0.11, depth=0.60, location=(sx, sy, 0.30), mat="M_Blackface", segments=10, name="SheepLeg")

    _add_saddle(b, y_pos=0.04, z_pos=1.24, width=0.68, mat_main="M_TartanRed", mat_trim="M_BrassBell")

    _add_quadruped_rig(b, body_z=0.78, front_y=-0.44, rear_y=0.44, leg_x=0.32, head_pos=(0.0, -1.04, 0.98))
    _add_mount_sockets(b, leg_x=0.32, front_y=-0.44, rear_y=0.44, saddle_loc=(0.0, 0.04, 1.30), head_loc=(0.0, -0.92, 1.18))
    return b


def build_toucan(use_standalone: bool) -> KartWorldAssetBuilder:
    """Brazil: Colorful Giant Ridable Toucan — glossy black plumage, rainbow oversized beak & carnival saddle."""
    b = KartWorldAssetBuilder("SK_Mount_Toucan", category="Mounts", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_BlackPlumage", "charcoal", roughness=0.35)
    b.define_material("M_YellowBib", "brazil_yellow", roughness=0.45)
    b.define_material("M_BeakOrange", "toucan_orange", roughness=0.25)
    b.define_material("M_BeakRed", "mountie_red", roughness=0.25)
    b.define_material("M_WingTeal", "carnival_teal", roughness=0.38)
    b.define_material("M_WingMagenta", "carnival_magenta", roughness=0.38)
    b.define_material("M_SaddleGold", "gold", metallic=0.65, roughness=0.30)

    # Plump bird body tilted slightly forward + bright yellow throat bib
    b.add_sphere(radius=0.52, location=(0.0, 0.04, 0.86), scale=(0.90, 1.42, 0.92), rotation_deg=(-10.0, 0.0, 0.0), mat="M_BlackPlumage", segments=16, rings=10, name="ToucanBody")
    b.add_sphere(radius=0.36, location=(0.0, -0.52, 0.96), scale=(0.88, 0.82, 1.05), mat="M_YellowBib", segments=14, rings=8, name="YellowBib")

    # Head & GIANT oversized curved rainbow toucan beak!
    b.add_sphere(radius=0.30, location=(0.0, -0.68, 1.32), scale=(0.92, 1.05, 0.95), mat="M_BlackPlumage", segments=14, rings=8, name="ToucanHead")
    b.add_cartoon_eyes((0.0, -0.88, 1.38), spacing=0.32, eye_radius=0.065)
    # Beak segments (base yellow -> mid orange -> tip crimson)
    b.add_cone(radius_bottom=0.22, radius_top=0.17, depth=0.34, location=(0.0, -1.04, 1.32), rotation_deg=(-90.0, 0.0, 0.0), scale=(0.68, 1.0, 1.15), mat="M_YellowBib", segments=12, name="BeakBase")
    b.add_cone(radius_bottom=0.17, radius_top=0.11, depth=0.40, location=(0.0, -1.38, 1.28), rotation_deg=(-98.0, 0.0, 0.0), scale=(0.62, 1.0, 1.10), mat="M_BeakOrange", segments=12, name="BeakMid")
    b.add_cone(radius_bottom=0.11, radius_top=0.02, depth=0.28, location=(0.0, -1.68, 1.18), rotation_deg=(-116.0, 0.0, 0.0), scale=(0.56, 1.0, 1.05), mat="M_BeakRed", segments=10, name="BeakTip")

    # Spread carnival-colored wings & tail feather fan
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.38, location=(side * 0.62, 0.08, 0.96), scale=(1.45, 0.72, 0.24), rotation_deg=(8.0, side * -18.0, side * -12.0), mat="M_BlackPlumage", segments=12, rings=6, name="WingMain")
        b.add_sphere(radius=0.26, location=(side * 0.92, 0.20, 1.02), scale=(1.25, 0.45, 0.16), rotation_deg=(8.0, side * -24.0, side * -18.0), mat="M_WingTeal", segments=10, rings=5, name="WingTipTeal")
        b.add_sphere(radius=0.20, location=(side * 0.80, 0.34, 0.96), scale=(1.10, 0.38, 0.14), rotation_deg=(12.0, side * -16.0, side * -24.0), mat="M_WingMagenta", segments=8, rings=5, name="WingTipMag")

    # Vibrant splayed tail feathers
    for idx, ang in enumerate((-22.0, 0.0, 22.0)):
        mat_f = ("M_WingTeal", "M_YellowBib", "M_WingMagenta")[idx]
        b.add_box(size=(0.18, 0.66, 0.06), location=(math.sin(math.radians(ang)) * 0.22, 0.94, 0.82), rotation_deg=(18.0, 0.0, ang), mat=mat_f, bevel=0.02, name="TailFeather")

    # Sturdy cartoon bird legs & spread toes
    for sx in (-0.28, 0.28):
        b.add_cylinder(radius=0.075, depth=0.58, location=(sx, 0.04, 0.32), mat="M_BeakOrange", segments=10, name="BirdLeg")
        for toe_ang in (-28.0, 0.0, 28.0):
            b.add_box(size=(0.07, 0.34, 0.06), location=(sx + math.sin(math.radians(toe_ang)) * 0.08, -0.06, 0.05), rotation_deg=(0.0, 0.0, toe_ang), mat="M_BeakOrange", bevel=0.02, name="BirdToe")

    _add_saddle(b, y_pos=0.08, z_pos=1.32, width=0.64, mat_main="M_WingMagenta", mat_trim="M_SaddleGold")

    # Bipedal/winged bird rig
    b.add_bone("Root", (0.0, 0.0, 0.0), (0.0, 0.0, 0.40), None)
    b.add_bone("Pelvis", (0.0, 0.12, 0.82), (0.0, 0.0, 0.88), "Root")
    b.add_bone("Spine", (0.0, 0.0, 0.88), (0.0, -0.35, 1.00), "Pelvis")
    b.add_bone("Chest", (0.0, -0.35, 1.00), (0.0, -0.58, 1.18), "Spine")
    b.add_bone("Neck", (0.0, -0.58, 1.18), (0.0, -0.68, 1.32), "Chest")
    b.add_bone("Head", (0.0, -0.68, 1.32), (0.0, -1.45, 1.26), "Neck")
    b.add_bone("Wing_L", (-0.42, 0.05, 0.94), (-1.10, 0.22, 1.06), "Chest")
    b.add_bone("Wing_R", (0.42, 0.05, 0.94), (1.10, 0.22, 1.06), "Chest")
    b.add_bone("Leg_L", (-0.28, 0.04, 0.62), (-0.28, 0.04, 0.05), "Pelvis")
    b.add_bone("Leg_R", (0.28, 0.04, 0.62), (0.28, 0.04, 0.05), "Pelvis")
    b.add_bone("Tail", (0.0, 0.65, 0.80), (0.0, 1.25, 0.88), "Pelvis")
    _add_mount_sockets(b, leg_x=0.34, front_y=-0.35, rear_y=0.40, saddle_loc=(0.0, 0.08, 1.38), head_loc=(0.0, -0.68, 1.56))
    return b


def build_capybara(use_standalone: bool) -> KartWorldAssetBuilder:
    """Brazil: Chill Ridable Capybara — iconic loaf body, flat zen snout, floral saddle & head tangerine!"""
    b = KartWorldAssetBuilder("SK_Mount_Capybara", category="Mounts", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_CapyFur", "capybara_brown", roughness=0.82)
    b.define_material("M_CapyDark", "dark_wood", roughness=0.78)
    b.define_material("M_Tangerine", "toucan_orange", roughness=0.32)
    b.define_material("M_LeafGreen", "brazil_green", roughness=0.45)
    b.define_material("M_SaddleTeal", "carnival_teal", roughness=0.55)
    b.define_material("M_SaddleYellow", "brazil_yellow", roughness=0.45)

    # Iconic chunky loaf-shaped capybara body
    b.add_sphere(radius=0.58, location=(0.0, 0.08, 0.68), scale=(0.94, 1.48, 0.88), mat="M_CapyFur", segments=16, rings=10, name="CapyLoafBody")
    # Classic rectangular-rounded chill capybara head & blunt flat snout
    b.add_box(size=(0.44, 0.66, 0.42), location=(0.0, -0.96, 0.88), mat="M_CapyFur", bevel=0.12, name="CapyHead")
    b.add_box(size=(0.30, 0.14, 0.22), location=(0.0, -1.28, 0.84), mat="M_CapyDark", bevel=0.05, name="CapyNose")
    # Half-closed chill zen eyelids + eyes
    b.add_cartoon_eyes((0.0, -1.04, 1.00), spacing=0.34, eye_radius=0.048)
    for side in (-1.0, 1.0):
        b.add_sphere(radius=0.07, location=(side * 0.20, -0.76, 1.08), scale=(0.7, 0.5, 1.0), mat="M_CapyDark", segments=8, rings=5, name="CapyEar")

    # Iconic balancing tangerine / yuzu orange + green leaf perched peacefully on top of head!
    b.add_sphere(radius=0.14, location=(0.0, -0.94, 1.22), scale=(1.05, 1.05, 0.90), mat="M_Tangerine", segments=12, rings=8, name="HeadTangerine")
    b.add_sphere(radius=0.06, location=(0.07, -0.92, 1.35), scale=(1.5, 0.6, 0.4), rotation_deg=(0.0, -25.0, 0.0), mat="M_LeafGreen", segments=8, rings=4, name="TangerineLeaf")

    # 4 stubby sturdy webbed feet
    for sx, sy in ((-0.36, -0.46), (0.36, -0.46), (-0.36, 0.54), (0.36, 0.54)):
        b.add_cylinder(radius=0.14, radius_top=0.17, depth=0.44, location=(sx, sy, 0.24), mat="M_CapyFur", segments=10, name="CapyLeg")
        b.add_sphere(radius=0.15, location=(sx, sy - 0.04, 0.08), scale=(0.95, 1.25, 0.50), mat="M_CapyDark", segments=8, rings=5, name="CapyFoot")

    _add_saddle(b, y_pos=0.10, z_pos=1.18, width=0.72, mat_main="M_SaddleTeal", mat_trim="M_SaddleYellow")

    _add_quadruped_rig(b, body_z=0.68, front_y=-0.46, rear_y=0.54, leg_x=0.36, head_pos=(0.0, -1.08, 0.92))
    _add_mount_sockets(b, leg_x=0.36, front_y=-0.46, rear_y=0.54, saddle_loc=(0.0, 0.10, 1.24), head_loc=(0.0, -0.94, 1.22))
    return b


def generate_all_mounts(output_dir: str, use_standalone: bool = False) -> List[Dict[str, object]]:
    builders = [
        build_moose,
        build_grizzly_bear,
        build_scottish_sheep,
        build_toucan,
        build_capybara,
    ]
    results = []
    for fn in builders:
        builder = fn(use_standalone=use_standalone)
        meta = builder.export("Mounts", output_dir)
        print(f"[Mounts] Exported {meta['name']} ({meta['backend']}) | LOD0={meta['lods']['LOD0']} tris | Bones={len(meta['bones'])} | Sockets={len(meta['sockets'])}")
        results.append(meta)
    return results


def main() -> None:
    args = parse_cli_args()
    entries = generate_all_mounts(args.output_dir, use_standalone=args.standalone_export)
    write_category_manifest(args.manifest_out, entries)


if __name__ == "__main__":
    main()
