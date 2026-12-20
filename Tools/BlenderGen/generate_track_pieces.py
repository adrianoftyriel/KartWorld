#!/usr/bin/env python3
"""
KartWorld Procedural Modular Track & Environment Pieces Generator (Phase 2).

Generates 18 stylized modular track/prop kits across all 3 international tracks
with clean UVs, spline-snap sockets, materials, and LOD0/1/2 meshes under
Content/KartWorld/Meshes/Tracks/{Canada,Scotland,Brazil}/:

Canada — Rocky Mountain Mine & Maple Run (Tracks/Canada/):
  1. SM_Track_CA_MineTrestle
  2. SM_Track_CA_IceRiverBridge
  3. SM_Track_CA_MapleSyrupVat
  4. SM_Track_CA_LumberSawHazard
  5. SM_Track_CA_PineTree
  6. SM_Track_CA_BoostPad

Scotland — Highland Loch & Castle Circuit (Tracks/Scotland/):
  7.  SM_Track_SC_CastleBattlement
  8.  SM_Track_SC_TartanBoostPad
  9.  SM_Track_SC_LochBridge
  10. SM_Track_SC_RollingBoulder
  11. SM_Track_SC_ThistleBanner
  12. SM_Track_SC_StoneArch

Brazil — Carnival Coast & Jungle Canopy (Tracks/Brazil/):
  13. SM_Track_BR_FavelaFacade
  14. SM_Track_BR_CarnivalFloat
  15. SM_Track_BR_VineBridge
  16. SM_Track_BR_Boardwalk
  17. SM_Track_BR_PalmTree
  18. SM_Track_BR_BoostPad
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


def _add_spline_sockets(b: KartWorldAssetBuilder, half_len: float, deck_z: float = 0.0) -> None:
    b.add_socket("SOCKET_SplineStart", (0.0, -half_len, deck_z))
    b.add_socket("SOCKET_SplineEnd", (0.0, half_len, deck_z))


# ===========================================================================
# CANADA — Rocky Mountain Mine & Maple Run
# ===========================================================================

def build_ca_mine_trestle(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_MineTrestle", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_Timber", "cedar_wood", roughness=0.78)
    b.define_material("M_DarkBeam", "dark_wood", roughness=0.82)
    b.define_material("M_RailSteel", "steel", metallic=0.80, roughness=0.35)
    b.define_material("M_Lantern", "neon_orange", roughness=0.2, emissive=(1.0, 0.72, 0.2), emissive_strength=1.4)

    # Planked wooden trestle roadway (12m wide x 16m long)
    b.add_box(size=(12.0, 16.0, 0.55), location=(0.0, 0.0, -0.275), mat="M_Timber", bevel=0.06, name="TrestleDeck")
    # Decorative embedded mining rails along center
    for rx in (-2.4, 2.4):
        b.add_box(size=(0.18, 16.0, 0.08), location=(rx, 0.0, 0.04), mat="M_RailSteel", name="MineRail")
    # Guardrails & cross-braced trestle bents underneath
    for sx in (-5.8, 5.8):
        b.add_box(size=(0.35, 16.0, 0.30), location=(sx, 0.0, 1.05), mat="M_DarkBeam", name="TopGuardRail")
        b.add_box(size=(0.35, 16.0, 0.24), location=(sx, 0.0, 0.55), mat="M_DarkBeam", name="MidGuardRail")
        for py in (-6.0, -2.0, 2.0, 6.0):
            b.add_box(size=(0.42, 0.42, 1.30), location=(sx, py, 0.65), mat="M_DarkBeam", name="RailPost")
    for by in (-5.0, 5.0):
        for bx in (-4.8, 0.0, 4.8):
            b.add_box(size=(0.60, 0.60, 6.50), location=(bx, by, -3.55), mat="M_DarkBeam", name="TrestlePillar")
        b.add_box(size=(10.5, 0.45, 0.45), location=(0.0, by, -3.20), rotation_deg=(0.0, 24.0, 0.0), mat="M_Timber", name="CrossBraceA")
        b.add_box(size=(10.5, 0.45, 0.45), location=(0.0, by, -3.20), rotation_deg=(0.0, -24.0, 0.0), mat="M_Timber", name="CrossBraceB")
    # Warm lantern posts at corners
    for sx in (-5.8, 5.8):
        b.add_sphere(radius=0.28, location=(sx, -6.0, 1.50), mat="M_Lantern", segments=10, rings=6, name="MineLantern")
    _add_spline_sockets(b, half_len=8.0, deck_z=0.0)
    return b


def build_ca_ice_river_bridge(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_IceRiverBridge", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_GlazeIce", "ice_blue", roughness=0.08, emissive=(0.15, 0.55, 0.85), emissive_strength=0.25)
    b.define_material("M_SnowBank", "snow_white", roughness=0.72)
    b.define_material("M_Rock", "stone_grey", roughness=0.80)

    # Slick crystalline arched ice shortcut roadway (9m wide x 14m long)
    b.add_box(size=(9.0, 14.0, 0.65), location=(0.0, 0.0, -0.32), mat="M_GlazeIce", bevel=0.14, name="IceDeck")
    # Fluffy snowbank curbs flanking the ice bridge
    for sx in (-4.4, 4.4):
        for sy in (-5.0, -1.8, 1.8, 5.0):
            b.add_sphere(radius=0.85, location=(sx, sy, 0.25), scale=(0.85, 1.9, 0.65), mat="M_SnowBank", segments=10, rings=6, name="SnowCurb")
    # Dramatic jagged icicles hanging beneath the shortcut bridge
    for ix in (-3.2, -1.2, 1.2, 3.2):
        for iy in (-4.0, 0.0, 4.0):
            b.add_cone(radius_bottom=0.38, radius_top=0.04, depth=2.10, location=(ix, iy, -1.50), rotation_deg=(180.0, 0.0, 0.0), mat="M_GlazeIce", segments=8, name="Icicle")
    _add_spline_sockets(b, half_len=7.0, deck_z=0.0)
    return b


def build_ca_maple_syrup_vat(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_MapleSyrupVat", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_CedarStave", "cedar_wood", roughness=0.72)
    b.define_material("M_IronHoop", "dark_iron", metallic=0.75, roughness=0.38)
    b.define_material("M_MapleSyrup", "maple_amber", roughness=0.10, emissive=(0.75, 0.35, 0.02), emissive_strength=0.35)
    b.define_material("M_MapleRed", "mountie_red", roughness=0.45)

    # Giant wooden stave barrel vat (5.5m tall landmark prop)
    b.add_cylinder(radius=2.40, radius_top=2.25, depth=5.20, location=(0.0, 0.0, 2.60), mat="M_CedarStave", segments=20, name="SyrupVatBody")
    for hz in (0.90, 2.60, 4.30):
        b.add_torus(major_radius=2.36, minor_radius=0.12, location=(0.0, 0.0, hz), mat="M_IronHoop", major_segments=20, minor_segments=8, name="VatIronHoop")
    # Overflowing shimmering golden maple syrup top pool + pouring tap waterfall!
    b.add_cylinder(radius=2.15, depth=0.22, location=(0.0, 0.0, 5.20), mat="M_MapleSyrup", segments=18, name="SyrupSurface")
    b.add_cylinder(radius=0.32, depth=1.20, location=(0.0, -2.55, 2.80), rotation_deg=(90.0, 0.0, 0.0), mat="M_IronHoop", segments=12, name="TapSpout")
    b.add_cylinder(radius=0.24, radius_top=0.42, depth=2.80, location=(0.0, -3.10, 1.40), mat="M_MapleSyrup", segments=12, name="SyrupWaterfall")
    b.add_cylinder(radius=1.35, depth=0.10, location=(0.0, -3.10, 0.05), mat="M_MapleSyrup", segments=14, name="SyrupSplashPool")
    # Red maple emblem plaque on vat front
    b.add_box(size=(1.10, 0.14, 1.10), location=(0.0, -2.36, 3.60), rotation_deg=(0.0, 45.0, 0.0), mat="M_MapleRed", bevel=0.04, name="MapleBadge")
    b.add_socket("SOCKET_VFX_Pour", (0.0, -3.10, 2.75))
    return b


def build_ca_lumber_saw_hazard(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_LumberSawHazard", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_SawSteel", "chrome", metallic=0.92, roughness=0.18)
    b.define_material("M_DangerRed", "mountie_red", roughness=0.40)
    b.define_material("M_TimberFrame", "dark_wood", roughness=0.78)
    b.define_material("M_WarningYellow", "brazil_yellow", roughness=0.45)

    # Overhead lumber-mill gantry arch spanning track slot
    for sx in (-4.2, 4.2):
        b.add_box(size=(0.65, 0.65, 4.40), location=(sx, 0.0, 2.20), mat="M_TimberFrame", bevel=0.05, name="GantryPost")
    b.add_box(size=(9.20, 0.70, 0.60), location=(0.0, 0.0, 4.40), mat="M_WarningYellow", bevel=0.05, name="GantryBeam")
    # Sliding central carriage + massive spinning buzzsaw blade!
    b.add_box(size=(1.10, 0.85, 1.80), location=(0.0, 0.0, 3.10), mat="M_DangerRed", bevel=0.06, name="SawCarriage")
    b.add_cylinder(radius=1.45, depth=0.12, location=(0.0, 0.0, 1.65), rotation_deg=(90.0, 0.0, 0.0), mat="M_SawSteel", segments=24, name="SawDisc")
    b.add_cylinder(radius=0.36, depth=0.24, location=(0.0, 0.0, 1.65), rotation_deg=(90.0, 0.0, 0.0), mat="M_DangerRed", segments=14, name="SawHub")
    for k in range(12):
        ang = k * (math.pi * 2.0 / 12.0)
        tx = math.cos(ang) * 1.54
        tz = 1.65 + math.sin(ang) * 1.54
        b.add_cone(radius_bottom=0.18, radius_top=0.02, depth=0.32, location=(tx, 0.0, tz), rotation_deg=(0.0, math.degrees(ang) - 90.0, 0.0), mat="M_SawSteel", segments=4, name="SawTooth")
    b.add_socket("SOCKET_HazardPivot", (0.0, 0.0, 1.65))
    return b


def build_ca_pine_tree(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_PineTree", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_Trunk", "dark_wood", roughness=0.84)
    b.define_material("M_Pine", "pine_green", roughness=0.68)
    b.define_material("M_SnowCap", "snow_white", roughness=0.72)

    b.add_cylinder(radius=0.48, radius_top=0.28, depth=2.40, location=(0.0, 0.0, 1.20), mat="M_Trunk", segments=10, name="PineTrunk")
    tiers = [(2.60, 2.20, 2.40), (4.20, 1.75, 2.10), (5.60, 1.25, 1.85)]
    for tz, rad, h in tiers:
        b.add_cone(radius_bottom=rad, radius_top=0.06, depth=h, location=(0.0, 0.0, tz), mat="M_Pine", segments=12, name="PineTier")
        b.add_cone(radius_bottom=rad * 0.62, radius_top=0.05, depth=h * 0.45, location=(0.0, 0.0, tz + h * 0.30), mat="M_SnowCap", segments=12, name="SnowTier")
    b.add_socket("SOCKET_PropOrigin", (0.0, 0.0, 0.0))
    return b


def build_ca_boost_pad(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_CA_BoostPad", category="Tracks", theme="Canada", use_standalone=use_standalone)
    b.define_material("M_Frame", "dark_iron", metallic=0.70, roughness=0.35)
    b.define_material("M_MapleBoost", "neon_orange", roughness=0.15, emissive=(1.0, 0.42, 0.05), emissive_strength=1.8)
    b.define_material("M_GoldChevron", "gold", roughness=0.20, emissive=(1.0, 0.85, 0.12), emissive_strength=1.5)

    b.add_box(size=(4.60, 6.20, 0.10), location=(0.0, 0.0, 0.05), mat="M_Frame", bevel=0.04, name="PadFrame")
    b.add_box(size=(4.10, 5.70, 0.12), location=(0.0, 0.0, 0.06), mat="M_MapleBoost", bevel=0.02, name="PadGlow")
    for cy in (-1.50, 0.0, 1.50):
        for side in (-1.0, 1.0):
            b.add_box(size=(1.45, 0.42, 0.06), location=(side * 0.56, cy, 0.14), rotation_deg=(0.0, 0.0, side * 32.0), mat="M_GoldChevron", name="BoostChevron")
    b.add_socket("SOCKET_BoostForward", (0.0, -2.80, 0.15))
    return b


# ===========================================================================
# SCOTLAND — Highland Loch & Castle Circuit
# ===========================================================================

def build_sc_castle_battlement(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_CastleBattlement", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_CastleStone", "stone_grey", roughness=0.82)
    b.define_material("M_MossStone", "moss_stone", roughness=0.85)
    b.define_material("M_DrawbridgeWood", "cedar_wood", roughness=0.75)
    b.define_material("M_TartanBanner", "tartan_red", roughness=0.68)

    # Cobblestone castle rampart road deck (12m wide x 16m long)
    b.add_box(size=(12.0, 16.0, 0.65), location=(0.0, 0.0, -0.325), mat="M_CastleStone", bevel=0.08, name="CastleRoadDeck")
    # Crenellated medieval battlement walls & merlons along both sides
    for sx in (-6.1, 6.1):
        b.add_box(size=(0.90, 16.0, 1.50), location=(sx, 0.0, 0.75), mat="M_CastleStone", bevel=0.06, name="ParapetWall")
        for my in (-6.4, -3.2, 0.0, 3.2, 6.4):
            b.add_box(size=(0.98, 1.60, 0.85), location=(sx, my, 1.90), mat="M_MossStone", bevel=0.05, name="Merlon")
    # Twin castle gatehouse turrets + overhead stone archway
    for sx in (-6.5, 6.5):
        b.add_cylinder(radius=1.55, depth=7.20, location=(sx, 0.0, 3.60), mat="M_CastleStone", segments=14, name="GateTurret")
        b.add_cone(radius_bottom=1.80, radius_top=0.10, depth=2.60, location=(sx, 0.0, 8.40), mat="M_TartanBanner", segments=14, name="TurretSpire")
    b.add_box(size=(13.2, 1.80, 1.40), location=(0.0, 0.0, 6.40), mat="M_CastleStone", bevel=0.08, name="GateArchLintel")
    _add_spline_sockets(b, half_len=8.0, deck_z=0.0)
    return b


def build_sc_tartan_boost_pad(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_TartanBoostPad", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_StoneTrim", "stone_grey", roughness=0.65)
    b.define_material("M_TartanGlowRed", "tartan_red", roughness=0.20, emissive=(0.95, 0.14, 0.22), emissive_strength=1.4)
    b.define_material("M_TartanGlowGreen", "tartan_green", roughness=0.20, emissive=(0.10, 0.85, 0.45), emissive_strength=1.4)
    b.define_material("M_NeonGold", "argyle_gold", roughness=0.15, emissive=(1.0, 0.85, 0.18), emissive_strength=1.8)

    b.add_box(size=(4.80, 6.40, 0.10), location=(0.0, 0.0, 0.05), mat="M_StoneTrim", bevel=0.04, name="TartanPadBase")
    b.add_box(size=(4.20, 5.80, 0.12), location=(0.0, 0.0, 0.06), mat="M_TartanGlowRed", name="TartanPadField")
    # Glowing tartan criss-cross stripes + forward chevrons
    for sx in (-1.1, 1.1):
        b.add_box(size=(0.55, 5.80, 0.13), location=(sx, 0.0, 0.07), mat="M_TartanGlowGreen", name="TartanStripeV")
    for cy in (-1.6, 0.0, 1.6):
        for side in (-1.0, 1.0):
            b.add_box(size=(1.40, 0.36, 0.06), location=(side * 0.55, cy, 0.14), rotation_deg=(0.0, 0.0, side * 34.0), mat="M_NeonGold", name="TartanChevron")
    b.add_socket("SOCKET_BoostForward", (0.0, -2.90, 0.15))
    return b


def build_sc_loch_bridge(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_LochBridge", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_WetStone", "stone_grey", roughness=0.45)
    b.define_material("M_Moss", "moss_stone", roughness=0.80)
    b.define_material("M_LanternGlow", "neon_cyan", roughness=0.18, emissive=(0.35, 0.92, 1.0), emissive_strength=1.4)
    b.define_material("M_Iron", "dark_iron", metallic=0.75, roughness=0.40)

    # Arched Highland stone loch bridge (11m wide x 16m long)
    b.add_box(size=(11.0, 16.0, 0.70), location=(0.0, 0.0, -0.35), mat="M_WetStone", bevel=0.08, name="LochBridgeDeck")
    # Twin low mossy stone parapets & arched stone piers
    for sx in (-5.3, 5.3):
        b.add_box(size=(0.75, 16.0, 1.05), location=(sx, 0.0, 0.52), mat="M_Moss", bevel=0.06, name="BridgeParapet")
        for ly in (-5.5, 5.5):
            b.add_cylinder(radius=0.14, depth=2.20, location=(sx, ly, 1.80), mat="M_Iron", segments=8, name="LanternPost")
            b.add_sphere(radius=0.28, location=(sx, ly, 2.95), mat="M_LanternGlow", segments=10, rings=6, name="MistLantern")
    for py in (-5.5, 5.5):
        b.add_box(size=(11.2, 2.40, 5.20), location=(0.0, py, -3.20), mat="M_WetStone", bevel=0.10, name="BridgePier")
    _add_spline_sockets(b, half_len=8.0, deck_z=0.0)
    return b


def build_sc_rolling_boulder(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_RollingBoulder", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_Granite", "stone_grey", roughness=0.84)
    b.define_material("M_MossPatch", "moss_stone", roughness=0.88)
    b.define_material("M_RuneGlow", "thistle_purple", roughness=0.25, emissive=(0.65, 0.20, 0.90), emissive_strength=1.0)

    # Chunky stylized faceted Highland rolling boulder hazard (radius ~1.8m)
    b.add_sphere(radius=1.75, location=(0.0, 0.0, 1.75), scale=(1.04, 0.96, 1.02), mat="M_Granite", segments=10, rings=7, name="BoulderCore")
    for mx, my, mz in ((-0.95, -0.60, 2.45), (0.88, 0.55, 2.30), (0.10, -1.10, 1.55)):
        b.add_sphere(radius=0.65, location=(mx, my, mz), scale=(1.1, 0.9, 0.7), mat="M_MossPatch", segments=8, rings=5, name="MossClump")
    b.add_torus(major_radius=1.78, minor_radius=0.07, location=(0.0, 0.0, 1.75), rotation_deg=(35.0, 20.0, 0.0), mat="M_RuneGlow", major_segments=16, minor_segments=6, name="CelticRuneBand")
    b.add_socket("SOCKET_HazardCenter", (0.0, 0.0, 1.75))
    return b


def build_sc_thistle_banner(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_ThistleBanner", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_WoodPole", "dark_wood", roughness=0.72)
    b.define_material("M_BannerCloth", "argyle_navy", roughness=0.78)
    b.define_material("M_GoldTrim", "argyle_gold", metallic=0.65, roughness=0.30)
    b.define_material("M_Thistle", "thistle_purple", roughness=0.45)

    b.add_cylinder(radius=0.14, depth=6.20, location=(0.0, 0.0, 3.10), mat="M_WoodPole", segments=10, name="BannerPole")
    b.add_cylinder(radius=0.10, depth=2.10, location=(0.95, 0.0, 5.45), rotation_deg=(0.0, 90.0, 0.0), mat="M_WoodPole", segments=8, name="CrossBar")
    b.add_box(size=(1.75, 0.10, 3.40), location=(0.95, 0.0, 3.70), mat="M_BannerCloth", bevel=0.02, name="BannerFabric")
    b.add_box(size=(0.65, 0.14, 0.65), location=(0.95, 0.0, 4.10), rotation_deg=(0.0, 45.0, 0.0), mat="M_GoldTrim", name="BannerDiamond")
    # Purple thistle finial atop pole
    b.add_sphere(radius=0.34, location=(0.0, 0.0, 6.40), mat="M_Thistle", segments=10, rings=6, name="ThistleFinial")
    b.add_socket("SOCKET_PropOrigin", (0.0, 0.0, 0.0))
    return b


def build_sc_stone_arch(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_SC_StoneArch", category="Tracks", theme="Scotland", use_standalone=use_standalone)
    b.define_material("M_Stone", "stone_grey", roughness=0.85)
    b.define_material("M_Moss", "moss_stone", roughness=0.88)

    for sx in (-6.8, 6.8):
        b.add_box(size=(1.80, 2.20, 7.60), location=(sx, 0.0, 3.80), mat="M_Stone", bevel=0.16, name="StandingPillar")
    b.add_box(size=(15.8, 2.50, 1.85), location=(0.0, 0.0, 7.80), mat="M_Moss", bevel=0.18, name="ArchLintel")
    b.add_socket("SOCKET_ArchCenter", (0.0, 0.0, 0.0))
    return b


# ===========================================================================
# BRAZIL — Carnival Coast & Jungle Canopy
# ===========================================================================

def build_br_favela_facade(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_FavelaFacade", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_Coral", "coral_pink", roughness=0.72)
    b.define_material("M_SunYellow", "brazil_yellow", roughness=0.70)
    b.define_material("M_Teal", "carnival_teal", roughness=0.70)
    b.define_material("M_RoofTile", "toucan_orange", roughness=0.78)
    b.define_material("M_WindowDark", "navy_blue", roughness=0.25)
    b.define_material("M_Concrete", "cream", roughness=0.80)

    # Stacked colorful stepped hillside favela buildings (trackside rooftop vista)
    blocks = [
        (-3.2, 0.0, 2.4, (4.2, 4.2, 4.8), "M_Coral"),
        (1.2, 0.4, 3.2, (4.8, 4.4, 6.4), "M_SunYellow"),
        (5.4, -0.3, 2.1, (3.8, 3.8, 4.2), "M_Teal"),
        (-0.8, 0.8, 5.8, (4.0, 3.6, 3.0), "M_Teal"),
    ]
    for bx, by, bz, sz, mat in blocks:
        b.add_box(size=sz, location=(bx, by, bz), mat=mat, bevel=0.08, name="FavelaBlock")
        b.add_box(size=(sz[0] + 0.35, sz[1] + 0.35, 0.25), location=(bx, by, bz + sz[2] * 0.5 + 0.12), mat="M_RoofTile", bevel=0.04, name="RoofOverhang")
        # Windows on front face
        for wx in (-0.9, 0.9):
            b.add_box(size=(0.75, 0.12, 0.95), location=(bx + wx, by - sz[1] * 0.5 - 0.04, bz + 0.4), mat="M_WindowDark", name="Window")
    b.add_socket("SOCKET_PropOrigin", (0.0, 0.0, 0.0))
    return b


def build_br_carnival_float(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_CarnivalFloat", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_Gold", "gold", metallic=0.82, roughness=0.22)
    b.define_material("M_Magenta", "carnival_magenta", roughness=0.35)
    b.define_material("M_Teal", "carnival_teal", roughness=0.35)
    b.define_material("M_Yellow", "brazil_yellow", roughness=0.35)
    b.define_material("M_NeonGlow", "neon_cyan", roughness=0.15, emissive=(0.12, 0.95, 1.0), emissive_strength=1.5)

    # Giant festive carnival parade float stage + feathered sunburst archway
    b.add_box(size=(7.2, 11.0, 1.50), location=(0.0, 0.0, 0.95), mat="M_Magenta", bevel=0.14, name="FloatDeck")
    b.add_box(size=(7.5, 11.3, 0.35), location=(0.0, 0.0, 1.75), mat="M_Gold", bevel=0.06, name="FloatTrim")
    # Giant sunburst feather crest at rear of parade float
    b.add_sphere(radius=1.40, location=(0.0, 3.20, 3.60), scale=(1.1, 0.4, 1.1), mat="M_Gold", segments=14, rings=8, name="SunburstCore")
    for idx in range(9):
        ang = -72.0 + idx * 18.0
        fx = math.sin(math.radians(ang)) * 3.10
        fz = 3.60 + math.cos(math.radians(ang)) * 2.80
        mat_f = ("M_Teal", "M_Yellow", "M_Magenta")[idx % 3]
        b.add_box(size=(0.65, 0.24, 3.20), location=(fx, 3.40, fz), rotation_deg=(0.0, ang, 0.0), mat=mat_f, bevel=0.05, name="FloatPlume")
    # Giant bass speaker stacks at float front corners
    for sx in (-2.6, 2.6):
        b.add_box(size=(1.40, 1.40, 2.40), location=(sx, -3.80, 2.90), mat="M_Teal", bevel=0.06, name="SpeakerBox")
        b.add_torus(major_radius=0.48, minor_radius=0.08, location=(sx, -4.52, 3.30), rotation_deg=(90.0, 0.0, 0.0), mat="M_NeonGlow", major_segments=14, minor_segments=6, name="SpeakerCone")
    b.add_socket("SOCKET_VFX_Confetti", (0.0, 0.0, 5.60))
    return b


def build_br_vine_bridge(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_VineBridge", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_Bamboo", "bamboo", roughness=0.62)
    b.define_material("M_VineGreen", "brazil_green", roughness=0.68)
    b.define_material("M_JungleWood", "cedar_wood", roughness=0.75)

    # Jungle canopy suspended bamboo-plank bridge (10m wide x 16m long)
    for idx in range(10):
        py = -7.2 + idx * 1.6
        b.add_box(size=(10.0, 1.38, 0.34), location=(0.0, py, -0.17), mat="M_Bamboo", bevel=0.05, name=f"BambooPlank_{idx}")
    # Thick suspension jungle vines arching along both sides
    for sx in (-5.1, 5.1):
        b.add_tube(
            [(sx, -8.0, 2.8), (sx, -4.0, 1.5), (sx, 0.0, 1.15), (sx, 4.0, 1.5), (sx, 8.0, 2.8)],
            [0.24, 0.20, 0.18, 0.20, 0.24], mat="M_VineGreen", segments=8, name="SuspensionVine",
        )
        for py in (-7.6, 7.6):
            b.add_cylinder(radius=0.32, depth=3.60, location=(sx, py, 1.60), mat="M_JungleWood", segments=10, name="BridgeTowerPost")
    _add_spline_sockets(b, half_len=8.0, deck_z=0.0)
    return b


def build_br_boardwalk(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_Boardwalk", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_BoardwalkWood", "cedar_wood", roughness=0.65)
    b.define_material("M_Sand", "sand_tan", roughness=0.85)
    b.define_material("M_WaveWhite", "snow_white", roughness=0.55)
    b.define_material("M_WaveDark", "charcoal", roughness=0.55)
    b.define_material("M_UmbrellaTeal", "carnival_teal", roughness=0.45)

    # Beachside boardwalk deck with Copacabana monochrome sidewalk border
    b.add_box(size=(12.0, 16.0, 0.50), location=(0.0, 0.0, -0.25), mat="M_BoardwalkWood", bevel=0.06, name="BoardwalkDeck")
    for sx in (-5.6, 5.6):
        b.add_box(size=(1.40, 16.0, 0.54), location=(sx, 0.0, -0.22), mat="M_WaveWhite", name="PromenadeCurb")
        for wy in (-6.0, -2.0, 2.0, 6.0):
            b.add_box(size=(0.90, 1.60, 0.06), location=(sx, wy, 0.07), mat="M_WaveDark", name="CopacabanaTile")
    # Colorful beach umbrella on coastal edge
    b.add_cylinder(radius=0.08, depth=3.40, location=(6.8, 0.0, 1.70), mat="M_WaveWhite", segments=8, name="UmbrellaPole")
    b.add_cone(radius_bottom=1.85, radius_top=0.10, depth=0.75, location=(6.8, 0.0, 3.55), mat="M_UmbrellaTeal", segments=10, name="BeachUmbrella")
    _add_spline_sockets(b, half_len=8.0, deck_z=0.0)
    return b


def build_br_palm_tree(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_PalmTree", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_PalmTrunk", "cedar_wood", roughness=0.80)
    b.define_material("M_FrondGreen", "brazil_green", roughness=0.55)
    b.define_material("M_Coconut", "coconut_brown", roughness=0.75)

    # Gracefully curved tropical palm trunk
    b.add_tube(
        [(0.0, 0.0, 0.0), (0.25, 0.0, 1.8), (0.72, 0.10, 3.8), (1.15, 0.15, 5.8), (1.35, 0.15, 7.2)],
        [0.42, 0.36, 0.31, 0.26, 0.22], mat="M_PalmTrunk", segments=10, name="PalmTrunk",
    )
    # Hanging coconuts cluster
    for cx, cy in ((-0.26, -0.18), (0.26, -0.14), (0.0, 0.26)):
        b.add_sphere(radius=0.22, location=(1.35 + cx, 0.15 + cy, 6.95), mat="M_Coconut", segments=8, rings=6, name="PalmCoconut")
    # 6 sweeping arched palm fronds!
    for k in range(6):
        ang = k * (math.pi / 3.0)
        dx, dy = math.cos(ang), math.sin(ang)
        pts = [
            (1.35, 0.15, 7.25),
            (1.35 + dx * 1.10, 0.15 + dy * 1.10, 7.75),
            (1.35 + dx * 2.30, 0.15 + dy * 2.30, 7.35),
            (1.35 + dx * 3.20, 0.15 + dy * 3.20, 6.35),
        ]
        b.add_tube(pts, [0.18, 0.24, 0.18, 0.04], mat="M_FrondGreen", segments=6, name=f"PalmFrond_{k}")
    b.add_socket("SOCKET_PropOrigin", (0.0, 0.0, 0.0))
    return b


def build_br_boost_pad(use_standalone: bool) -> KartWorldAssetBuilder:
    b = KartWorldAssetBuilder("SM_Track_BR_BoostPad", category="Tracks", theme="Brazil", use_standalone=use_standalone)
    b.define_material("M_PadBase", "brazil_blue", roughness=0.30)
    b.define_material("M_SambaGreen", "neon_lime", roughness=0.15, emissive=(0.15, 0.95, 0.30), emissive_strength=1.5)
    b.define_material("M_SambaGold", "brazil_yellow", roughness=0.15, emissive=(1.0, 0.88, 0.12), emissive_strength=1.8)

    b.add_box(size=(4.80, 6.20, 0.10), location=(0.0, 0.0, 0.05), mat="M_PadBase", bevel=0.04, name="SambaPadBase")
    b.add_box(size=(4.20, 5.60, 0.12), location=(0.0, 0.0, 0.06), mat="M_SambaGreen", name="SambaPadGlow")
    for cy in (-1.50, 0.0, 1.50):
        for side in (-1.0, 1.0):
            b.add_box(size=(1.45, 0.38, 0.06), location=(side * 0.56, cy, 0.14), rotation_deg=(0.0, 0.0, side * 34.0), mat="M_SambaGold", name="SambaChevron")
    b.add_socket("SOCKET_BoostForward", (0.0, -2.85, 0.15))
    return b


def generate_all_track_pieces(output_dir: str, use_standalone: bool = False) -> List[Dict[str, object]]:
    track_builders: List[Tuple[str, object]] = [
        ("Tracks/Canada", build_ca_mine_trestle),
        ("Tracks/Canada", build_ca_ice_river_bridge),
        ("Tracks/Canada", build_ca_maple_syrup_vat),
        ("Tracks/Canada", build_ca_lumber_saw_hazard),
        ("Tracks/Canada", build_ca_pine_tree),
        ("Tracks/Canada", build_ca_boost_pad),
        ("Tracks/Scotland", build_sc_castle_battlement),
        ("Tracks/Scotland", build_sc_tartan_boost_pad),
        ("Tracks/Scotland", build_sc_loch_bridge),
        ("Tracks/Scotland", build_sc_rolling_boulder),
        ("Tracks/Scotland", build_sc_thistle_banner),
        ("Tracks/Scotland", build_sc_stone_arch),
        ("Tracks/Brazil", build_br_favela_facade),
        ("Tracks/Brazil", build_br_carnival_float),
        ("Tracks/Brazil", build_br_vine_bridge),
        ("Tracks/Brazil", build_br_boardwalk),
        ("Tracks/Brazil", build_br_palm_tree),
        ("Tracks/Brazil", build_br_boost_pad),
    ]
    results = []
    for subdir, fn in track_builders:
        builder = fn(use_standalone=use_standalone)
        meta = builder.export(subdir, output_dir)
        print(f"[{subdir}] Exported {meta['name']} ({meta['backend']}) | LOD0={meta['lods']['LOD0']} tris")
        results.append(meta)
    return results


def main() -> None:
    args = parse_cli_args()
    entries = generate_all_track_pieces(args.output_dir, use_standalone=args.standalone_export)
    write_category_manifest(args.manifest_out, entries)


if __name__ == "__main__":
    main()
