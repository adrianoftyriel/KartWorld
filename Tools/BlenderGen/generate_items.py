#!/usr/bin/env python3
"""
KartWorld Procedural Power-Ups & Item Box Generator (Phase 2).

Generates all 9 offensive/defensive power-up meshes plus the Mystery Item Box
with clean UVs, sockets, materials, and LOD0/1/2 into Content/KartWorld/Meshes/Items/:
  1.  SM_Item_HaggisBomb        (Offensive — lobbed explosive haggis + fuse)
  2.  SM_Item_BagpipeSonicBlast (Offensive — bagpipe megaphone shockwave amp)
  3.  SM_Item_MapleSyrupSlick   (Offensive — poutine/maple syrup vat & slick)
  4.  SM_Item_SambaRocket       (Offensive — carnival homing firework rocket)
  5.  SM_Item_CurlingStone      (Offensive — ricocheting granite curling stone)
  6.  SM_Item_TartanShield      (Defensive — tartan argyle protective dome)
  7.  SM_Item_BeaverDam         (Defensive — rear-dropped log barricade wall)
  8.  SM_Item_EspressoBoost     (Utility   — espresso & yerba mate triple boost)
  9.  SM_Item_MooseAntlerAura   (Utility   — glowing moose antler ram aura)
  10. SM_Item_MysteryCrate      (Pickup    — floating spinning '?' item box)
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


def _add_item_sockets(b: KartWorldAssetBuilder, vfx_z: float = 0.35) -> None:
    b.add_socket("SOCKET_ItemOrigin", (0.0, 0.0, 0.0))
    b.add_socket("SOCKET_VFX_Core", (0.0, 0.0, vfx_z))


def build_haggis_bomb(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_HaggisBomb", category="Items", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_HaggisBody", "haggis_tan", roughness=0.72)
    b.define_material("M_TartanBand", "tartan_red", roughness=0.65)
    b.define_material("M_Rope", "khaki", roughness=0.85)
    b.define_material("M_Spark", "neon_orange", roughness=0.15, emissive=(1.0, 0.45, 0.05), emissive_strength=2.0)

    # Plump tied haggis bomb casing
    b.add_sphere(radius=0.34, location=(0.0, 0.0, 0.34), scale=(1.08, 1.02, 0.94), mat="M_HaggisBody", segments=16, rings=10, name="HaggisSphere")
    # Tartan sash belt around belly
    b.add_torus(major_radius=0.35, minor_radius=0.05, location=(0.0, 0.0, 0.34), mat="M_TartanBand", major_segments=16, minor_segments=8, name="TartanBelt")
    # Cinched tied top collar + flared frill
    b.add_torus(major_radius=0.11, minor_radius=0.035, location=(0.0, 0.0, 0.65), mat="M_Rope", major_segments=12, minor_segments=6, name="CinchString")
    b.add_cone(radius_bottom=0.09, radius_top=0.18, depth=0.14, location=(0.0, 0.0, 0.72), mat="M_HaggisBody", segments=12, name="TopFrill")
    # Curved sputtering fuse + glowing spark star
    b.add_tube([(0.0, 0.0, 0.74), (0.08, -0.04, 0.88), (0.20, -0.06, 0.96)], [0.025, 0.022, 0.018], mat="M_Rope", segments=8, name="BombFuse")
    b.add_sphere(radius=0.07, location=(0.22, -0.06, 0.98), mat="M_Spark", segments=10, rings=6, name="FuseSpark")
    _add_item_sockets(b, vfx_z=0.98)
    return b


def build_bagpipe_sonic_blast(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_BagpipeSonicBlast", category="Items", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_BrassAmp", "brass", metallic=0.86, roughness=0.22)
    b.define_material("M_TartanBag", "tartan_green", roughness=0.68)
    b.define_material("M_DarkWood", "dark_wood", roughness=0.45)
    b.define_material("M_SonicGlow", "neon_cyan", roughness=0.15, emissive=(0.15, 0.92, 1.0), emissive_strength=1.8)

    # Compact bagpipe bladder base + giant flared brass sonic megaphone horn
    b.add_sphere(radius=0.26, location=(0.0, 0.16, 0.30), scale=(1.0, 1.15, 0.88), mat="M_TartanBag", segments=14, rings=8, name="MiniBag")
    b.add_cone(radius_bottom=0.12, radius_top=0.38, depth=0.66, location=(0.0, -0.26, 0.34), rotation_deg=(-90.0, 0.0, 0.0), mat="M_BrassAmp", segments=18, name="SonicHorn")
    # 2 miniature angled drone pipes on top
    for sx in (-0.14, 0.14):
        b.add_cylinder(radius=0.04, depth=0.52, location=(sx, 0.22, 0.62), rotation_deg=(24.0, sx * 40.0, 0.0), mat="M_DarkWood", segments=10, name="MiniDrone")
    # Concentric glowing sonic shockwave rings floating in front of horn bell!
    for idx, (ry, rad) in enumerate(((-0.72, 0.30), (-0.92, 0.44), (-1.12, 0.58))):
        b.add_torus(major_radius=rad, minor_radius=0.025, location=(0.0, ry, 0.34), rotation_deg=(90.0, 0.0, 0.0), mat="M_SonicGlow", major_segments=18, minor_segments=6, name=f"SonicRing_{idx}")
    _add_item_sockets(b, vfx_z=0.34)
    return b


def build_maple_syrup_slick(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_MapleSyrupSlick", category="Items", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_SyrupAmber", "maple_amber", roughness=0.12, emissive=(0.65, 0.30, 0.02), emissive_strength=0.25)
    b.define_material("M_BarrelWood", "cedar_wood", roughness=0.72)
    b.define_material("M_IronBand", "dark_iron", metallic=0.72, roughness=0.40)
    b.define_material("M_FryGold", "brazil_yellow", roughness=0.45)
    b.define_material("M_CheeseCurd", "cream", roughness=0.35)

    # Wide glossy maple-syrup / gravy puddle slick on ground
    b.add_cylinder(radius=1.15, depth=0.05, location=(0.0, 0.0, 0.025), scale=(1.12, 0.92, 1.0), mat="M_SyrupAmber", segments=20, name="SyrupPuddleMain")
    for px, py, rad in ((-0.76, -0.42, 0.42), (0.80, 0.35, 0.46), (-0.48, 0.72, 0.36), (0.52, -0.68, 0.32)):
        b.add_cylinder(radius=rad, depth=0.045, location=(px, py, 0.022), mat="M_SyrupAmber", segments=12, name="SyrupLobe")
    # Tipped overflowing maple-syrup wooden bucket/vat on puddle edge
    b.add_cylinder(radius=0.26, radius_top=0.30, depth=0.48, location=(0.48, 0.42, 0.24), rotation_deg=(68.0, 22.0, 0.0), mat="M_BarrelWood", segments=14, name="SpilledVat")
    b.add_torus(major_radius=0.29, minor_radius=0.025, location=(0.46, 0.36, 0.26), rotation_deg=(68.0, 22.0, 0.0), mat="M_IronBand", major_segments=14, minor_segments=6, name="VatBand")
    # Comedic poutine crispy golden fries & white cheese curds floating in slick!
    for fx, fy, rot in ((-0.25, -0.15, 25.0), (0.12, -0.35, -40.0), (-0.42, 0.22, 72.0), (0.05, 0.14, 10.0)):
        b.add_box(size=(0.30, 0.06, 0.05), location=(fx, fy, 0.06), rotation_deg=(0.0, 0.0, rot), mat="M_FryGold", bevel=0.01, name="PoutineFry")
    for cx, cy in ((-0.10, -0.04), (0.24, -0.16), (-0.28, 0.12), (0.14, 0.26)):
        b.add_sphere(radius=0.07, location=(cx, cy, 0.07), scale=(1.2, 0.9, 0.7), mat="M_CheeseCurd", segments=8, rings=5, name="CheeseCurd")
    _add_item_sockets(b, vfx_z=0.18)
    return b


def build_samba_rocket(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_SambaRocket", category="Items", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_BrazilGreen", "brazil_green", roughness=0.35)
    b.define_material("M_BrazilYellow", "brazil_yellow", roughness=0.32)
    b.define_material("M_BrazilBlue", "brazil_blue", roughness=0.35)
    b.define_material("M_Magenta", "carnival_magenta", roughness=0.32)
    b.define_material("M_Gold", "gold", metallic=0.82, roughness=0.22)
    b.define_material("M_JetGlow", "neon_orange", roughness=0.15, emissive=(1.0, 0.50, 0.08), emissive_strength=2.0)

    # Festive banded carnival firework body (oriented forward along -Y)
    b.add_cylinder(radius=0.20, depth=0.36, location=(0.0, -0.18, 0.36), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrazilGreen", segments=16, name="RocketFront")
    b.add_cylinder(radius=0.21, depth=0.24, location=(0.0, 0.12, 0.36), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrazilYellow", segments=16, name="RocketMid")
    b.add_cylinder(radius=0.20, depth=0.26, location=(0.0, 0.37, 0.36), rotation_deg=(90.0, 0.0, 0.0), mat="M_BrazilBlue", segments=16, name="RocketRear")
    # Golden pointed nosecone
    b.add_cone(radius_bottom=0.20, radius_top=0.015, depth=0.38, location=(0.0, -0.55, 0.36), rotation_deg=(-90.0, 0.0, 0.0), mat="M_Gold", segments=16, name="RocketNose")
    # 4 flamboyant carnival feather tail fins!
    for k in range(4):
        ang = k * 90.0 + 45.0
        rad = math.radians(ang)
        fx = math.cos(rad) * 0.28
        fz = 0.36 + math.sin(rad) * 0.28
        b.add_box(size=(0.24, 0.34, 0.04), location=(fx, 0.38, fz), rotation_deg=(0.0, ang, 0.0), mat="M_Magenta" if k % 2 == 0 else "M_BrazilYellow", bevel=0.01, name="FeatherFin")
    # Glowing exhaust thruster core
    b.add_cone(radius_bottom=0.16, radius_top=0.05, depth=0.28, location=(0.0, 0.62, 0.36), rotation_deg=(90.0, 0.0, 0.0), mat="M_JetGlow", segments=12, name="RocketFlame")
    _add_item_sockets(b, vfx_z=0.36)
    return b


def build_curling_stone(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_CurlingStone", category="Items", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_GraniteDark", "stone_grey", roughness=0.28)
    b.define_material("M_StrikeBand", "cream", roughness=0.22)
    b.define_material("M_HandleRed", "mountie_red", roughness=0.32)
    b.define_material("M_Chrome", "chrome", metallic=0.88, roughness=0.20)

    # Iconic rounded-bevel granite curling stone
    b.add_cylinder(radius=0.36, radius_top=0.44, depth=0.14, location=(0.0, 0.0, 0.07), mat="M_GraniteDark", segments=22, name="StoneLower")
    b.add_cylinder(radius=0.44, depth=0.12, location=(0.0, 0.0, 0.20), mat="M_StrikeBand", segments=22, name="StrikeBand")
    b.add_cylinder(radius=0.44, radius_top=0.34, depth=0.14, location=(0.0, 0.0, 0.33), mat="M_GraniteDark", segments=22, name="StoneUpper")
    # Bright red goose-neck curling handle
    b.add_cylinder(radius=0.11, depth=0.04, location=(0.0, 0.0, 0.42), mat="M_Chrome", segments=14, name="HandleBase")
    b.add_tube([(0.0, 0.0, 0.42), (0.0, 0.0, 0.56), (0.0, -0.26, 0.56)], [0.045, 0.042, 0.038], mat="M_HandleRed", segments=10, name="CurlingHandle")
    _add_item_sockets(b, vfx_z=0.24)
    return b


def build_tartan_shield(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_TartanShield", category="Items", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_ShieldGlow", "neon_cyan", roughness=0.10, emissive=(0.12, 0.85, 1.0), emissive_strength=1.1)
    b.define_material("M_ArgyleGold", "argyle_gold", metallic=0.75, roughness=0.25, emissive=(0.95, 0.72, 0.15), emissive_strength=0.6)
    b.define_material("M_TartanRed", "tartan_red", roughness=0.35, emissive=(0.75, 0.10, 0.16), emissive_strength=0.4)

    # Protective faceted energy sphere/dome shell
    b.add_sphere(radius=1.15, location=(0.0, 0.0, 0.65), mat="M_ShieldGlow", segments=16, rings=10, name="ShieldDome")
    # Orbiting tartan/argyle diamond rune rings
    b.add_torus(major_radius=1.22, minor_radius=0.045, location=(0.0, 0.0, 0.65), rotation_deg=(18.0, 12.0, 0.0), mat="M_ArgyleGold", major_segments=22, minor_segments=6, name="OrbitRingA")
    b.add_torus(major_radius=1.22, minor_radius=0.045, location=(0.0, 0.0, 0.65), rotation_deg=(-18.0, -14.0, 0.0), mat="M_TartanRed", major_segments=22, minor_segments=6, name="OrbitRingB")
    for k in range(6):
        ang = k * (math.pi / 3.0)
        dx = math.cos(ang) * 1.24
        dy = math.sin(ang) * 1.24
        b.add_box(size=(0.18, 0.18, 0.06), location=(dx, dy, 0.65), rotation_deg=(45.0, 45.0, math.degrees(ang)), mat="M_ArgyleGold", name="ArgyleRune")
    _add_item_sockets(b, vfx_z=0.65)
    return b


def build_beaver_dam(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_BeaverDam", category="Items", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_Bark", "dark_wood", roughness=0.84)
    b.define_material("M_ChewedTip", "cedar_wood", roughness=0.65)
    b.define_material("M_SignYellow", "brazil_yellow", roughness=0.45)
    b.define_material("M_Leaf", "pine_green", roughness=0.58)

    # Interlocking wide barricade wall of stacked chewed timber logs
    for row, z in enumerate((0.18, 0.46, 0.72)):
        log_len = 2.45 - row * 0.22
        b.add_cylinder(radius=0.16, depth=log_len, location=(0.0, (row % 2) * 0.06 - 0.03, z), rotation_deg=(0.0, 90.0, 0.0), mat="M_Bark", segments=12, name=f"HorizLog_{row}")
        for side in (-1.0, 1.0):
            b.add_cone(radius_bottom=0.16, radius_top=0.03, depth=0.22, location=(side * (log_len * 0.5 + 0.10), 0.0, z), rotation_deg=(0.0, side * 90.0, 0.0), mat="M_ChewedTip", segments=10, name="ChewedTip")
    # Crisscrossed diagonal bracing stakes
    for sx in (-0.80, -0.25, 0.30, 0.82):
        b.add_cylinder(radius=0.085, depth=1.18, location=(sx, 0.08, 0.56), rotation_deg=(18.0, 12.0 if sx > 0 else -12.0, 0.0), mat="M_Bark", segments=10, name="DamStake")
    # Cheeky wooden roadblock warning plank sign on top
    b.add_box(size=(0.68, 0.08, 0.30), location=(0.0, -0.10, 1.08), rotation_deg=(0.0, 0.0, 5.0), mat="M_SignYellow", bevel=0.015, name="DamWarningSign")
    b.add_sphere(radius=0.16, location=(-0.92, -0.10, 0.88), scale=(1.2, 0.8, 0.7), mat="M_Leaf", segments=8, rings=5, name="DamFoliage")
    _add_item_sockets(b, vfx_z=0.55)
    return b


def build_espresso_boost(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_EspressoBoost", category="Items", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_CupWhite", "snow_white", roughness=0.22)
    b.define_material("M_CoffeeDark", "dark_wood", roughness=0.18)
    b.define_material("M_MateGourd", "cedar_wood", roughness=0.60)
    b.define_material("M_YerbaGreen", "brazil_green", roughness=0.75)
    b.define_material("M_Bombilla", "chrome", metallic=0.90, roughness=0.18)
    b.define_material("M_BoostGlow", "neon_lime", roughness=0.15, emissive=(0.35, 1.0, 0.15), emissive_strength=1.5)

    # Glowing speed saucer base
    b.add_cylinder(radius=0.44, radius_top=0.48, depth=0.06, location=(0.0, 0.0, 0.04), mat="M_CupWhite", segments=18, name="Saucer")
    b.add_torus(major_radius=0.48, minor_radius=0.03, location=(0.0, 0.0, 0.05), mat="M_BoostGlow", major_segments=18, minor_segments=6, name="BoostSaucerRing")
    # Brazilian Espresso demitasse cup (left)
    b.add_cylinder(radius=0.16, radius_top=0.20, depth=0.30, location=(-0.18, 0.0, 0.22), mat="M_CupWhite", segments=14, name="EspressoCup")
    b.add_cylinder(radius=0.18, depth=0.04, location=(-0.18, 0.0, 0.35), mat="M_CoffeeDark", segments=14, name="EspressoCrema")
    b.add_torus(major_radius=0.09, minor_radius=0.024, location=(-0.38, 0.0, 0.22), rotation_deg=(90.0, 0.0, 0.0), mat="M_CupWhite", major_segments=12, minor_segments=6, name="CupHandle")
    # Traditional Yerba Mate gourd + chrome bombilla straw (right)
    b.add_sphere(radius=0.19, location=(0.18, 0.02, 0.23), scale=(1.0, 1.0, 1.08), mat="M_MateGourd", segments=14, rings=8, name="MateGourd")
    b.add_cylinder(radius=0.13, depth=0.05, location=(0.18, 0.02, 0.42), mat="M_YerbaGreen", segments=12, name="YerbaLeaves")
    b.add_cylinder(radius=0.02, depth=0.38, location=(0.24, 0.02, 0.56), rotation_deg=(0.0, 22.0, 0.0), mat="M_Bombilla", segments=8, name="BombillaStraw")
    # Floating triple-boost energy chevrons above cups
    for cz in (0.62, 0.78, 0.94):
        b.add_torus(major_radius=0.18, minor_radius=0.022, location=(0.0, 0.0, cz), mat="M_BoostGlow", major_segments=14, minor_segments=6, name="SteamBoostRing")
    _add_item_sockets(b, vfx_z=0.65)
    return b


def build_moose_antler_aura(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_MooseAntlerAura", category="Items", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_AuraGold", "gold", metallic=0.55, roughness=0.18, emissive=(1.0, 0.75, 0.12), emissive_strength=1.4)
    b.define_material("M_AuraCore", "neon_orange", roughness=0.15, emissive=(1.0, 0.45, 0.05), emissive_strength=1.8)

    # Spectral forward-ramming energy bumper collar + huge sweeping glowing moose antlers!
    b.add_torus(major_radius=0.72, minor_radius=0.07, location=(0.0, 0.0, 0.48), scale=(1.05, 1.35, 1.0), mat="M_AuraCore", major_segments=20, minor_segments=8, name="RamEnergyCollar")
    for side in (-1.0, 1.0):
        b.add_tube(
            [(side * 0.24, -0.78, 0.54), (side * 0.64, -1.04, 0.72), (side * 1.06, -1.12, 0.96), (side * 1.24, -0.96, 1.18)],
            [0.075, 0.11, 0.13, 0.045], mat="M_AuraGold", segments=10, name="SpectralAntler",
        )
        for tx, ty, tz in ((0.64, -1.24, 0.94), (0.94, -1.32, 1.16), (1.18, -1.20, 1.32)):
            b.add_cone(radius_bottom=0.055, radius_top=0.012, depth=0.38, location=(side * tx, ty, tz), rotation_deg=(-35.0, side * 18.0, 0.0), mat="M_AuraGold", segments=8, name="SpectralTine")
    # Forward ram shock chevron
    b.add_cone(radius_bottom=0.42, radius_top=0.06, depth=0.55, location=(0.0, -1.16, 0.48), rotation_deg=(-90.0, 0.0, 0.0), scale=(1.35, 1.0, 0.55), mat="M_AuraCore", segments=8, name="RamChevron")
    _add_item_sockets(b, vfx_z=0.65)
    return b


def build_mystery_crate(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Item_MysteryCrate", category="Items", theme="Global", use_standalone=use_standalone)
    b.define_material("M_CrateGlass", "sky_cyan", roughness=0.12, emissive=(0.15, 0.70, 1.0), emissive_strength=0.95)
    b.define_material("M_FrameGold", "gold", metallic=0.85, roughness=0.22)
    b.define_material("M_QuestionGlow", "brazil_yellow", roughness=0.15, emissive=(1.0, 0.92, 0.18), emissive_strength=1.8)

    # Beveled glowing mystery box body
    b.add_box(size=(0.90, 0.90, 0.90), location=(0.0, 0.0, 0.55), mat="M_CrateGlass", bevel=0.12, name="CrateCore")
    # 8 metallic corner brackets
    for sx in (-0.42, 0.42):
        for sy in (-0.42, 0.42):
            for sz in (0.13, 0.97):
                b.add_box(size=(0.18, 0.18, 0.18), location=(sx, sy, sz), mat="M_FrameGold", bevel=0.03, name="CornerBracket")
    # Floating 3D '?' icon emblem inside/embossed on front & back
    for sy in (-0.47, 0.47):
        b.add_tube([(0.0, sy, 0.48), (0.0, sy, 0.56), (0.12, sy, 0.64), (0.08, sy, 0.76), (-0.08, sy, 0.76), (-0.12, sy, 0.68)], [0.045] * 6, mat="M_QuestionGlow", segments=8, name="QuestionHook")
        b.add_sphere(radius=0.055, location=(0.0, sy, 0.34), mat="M_QuestionGlow", segments=8, rings=6, name="QuestionDot")
    _add_item_sockets(b, vfx_z=0.55)
    return b


def generate_all_items(output_dir: str, use_standalone: bool = False) -> List[Dict[str, object]]:
    builders = [
        build_haggis_bomb,
        build_bagpipe_sonic_blast,
        build_maple_syrup_slick,
        build_samba_rocket,
        build_curling_stone,
        build_tartan_shield,
        build_beaver_dam,
        build_espresso_boost,
        build_moose_antler_aura,
        build_mystery_crate,
    ]
    results = []
    for fn in builders:
        builder = fn(use_standalone=use_standalone)
        meta = builder.export("Items", output_dir)
        print(f"[Items] Exported {meta['name']} ({meta['backend']}) | LOD0={meta['lods']['LOD0']} tris")
        results.append(meta)
    return results


def main() -> None:
    args = parse_cli_args()
    entries = generate_all_items(args.output_dir, use_standalone=args.standalone_export)
    write_category_manifest(args.manifest_out, entries)


if __name__ == "__main__":
    main()
