#!/usr/bin/env python3
"""
KartWorld Procedural Kart Generator (Phase 2).

Generates all 6 stylized comedic karts with UE5 sockets, clean UVs, materials,
and LOD0/LOD1/LOD2 meshes into Content/KartWorld/Meshes/Karts/:
  1. SK_Kart_MiningCart     (Canada  — Motorized Mining Cart)
  2. SK_Kart_LogFlume       (Canada  — Beaver Log-Flume Kart)
  3. SK_Kart_BagpipeRocket  (Scotland — Giant Bagpipe-Rocket Kart)
  4. SK_Kart_ArgyleBuggy    (Scotland — Argyle-Patterned Buggy)
  5. SK_Kart_SoccerTurbo    (Brazil  — Soccer-Ball Turbo Kart)
  6. SK_Kart_CocoBuggy      (Brazil  — V8 Coco-Buggy)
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


def _add_steering_assembly(b: KartWorldAssetBuilder, y_pos: float = -0.32, z_pos: float = 0.68, mat_rim: str = "M_Charcoal", mat_col: str = "M_Steel") -> None:
    b.add_cylinder(radius=0.035, depth=0.42, location=(0.0, y_pos - 0.10, z_pos - 0.14), rotation_deg=(38.0, 0.0, 0.0), mat=mat_col, segments=10, name="SteeringColumn")
    b.add_torus(major_radius=0.15, minor_radius=0.025, location=(0.0, y_pos, z_pos), rotation_deg=(55.0, 0.0, 0.0), mat=mat_rim, major_segments=16, minor_segments=8, name="SteeringWheel")
    b.add_cylinder(radius=0.045, depth=0.04, location=(0.0, y_pos, z_pos), rotation_deg=(55.0, 0.0, 0.0), mat=mat_col, segments=10, name="SteeringHub")


def _add_seat(b: KartWorldAssetBuilder, y_pos: float = 0.08, z_pos: float = 0.44, mat_seat: str = "M_Seat") -> None:
    b.add_box(size=(0.56, 0.50, 0.12), location=(0.0, y_pos, z_pos), mat=mat_seat, bevel=0.03, name="SeatBase")
    b.add_box(size=(0.54, 0.12, 0.48), location=(0.0, y_pos + 0.24, z_pos + 0.24), rotation_deg=(-12.0, 0.0, 0.0), mat=mat_seat, bevel=0.03, name="SeatBack")


def build_mining_cart(use_standalone: bool) -> KartWorldAssetBuilder:
    """Canada: Motorized Mining Cart with iron rivets, gold ore pile, cowcatcher & smokestacks."""
    b = KartWorldAssetBuilder("SK_Kart_MiningCart", category="Karts", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_IronBody", "dark_iron", metallic=0.65, roughness=0.45)
    b.define_material("M_WoodPlank", "cedar_wood", roughness=0.72)
    b.define_material("M_BrassTrim", "brass", metallic=0.80, roughness=0.30)
    b.define_material("M_GoldOre", "gold", metallic=0.85, roughness=0.25, emissive=(0.95, 0.72, 0.10), emissive_strength=0.4)
    b.define_material("M_LampGlow", "neon_orange", roughness=0.2, emissive=(1.0, 0.85, 0.4), emissive_strength=1.4)
    b.define_material("M_Tire", "tire_rubber", roughness=0.85)
    b.define_material("M_Rim", "steel", metallic=0.75, roughness=0.35)
    b.define_material("M_Seat", "mountie_red", roughness=0.65)

    # Undercarriage & axles
    b.add_box(size=(1.12, 1.95, 0.16), location=(0.0, 0.0, 0.28), mat="M_IronBody", bevel=0.03, name="ChassisBase")
    for ay in (-0.68, 0.68):
        b.add_cylinder(radius=0.06, depth=1.50, location=(0.0, ay, 0.30), rotation_deg=(0.0, 90.0, 0.0), mat="M_Rim", segments=10, name="Axle")

    # Trapezoidal ore-cart walls (timber planks + iron rim band)
    b.add_box(size=(1.08, 1.62, 0.10), location=(0.0, 0.04, 0.38), mat="M_WoodPlank", bevel=0.02, name="CartFloor")
    for sx in (-0.54, 0.54):
        b.add_box(size=(0.10, 1.66, 0.52), location=(sx, 0.04, 0.64), rotation_deg=(0.0, 10.0 if sx > 0 else -10.0, 0.0), mat="M_WoodPlank", bevel=0.02, name="SideWall")
        b.add_box(size=(0.13, 1.72, 0.09), location=(sx * 1.05, 0.04, 0.88), mat="M_IronBody", bevel=0.02, name="TopRail")
        # Vertical iron straps
        for sy in (-0.55, 0.04, 0.62):
            b.add_box(size=(0.12, 0.08, 0.56), location=(sx * 1.02, sy, 0.64), mat="M_IronBody", name="IronStrap")
    # Front & rear sloped plates
    b.add_box(size=(1.14, 0.12, 0.52), location=(0.0, -0.80, 0.64), rotation_deg=(-14.0, 0.0, 0.0), mat="M_IronBody", bevel=0.02, name="FrontPlate")
    b.add_box(size=(1.14, 0.12, 0.56), location=(0.0, 0.88, 0.66), rotation_deg=(12.0, 0.0, 0.0), mat="M_IronBody", bevel=0.02, name="RearPlate")

    # Front cowcatcher bumper & mining lantern
    b.add_cone(radius_bottom=0.58, radius_top=0.14, depth=0.38, location=(0.0, -1.04, 0.32), rotation_deg=(90.0, 0.0, 0.0), scale=(1.0, 0.45, 1.0), mat="M_IronBody", segments=6, name="Cowcatcher")
    b.add_cylinder(radius=0.14, depth=0.22, location=(0.0, -0.92, 0.78), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrassTrim", segments=12, name="LanternHousing")
    b.add_sphere(radius=0.11, location=(0.0, -1.02, 0.78), mat="M_LampGlow", segments=10, rings=6, name="LanternLens")

    # Sparkling gold ore mound in rear hopper + motorized engine block
    b.add_box(size=(0.76, 0.46, 0.34), location=(0.0, 0.66, 0.68), mat="M_IronBody", bevel=0.04, name="RearEngine")
    for ox, oy, oz, rad in ((-0.20, 0.62, 0.90, 0.16), (0.18, 0.68, 0.92, 0.18), (0.0, 0.56, 0.96, 0.15), (-0.06, 0.78, 0.88, 0.14)):
        b.add_sphere(radius=rad, location=(ox, oy, oz), scale=(1.1, 0.9, 0.85), mat="M_GoldOre", segments=8, rings=5, name="GoldNugget")

    # Twin vertical iron exhaust smokestacks
    for side in (-1.0, 1.0):
        b.add_cylinder(radius=0.08, depth=0.72, location=(side * 0.44, 0.96, 0.84), rotation_deg=(12.0, side * 6.0, 0.0), mat="M_IronBody", segments=12, name="Smokestack")
        b.add_torus(major_radius=0.095, minor_radius=0.025, location=(side * 0.47, 1.03, 1.18), rotation_deg=(12.0, side * 6.0, 0.0), mat="M_BrassTrim", major_segments=12, minor_segments=6, name="StackLip")

    _add_seat(b, y_pos=0.04, z_pos=0.46, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.34, z_pos=0.72, mat_rim="M_BrassTrim", mat_col="M_IronBody")

    # 4 chunky iron-rimmed mining off-road wheels
    for wx, wy in ((-0.74, -0.68), (0.74, -0.68), (-0.76, 0.68), (0.76, 0.68)):
        b.add_cartoon_wheel((wx, wy, 0.31), radius=0.31, width=0.25, tire_mat="M_Tire", rim_mat="M_Rim", hub_mat="M_BrassTrim", knobby=True)

    b.add_standard_kart_sockets(
        wheel_x=0.75, wheel_front_y=-0.68, wheel_rear_y=0.68, wheel_z=0.31,
        seat_loc=(0.0, 0.04, 0.56), exhaust_x=0.47, exhaust_y=1.05, exhaust_z=1.18,
        item_loc=(0.0, 1.24, 0.60),
    )
    return b


def build_log_flume_kart(use_standalone: bool) -> KartWorldAssetBuilder:
    """Canada: Beaver Log-Flume Kart — hollowed cedar log hull with rear waterwheel turbine."""
    b = KartWorldAssetBuilder("SK_Kart_LogFlume", category="Karts", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_CedarBark", "dark_wood", roughness=0.82)
    b.define_material("M_CedarInner", "cedar_wood", roughness=0.62)
    b.define_material("M_BrassBand", "brass", metallic=0.82, roughness=0.28)
    b.define_material("M_LeafGreen", "pine_green", roughness=0.55)
    b.define_material("M_WaterGlow", "ice_blue", roughness=0.18, emissive=(0.2, 0.7, 0.95), emissive_strength=0.45)
    b.define_material("M_Tire", "tire_rubber", roughness=0.85)
    b.define_material("M_WoodRim", "cedar_wood", roughness=0.65)
    b.define_material("M_Seat", "flannel_red", roughness=0.75)

    # Main hollowed cedar log hull (oriented along Y)
    b.add_cylinder(radius=0.52, radius_top=0.44, depth=2.15, location=(0.0, 0.02, 0.52), rotation_deg=(90.0, 0.0, 0.0), scale=(1.12, 1.0, 0.86), mat="M_CedarBark", segments=18, name="LogHull")
    # Chewed beaver-tooth tapered nose cone
    b.add_cone(radius_bottom=0.44, radius_top=0.12, depth=0.45, location=(0.0, -1.24, 0.48), rotation_deg=(-90.0, 0.0, 0.0), scale=(1.05, 1.0, 0.80), mat="M_CedarInner", segments=14, name="ChewedNose")
    # Carved cockpit cutout rim
    b.add_box(size=(0.76, 0.98, 0.14), location=(0.0, 0.02, 0.44), mat="M_CedarInner", bevel=0.03, name="CockpitDeck")

    # Brass barrel hoop straps around log
    for hy in (-0.66, 0.58):
        b.add_torus(major_radius=0.50, minor_radius=0.045, location=(0.0, hy, 0.52), rotation_deg=(90.0, 0.0, 0.0), scale=(1.12, 0.88, 1.0), mat="M_BrassBand", major_segments=18, minor_segments=8, name="BrassHoop")

    # Sprouting side twig & maple/pine leaves
    b.add_tube([(0.52, -0.35, 0.62), (0.76, -0.25, 0.82), (0.86, -0.15, 0.96)], [0.045, 0.03, 0.018], mat="M_CedarBark", segments=8, name="Twig")
    for lx, ly, lz in ((0.84, -0.18, 0.98), (0.78, -0.08, 0.92), (0.90, -0.12, 0.90)):
        b.add_sphere(radius=0.11, location=(lx, ly, lz), scale=(1.2, 0.7, 0.5), mat="M_LeafGreen", segments=8, rings=5, name="TwigLeaf")

    # Rear paddle-wheel water-turbo booster
    b.add_cylinder(radius=0.22, depth=0.64, location=(0.0, 1.10, 0.56), rotation_deg=(0.0, 90.0, 0.0), mat="M_CedarInner", segments=12, name="PaddleDrum")
    for k in range(6):
        ang = k * (math.pi / 3.0)
        py = 1.10 + math.cos(ang) * 0.28
        pz = 0.56 + math.sin(ang) * 0.28
        b.add_box(size=(0.66, 0.06, 0.18), location=(0.0, py, pz), rotation_deg=(math.degrees(ang), 0.0, 0.0), mat="M_CedarBark", name="PaddleBlade")
    # Twin hydro-jet nozzles flanking waterwheel
    for sx in (-0.42, 0.42):
        b.add_cylinder(radius=0.10, radius_top=0.07, depth=0.38, location=(sx, 1.05, 0.50), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrassBand", segments=12, name="HydroJet")
        b.add_sphere(radius=0.075, location=(sx, 1.24, 0.50), mat="M_WaterGlow", segments=8, rings=5, name="HydroGlow")

    _add_seat(b, y_pos=0.06, z_pos=0.52, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.34, z_pos=0.76, mat_rim="M_CedarInner", mat_col="M_BrassBand")

    for wx, wy in ((-0.74, -0.66), (0.74, -0.66), (-0.76, 0.66), (0.76, 0.66)):
        b.add_cartoon_wheel((wx, wy, 0.29), radius=0.29, width=0.24, tire_mat="M_Tire", rim_mat="M_WoodRim", hub_mat="M_BrassBand")

    b.add_standard_kart_sockets(
        wheel_x=0.75, wheel_front_y=-0.66, wheel_rear_y=0.66, wheel_z=0.29,
        seat_loc=(0.0, 0.06, 0.60), exhaust_x=0.42, exhaust_y=1.24, exhaust_z=0.50,
        item_loc=(0.0, 1.42, 0.58),
    )
    return b


def build_bagpipe_rocket_kart(use_standalone: bool) -> KartWorldAssetBuilder:
    """Scotland: Giant Bagpipe-Rocket Kart — plump tartan bag chassis + 3 angled rocket drone pipes."""
    b = KartWorldAssetBuilder("SK_Kart_BagpipeRocket", category="Karts", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_TartanRed", "tartan_red", roughness=0.65)
    b.define_material("M_TartanGreen", "tartan_green", roughness=0.65)
    b.define_material("M_DarkWood", "dark_wood", roughness=0.42)
    b.define_material("M_BrassBell", "brass", metallic=0.86, roughness=0.24)
    b.define_material("M_RocketFlame", "neon_orange", roughness=0.15, emissive=(1.0, 0.45, 0.05), emissive_strength=1.8)
    b.define_material("M_Tire", "tire_rubber", roughness=0.82)
    b.define_material("M_Rim", "gold", metallic=0.80, roughness=0.28)
    b.define_material("M_Seat", "charcoal", roughness=0.65)

    # Lower metal chassis frame
    b.add_box(size=(1.10, 1.88, 0.16), location=(0.0, 0.0, 0.26), mat="M_DarkWood", bevel=0.03, name="Frame")
    # Plump inflated tartan bagpipe air-bladder body
    b.add_sphere(radius=0.62, location=(0.0, -0.02, 0.56), scale=(1.08, 1.56, 0.72), mat="M_TartanRed", segments=18, rings=12, name="TartanBag")
    # Tartan cross-stripe accent bands
    b.add_torus(major_radius=0.60, minor_radius=0.05, location=(0.0, -0.24, 0.56), rotation_deg=(90.0, 0.0, 0.0), scale=(1.06, 0.70, 1.0), mat="M_TartanGreen", major_segments=18, minor_segments=8, name="TartanBand1")
    b.add_torus(major_radius=0.58, minor_radius=0.05, location=(0.0, 0.28, 0.56), rotation_deg=(90.0, 0.0, 0.0), scale=(1.06, 0.70, 1.0), mat="M_TartanGreen", major_segments=18, minor_segments=8, name="TartanBand2")
    # Front chanter nose-cone horn
    b.add_cone(radius_bottom=0.26, radius_top=0.10, depth=0.62, location=(0.0, -1.04, 0.48), rotation_deg=(-90.0, 0.0, 0.0), mat="M_DarkWood", segments=14, name="FrontChanter")
    b.add_torus(major_radius=0.12, minor_radius=0.03, location=(0.0, -1.34, 0.48), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrassBell", major_segments=14, minor_segments=6, name="ChanterRing")

    # 3 Giant rear angled drone-pipe rocket thrusters!
    drone_specs = [
        (-0.38, 0.78, 0.98, 42.0, -12.0, 1.15),
        (0.00,  0.84, 1.12, 38.0,   0.0, 1.38),
        (0.38,  0.78, 0.98, 42.0,  12.0, 1.15),
    ]
    for dx, dy, dz, rx, ry, length in drone_specs:
        b.add_cylinder(radius=0.09, depth=length, location=(dx, dy, dz), rotation_deg=(rx, ry, 0.0), mat="M_DarkWood", segments=14, name="DronePipe")
        # Decorative brass tuning ferrules
        b.add_torus(major_radius=0.105, minor_radius=0.025, location=(dx, dy, dz), rotation_deg=(rx, ry, 0.0), mat="M_BrassBell", major_segments=14, minor_segments=6, name="DroneFerrule")
        # Flared rocket nozzle bell at pipe top-rear
        top_y = dy + math.sin(math.radians(rx)) * (length * 0.52)
        top_z = dz + math.cos(math.radians(rx)) * (length * 0.52)
        b.add_cone(radius_bottom=0.09, radius_top=0.19, depth=0.26, location=(dx, top_y, top_z), rotation_deg=(rx, ry, 0.0), mat="M_BrassBell", segments=14, name="RocketBell")
        b.add_sphere(radius=0.12, location=(dx, top_y + 0.08, top_z + 0.08), mat="M_RocketFlame", segments=10, rings=6, name="ThrusterGlow")

    _add_seat(b, y_pos=0.02, z_pos=0.62, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.38, z_pos=0.84, mat_rim="M_BrassBell", mat_col="M_DarkWood")

    for wx, wy, rad in ((-0.74, -0.68, 0.28), (0.74, -0.68, 0.28), (-0.78, 0.68, 0.35), (0.78, 0.68, 0.35)):
        b.add_cartoon_wheel((wx, wy, rad), radius=rad, width=0.26, tire_mat="M_Tire", rim_mat="M_Rim", hub_mat="M_TartanRed")

    b.add_standard_kart_sockets(
        wheel_x=0.76, wheel_front_y=-0.68, wheel_rear_y=0.68, wheel_z=0.31,
        seat_loc=(0.0, 0.02, 0.70), exhaust_x=0.38, exhaust_y=1.22, exhaust_z=1.42,
        item_loc=(0.0, 1.32, 0.56),
    )
    return b


def build_argyle_buggy(use_standalone: bool) -> KartWorldAssetBuilder:
    """Scotland: Argyle-Patterned Buggy — rally dune-buggy with raised argyle diamonds & roll cage."""
    b = KartWorldAssetBuilder("SK_Kart_ArgyleBuggy", category="Karts", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_ArgyleNavy", "argyle_navy", roughness=0.38)
    b.define_material("M_ArgyleGold", "argyle_gold", metallic=0.25, roughness=0.35)
    b.define_material("M_ArgylePurple", "thistle_purple", roughness=0.40)
    b.define_material("M_RollCage", "chrome", metallic=0.88, roughness=0.22)
    b.define_material("M_Tire", "tire_rubber", roughness=0.84)
    b.define_material("M_Rim", "argyle_gold", metallic=0.75, roughness=0.30)
    b.define_material("M_Seat", "tartan_red", roughness=0.68)
    b.define_material("M_Headlight", "snow_white", roughness=0.15, emissive=(1.0, 0.96, 0.85), emissive_strength=1.5)

    # Low sculpted buggy body
    b.add_box(size=(1.14, 1.98, 0.24), location=(0.0, 0.0, 0.34), mat="M_ArgyleNavy", bevel=0.06, name="BuggyTub")
    # Sloped front hood
    b.add_box(size=(0.94, 0.78, 0.24), location=(0.0, -0.68, 0.50), rotation_deg=(12.0, 0.0, 0.0), mat="M_ArgyleNavy", bevel=0.05, name="BuggyHood")
    # Raised 3D argyle diamond motif on hood and side pods!
    for dy, mat_d in ((-0.86, "M_ArgyleGold"), (-0.54, "M_ArgylePurple")):
        b.add_box(size=(0.24, 0.24, 0.05), location=(0.0, dy, 0.62), rotation_deg=(12.0, 0.0, 45.0), mat=mat_d, name="HoodArgyleDiamond")
    for sx in (-0.60, 0.60):
        b.add_box(size=(0.14, 0.96, 0.30), location=(sx, 0.02, 0.44), mat="M_ArgyleNavy", bevel=0.04, name="SidePod")
        for dy, mat_d in ((-0.22, "M_ArgyleGold"), (0.04, "M_ArgylePurple"), (0.30, "M_ArgyleGold")):
            b.add_box(size=(0.04, 0.18, 0.18), location=(sx * 1.12, dy, 0.45), rotation_deg=(45.0, 0.0, 0.0), mat=mat_d, name="SideArgyleDiamond")

    # Tubular chrome roll cage over cockpit
    for sx in (-0.42, 0.42):
        b.add_tube(
            [(sx, -0.45, 0.56), (sx, -0.18, 1.12), (sx, 0.45, 1.10), (sx, 0.82, 0.60)],
            [0.036, 0.036, 0.036, 0.036], mat="M_RollCage", segments=8, name="RollCageArch",
        )
    b.add_cylinder(radius=0.034, depth=0.86, location=(0.0, -0.18, 1.12), rotation_deg=(0.0, 90.0, 0.0), mat="M_RollCage", segments=8, name="CageFrontBar")
    b.add_cylinder(radius=0.034, depth=0.86, location=(0.0, 0.45, 1.10), rotation_deg=(0.0, 90.0, 0.0), mat="M_RollCage", segments=8, name="CageRearBar")

    # Rear rally wing spoiler with thistle crest
    for sx in (-0.42, 0.42):
        b.add_box(size=(0.05, 0.24, 0.34), location=(sx, 0.92, 0.72), mat="M_ArgyleNavy", name="WingStrut")
    b.add_box(size=(1.18, 0.30, 0.06), location=(0.0, 0.95, 0.90), rotation_deg=(10.0, 0.0, 0.0), mat="M_ArgyleGold", bevel=0.02, name="RearWing")

    # Headlights & twin exhausts
    for sx in (-0.36, 0.36):
        b.add_cylinder(radius=0.10, depth=0.14, location=(sx, -1.04, 0.48), rotation_deg=(90.0, 0.0, 0.0), mat="M_RollCage", segments=12, name="HeadlightPod")
        b.add_sphere(radius=0.085, location=(sx, -1.11, 0.48), mat="M_Headlight", segments=8, rings=6, name="HeadlightBulb")
        b.add_cylinder(radius=0.065, depth=0.38, location=(sx * 0.92, 1.06, 0.44), rotation_deg=(78.0, 0.0, 0.0), mat="M_RollCage", segments=10, name="ExhaustPipe")

    _add_seat(b, y_pos=0.08, z_pos=0.46, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.30, z_pos=0.72, mat_rim="M_ArgyleGold", mat_col="M_RollCage")

    for wx, wy in ((-0.78, -0.72), (0.78, -0.72), (-0.82, 0.72), (0.82, 0.72)):
        b.add_cartoon_wheel((wx, wy, 0.32), radius=0.32, width=0.28, tire_mat="M_Tire", rim_mat="M_Rim", hub_mat="M_ArgylePurple", knobby=True)

    b.add_standard_kart_sockets(
        wheel_x=0.80, wheel_front_y=-0.72, wheel_rear_y=0.72, wheel_z=0.32,
        seat_loc=(0.0, 0.08, 0.56), exhaust_x=0.33, exhaust_y=1.24, exhaust_z=0.48,
        item_loc=(0.0, 1.32, 0.52),
    )
    return b


def build_soccer_turbo_kart(use_standalone: bool) -> KartWorldAssetBuilder:
    """Brazil: Soccer-Ball Turbo Kart — paneled football chassis with Brazil racing stripes & twin turbo jets."""
    b = KartWorldAssetBuilder("SK_Kart_SoccerTurbo", category="Karts", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_BallWhite", "snow_white", roughness=0.30)
    b.define_material("M_BallBlack", "charcoal", roughness=0.35)
    b.define_material("M_BrazilGreen", "brazil_green", roughness=0.35)
    b.define_material("M_BrazilYellow", "brazil_yellow", roughness=0.30)
    b.define_material("M_TurboGlow", "neon_cyan", roughness=0.15, emissive=(0.1, 0.9, 1.0), emissive_strength=1.6)
    b.define_material("M_Chrome", "chrome", metallic=0.88, roughness=0.20)
    b.define_material("M_Tire", "tire_rubber", roughness=0.78)
    b.define_material("M_Seat", "brazil_blue", roughness=0.60)

    # Low wide aero floorplate
    b.add_box(size=(1.18, 1.96, 0.16), location=(0.0, 0.0, 0.24), mat="M_BrazilGreen", bevel=0.04, name="AeroFloor")
    # Iconic giant soccer-ball nose & sculpted body dome
    b.add_sphere(radius=0.64, location=(0.0, -0.30, 0.56), scale=(1.02, 1.24, 0.72), mat="M_BallWhite", segments=18, rings=12, name="SoccerDome")
    # Raised black pentagon soccer panels across the nose & flanks
    panel_coords = [
        (0.0, -1.04, 0.58, (90.0, 0.0, 0.0)),
        (-0.36, -0.78, 0.74, (55.0, -28.0, 0.0)),
        (0.36, -0.78, 0.74, (55.0, 28.0, 0.0)),
        (0.0, -0.62, 0.96, (18.0, 0.0, 0.0)),
        (-0.56, -0.34, 0.60, (0.0, -78.0, 0.0)),
        (0.56, -0.34, 0.60, (0.0, 78.0, 0.0)),
    ]
    for px, py, pz, rot in panel_coords:
        b.add_cylinder(radius=0.18, depth=0.05, location=(px, py, pz), rotation_deg=rot, mat="M_BallBlack", segments=5, name="SoccerPentagon")

    # Yellow-green sporty rear fairing & side skirts
    b.add_box(size=(1.08, 0.88, 0.34), location=(0.0, 0.44, 0.42), mat="M_BrazilYellow", bevel=0.06, name="RearFairing")
    b.add_box(size=(1.22, 0.16, 0.14), location=(0.0, -1.16, 0.24), mat="M_BrazilYellow", bevel=0.03, name="FrontSplitter")

    # Twin oversized chrome turbo jet turbines on the rear flanks
    for sx in (-0.44, 0.44):
        b.add_cylinder(radius=0.19, radius_top=0.14, depth=0.68, location=(sx, 0.86, 0.56), rotation_deg=(90.0, 0.0, 0.0), mat="M_Chrome", segments=16, name="TurboPod")
        b.add_torus(major_radius=0.15, minor_radius=0.035, location=(sx, 1.20, 0.56), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrazilGreen", major_segments=14, minor_segments=6, name="TurboRing")
        b.add_sphere(radius=0.12, location=(sx, 1.18, 0.56), mat="M_TurboGlow", segments=10, rings=6, name="TurboCore")

    # Rear stadium-arch spoiler
    b.add_box(size=(1.12, 0.24, 0.06), location=(0.0, 0.92, 0.90), rotation_deg=(8.0, 0.0, 0.0), mat="M_BrazilGreen", bevel=0.02, name="TurboWing")
    for sx in (-0.42, 0.42):
        b.add_box(size=(0.05, 0.18, 0.26), location=(sx, 0.88, 0.76), mat="M_BallBlack", name="WingPylon")

    _add_seat(b, y_pos=0.10, z_pos=0.46, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.26, z_pos=0.74, mat_rim="M_BrazilYellow", mat_col="M_Chrome")

    for wx, wy in ((-0.76, -0.68), (0.76, -0.68), (-0.80, 0.68), (0.80, 0.68)):
        b.add_cartoon_wheel((wx, wy, 0.30), radius=0.30, width=0.28, tire_mat="M_Tire", rim_mat="M_BrazilYellow", hub_mat="M_BrazilGreen")

    b.add_standard_kart_sockets(
        wheel_x=0.78, wheel_front_y=-0.68, wheel_rear_y=0.68, wheel_z=0.30,
        seat_loc=(0.0, 0.10, 0.56), exhaust_x=0.44, exhaust_y=1.22, exhaust_z=0.56,
        item_loc=(0.0, 1.34, 0.56),
    )
    return b


def build_coco_buggy(use_standalone: bool) -> KartWorldAssetBuilder:
    """Brazil: V8 Coco-Buggy — giant split coconut shell cockpit, exposed chrome V8 blower & surfboard wing."""
    b = KartWorldAssetBuilder("SK_Kart_CocoBuggy", category="Karts", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_CocoShell", "coconut_brown", roughness=0.80)
    b.define_material("M_CocoMeat", "cream", roughness=0.55)
    b.define_material("M_Bamboo", "bamboo", roughness=0.58)
    b.define_material("M_Chrome", "chrome", metallic=0.92, roughness=0.18)
    b.define_material("M_SurfTeal", "carnival_teal", roughness=0.28)
    b.define_material("M_SurfCoral", "coral_pink", roughness=0.30)
    b.define_material("M_Tire", "tire_rubber", roughness=0.85)
    b.define_material("M_Seat", "carnival_magenta", roughness=0.62)

    # Bamboo rail chassis
    b.add_box(size=(1.08, 1.98, 0.16), location=(0.0, 0.0, 0.26), mat="M_Bamboo", bevel=0.04, name="BambooChassis")

    # Giant split coconut shell cockpit tub (brown outer + creamy white inner rim!)
    b.add_sphere(radius=0.68, location=(0.0, 0.12, 0.56), scale=(1.02, 1.24, 0.64), mat="M_CocoShell", segments=18, rings=10, name="CoconutHull")
    b.add_torus(major_radius=0.62, minor_radius=0.07, location=(0.0, 0.12, 0.72), scale=(1.0, 1.20, 0.75), mat="M_CocoMeat", major_segments=18, minor_segments=8, name="CoconutRim")

    # Exposed front chrome V8 engine block + tall supercharger blower + 8 headers!
    b.add_box(size=(0.56, 0.62, 0.34), location=(0.0, -0.78, 0.46), mat="M_Chrome", bevel=0.04, name="V8Block")
    b.add_box(size=(0.36, 0.44, 0.24), location=(0.0, -0.76, 0.74), mat="M_Chrome", bevel=0.03, name="Supercharger")
    b.add_box(size=(0.40, 0.16, 0.14), location=(0.0, -0.96, 0.88), mat="M_SurfCoral", bevel=0.02, name="BlowerIntake")
    for side in (-1.0, 1.0):
        for i in range(4):
            hy = -0.96 + i * 0.14
            b.add_cylinder(
                radius=0.035, depth=0.34,
                location=(side * 0.36, hy, 0.58),
                rotation_deg=(0.0, side * 42.0, 0.0),
                mat="M_Chrome", segments=8, name="V8Header",
            )

    # Bamboo rear rollbar + tropical surfboard rear wing
    b.add_tube([(-0.46, 0.42, 0.68), (-0.42, 0.46, 1.12), (0.0, 0.48, 1.16), (0.42, 0.46, 1.12), (0.46, 0.42, 0.68)], [0.042] * 5, mat="M_Bamboo", segments=8, name="BambooRollbar")
    b.add_sphere(radius=0.45, location=(0.0, 0.96, 0.96), scale=(1.42, 0.34, 0.10), rotation_deg=(12.0, 0.0, 0.0), mat="M_SurfTeal", segments=16, rings=8, name="SurfboardWing")
    b.add_box(size=(1.10, 0.08, 0.07), location=(0.0, 0.96, 0.98), rotation_deg=(12.0, 0.0, 0.0), mat="M_SurfCoral", name="SurfStripe")

    # Twin angled bamboo-wrapped rear exhausts
    for sx in (-0.38, 0.38):
        b.add_cylinder(radius=0.075, depth=0.44, location=(sx, 1.02, 0.52), rotation_deg=(62.0, 0.0, 0.0), mat="M_Chrome", segments=10, name="CocoExhaust")

    _add_seat(b, y_pos=0.14, z_pos=0.50, mat_seat="M_Seat")
    _add_steering_assembly(b, y_pos=-0.26, z_pos=0.76, mat_rim="M_Bamboo", mat_col="M_Chrome")

    for wx, wy in ((-0.78, -0.70), (0.78, -0.70), (-0.82, 0.72), (0.82, 0.72)):
        b.add_cartoon_wheel((wx, wy, 0.33), radius=0.33, width=0.30, tire_mat="M_Tire", rim_mat="M_SurfTeal", hub_mat="M_SurfCoral", knobby=True)

    b.add_standard_kart_sockets(
        wheel_x=0.80, wheel_front_y=-0.70, wheel_rear_y=0.72, wheel_z=0.33,
        seat_loc=(0.0, 0.14, 0.60), exhaust_x=0.38, exhaust_y=1.22, exhaust_z=0.62,
        item_loc=(0.0, 1.32, 0.56),
    )
    return b


def generate_all_karts(output_dir: str, use_standalone: bool = False) -> List[Dict[str, object]]:
    builders = [
        build_mining_cart,
        build_log_flume_kart,
        build_bagpipe_rocket_kart,
        build_argyle_buggy,
        build_soccer_turbo_kart,
        build_coco_buggy,
    ]
    results = []
    for fn in builders:
        builder = fn(use_standalone=use_standalone)
        meta = builder.export("Karts", output_dir)
        print(f"[Karts] Exported {meta['name']} ({meta['backend']}) | LOD0={meta['lods']['LOD0']} tris | Sockets={len(meta['sockets'])}")
        results.append(meta)
    return results


def main() -> None:
    args = parse_cli_args()
    entries = generate_all_karts(args.output_dir, use_standalone=args.standalone_export)
    write_category_manifest(args.manifest_out, entries)


if __name__ == "__main__":
    main()
