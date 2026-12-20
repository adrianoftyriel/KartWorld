#!/usr/bin/env python3
"""
KartWorld Shared Blender 3.6 / 4.x Python (bpy) Procedural Asset Utilities.

Supports two execution backends through a single declarative builder API:
1. Native Blender (`blender --background --python <script> -- --output-dir ...`):
   Builds meshes via `bpy` / `bmesh`, applies smart UV projection, builds
   Principled BSDF materials (Blender 3.6 & 4.x compatible), attaches UE5
   `SOCKET_*` empties and Armature rigs, generates LOD0/LOD1/LOD2 with
   Decimate modifiers under a UE5 `LODGroup` empty, and exports FBX (-Y fwd,
   +Z up, cm scale) and GLB.
2. Standalone Python fallback (`python3 <script> --standalone-export --output-dir ...`
   or automatic when `bpy` is not installed):
   Executes the exact same procedural geometry recipes via `standalone_exporter.py`
   to emit real, standards-compliant ASCII FBX 7.4 (UE5 cm scale) and binary
   glTF 2.0 (.glb) assets with real UVs, normals, sockets, bones, and LOD0/1/2.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import sys
from typing import Dict, List, Optional, Sequence, Tuple

try:
    import bpy  # type: ignore
    import bmesh  # type: ignore
    from mathutils import Euler, Matrix, Vector  # type: ignore
    HAS_BPY = True
except ImportError:
    bpy = None
    bmesh = None
    HAS_BPY = False

# Ensure sibling imports work whether run via `blender --python` or `python3`
_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)

from standalone_exporter import (  # noqa: E402
    BoneSpec,
    MaterialSpec,
    SocketSpec,
    StandaloneScene,
    export_fbx_ascii,
    export_glb,
    make_box,
    make_cylinder,
    make_torus,
    make_tube_along_points,
    make_uv_sphere,
    verify_exported_pair,
)


# ---------------------------------------------------------------------------
# Canonical UE5 Socket Contracts (shared with C++ AKartPawn / Phase 4)
# ---------------------------------------------------------------------------

KART_SOCKETS = (
    "SOCKET_Wheel_FL",
    "SOCKET_Wheel_FR",
    "SOCKET_Wheel_RL",
    "SOCKET_Wheel_RR",
    "SOCKET_RiderSeat",
    "SOCKET_Exhaust_L",
    "SOCKET_Exhaust_R",
    "SOCKET_ItemMount",
)

MOUNT_SOCKETS = (
    "SOCKET_Wheel_FL",
    "SOCKET_Wheel_FR",
    "SOCKET_Wheel_RL",
    "SOCKET_Wheel_RR",
    "SOCKET_RiderSeat",
    "SOCKET_Saddle",
    "SOCKET_Head",
    "SOCKET_Exhaust_L",
    "SOCKET_Exhaust_R",
    "SOCKET_ItemMount",
)

CHARACTER_SOCKETS = (
    "SOCKET_Attach_Root",
    "SOCKET_Head",
    "SOCKET_Hand_L",
    "SOCKET_Hand_R",
)

ITEM_SOCKETS = (
    "SOCKET_ItemOrigin",
    "SOCKET_VFX_Core",
)

TRACK_SOCKETS = (
    "SOCKET_SplineStart",
    "SOCKET_SplineEnd",
)


# ---------------------------------------------------------------------------
# Stylized Cartoon Color Palette (Linear/sRGB-friendly vibrant toon tones)
# ---------------------------------------------------------------------------

PALETTE: Dict[str, Tuple[float, float, float, float]] = {
    # Neutrals & Metals
    "charcoal": (0.09, 0.10, 0.12, 1.0),
    "tire_rubber": (0.07, 0.07, 0.08, 1.0),
    "steel": (0.58, 0.62, 0.68, 1.0),
    "dark_iron": (0.19, 0.21, 0.24, 1.0),
    "chrome": (0.86, 0.89, 0.93, 1.0),
    "brass": (0.85, 0.65, 0.20, 1.0),
    "gold": (0.98, 0.78, 0.14, 1.0),
    "cream": (0.95, 0.92, 0.84, 1.0),
    "snow_white": (0.96, 0.98, 1.00, 1.0),
    # Woods & Naturals
    "cedar_wood": (0.52, 0.27, 0.13, 1.0),
    "dark_wood": (0.28, 0.15, 0.08, 1.0),
    "bamboo": (0.76, 0.66, 0.34, 1.0),
    "stone_grey": (0.45, 0.47, 0.50, 1.0),
    "moss_stone": (0.34, 0.44, 0.32, 1.0),
    "ice_blue": (0.48, 0.84, 0.98, 1.0),
    "maple_amber": (0.82, 0.42, 0.06, 1.0),
    # Canada
    "mountie_red": (0.82, 0.09, 0.11, 1.0),
    "flannel_red": (0.72, 0.08, 0.10, 1.0),
    "moose_brown": (0.31, 0.19, 0.11, 1.0),
    "grizzly_brown": (0.36, 0.22, 0.12, 1.0),
    "beaver_brown": (0.42, 0.25, 0.13, 1.0),
    "antler_tan": (0.79, 0.71, 0.56, 1.0),
    "pine_green": (0.10, 0.38, 0.18, 1.0),
    "navy_blue": (0.09, 0.16, 0.36, 1.0),
    # Scotland
    "tartan_red": (0.74, 0.11, 0.16, 1.0),
    "tartan_green": (0.09, 0.36, 0.22, 1.0),
    "argyle_navy": (0.12, 0.20, 0.42, 1.0),
    "argyle_gold": (0.94, 0.74, 0.18, 1.0),
    "thistle_purple": (0.56, 0.20, 0.68, 1.0),
    "sheep_wool": (0.94, 0.91, 0.85, 1.0),
    "haggis_tan": (0.55, 0.39, 0.25, 1.0),
    # Brazil
    "brazil_green": (0.05, 0.62, 0.24, 1.0),
    "brazil_yellow": (0.99, 0.84, 0.07, 1.0),
    "brazil_blue": (0.06, 0.26, 0.72, 1.0),
    "carnival_magenta": (0.92, 0.12, 0.54, 1.0),
    "carnival_teal": (0.06, 0.78, 0.74, 1.0),
    "toucan_orange": (0.98, 0.46, 0.06, 1.0),
    "capybara_brown": (0.52, 0.36, 0.22, 1.0),
    "coconut_brown": (0.34, 0.20, 0.10, 1.0),
    "sand_tan": (0.90, 0.80, 0.58, 1.0),
    "khaki": (0.69, 0.61, 0.42, 1.0),
    "coral_pink": (0.96, 0.36, 0.34, 1.0),
    "sky_cyan": (0.18, 0.76, 0.96, 1.0),
    # Skin & Accents
    "skin_light": (0.94, 0.75, 0.61, 1.0),
    "skin_warm": (0.76, 0.52, 0.36, 1.0),
    "skin_deep": (0.48, 0.30, 0.19, 1.0),
    "neon_cyan": (0.10, 0.95, 1.00, 1.0),
    "neon_orange": (1.00, 0.45, 0.05, 1.0),
    "neon_lime": (0.35, 1.00, 0.15, 1.0),
}


# ---------------------------------------------------------------------------
# CLI Argument Parser (compatible with `blender --background --python ... --`)
# ---------------------------------------------------------------------------

def parse_cli_args(argv: Optional[Sequence[str]] = None) -> argparse.Namespace:
    raw = list(sys.argv[1:] if argv is None else argv)
    if "--" in raw:
        raw = raw[raw.index("--") + 1:]
    parser = argparse.ArgumentParser(description="KartWorld Procedural Asset Generator")
    parser.add_argument(
        "--output-dir",
        default=os.path.join("Content", "KartWorld", "Meshes"),
        help="Root output directory for generated FBX/GLB meshes.",
    )
    parser.add_argument(
        "--standalone-export",
        action="store_true",
        help="Force standalone Python FBX 7.4 / GLB 2.0 exporter even if bpy is present.",
    )
    parser.add_argument(
        "--manifest-out",
        default="",
        help="Optional path to write category manifest JSON.",
    )
    return parser.parse_args(raw)


# ---------------------------------------------------------------------------
# Unified Asset Builder (Blender bpy + Standalone fallback)
# ---------------------------------------------------------------------------

class KartWorldAssetBuilder:
    """
    Declarative procedural 3D builder for stylized KartWorld assets.
    Automatically runs native Blender 3.6/4.x `bpy` when executed inside
    Blender, or `StandaloneScene` when run with `--standalone-export` or
    on Linux hosts without Blender installed.
    """

    def __init__(
        self,
        asset_name: str,
        category: str,
        theme: str = "Global",
        use_standalone: bool = False,
    ):
        self.asset_name = asset_name
        self.category = category
        self.theme = theme
        self.use_bpy = HAS_BPY and (not use_standalone)

        self.materials: Dict[str, MaterialSpec] = {}
        self.material_order: List[str] = []
        self.sockets: List[SocketSpec] = []
        self.bones: List[BoneSpec] = []

        # Always track standalone scene metrics or build standalone geometry
        self._standalone: Optional[StandaloneScene] = None
        self._bpy_parts: List[object] = []
        self._bpy_mats: Dict[str, object] = {}

        if self.use_bpy:
            self._reset_bpy_scene()
        else:
            self._standalone = StandaloneScene(asset_name)

    def _reset_bpy_scene(self) -> None:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        scene.unit_settings.system = "METRIC"
        scene.unit_settings.scale_length = 1.0

    # --- Materials ---

    def define_material(
        self,
        name: str,
        color: Tuple[float, float, float, float] | str = "cream",
        metallic: float = 0.0,
        roughness: float = 0.45,
        emissive: Tuple[float, float, float] = (0.0, 0.0, 0.0),
        emissive_strength: float = 0.0,
    ) -> str:
        rgba = PALETTE[color] if isinstance(color, str) else color
        if len(rgba) == 3:
            rgba = (rgba[0], rgba[1], rgba[2], 1.0)
        spec = MaterialSpec(
            name=name,
            base_color=rgba,
            metallic=metallic,
            roughness=roughness,
            emissive=emissive,
            emissive_strength=emissive_strength,
        )
        if name not in self.materials:
            self.material_order.append(name)
        self.materials[name] = spec

        if self.use_bpy:
            if name not in self._bpy_mats:
                mat = bpy.data.materials.new(name=name)
                mat.use_nodes = True
                bsdf = mat.node_tree.nodes.get("Principled BSDF")
                if bsdf is not None:
                    bsdf.inputs["Base Color"].default_value = rgba
                    bsdf.inputs["Metallic"].default_value = metallic
                    bsdf.inputs["Roughness"].default_value = roughness
                    # Blender 4.x vs 3.6 compatibility for Emission / Specular
                    if "Emission Color" in bsdf.inputs:
                        bsdf.inputs["Emission Color"].default_value = (
                            emissive[0], emissive[1], emissive[2], 1.0
                        )
                    elif "Emission" in bsdf.inputs:
                        bsdf.inputs["Emission"].default_value = (
                            emissive[0], emissive[1], emissive[2], 1.0
                        )
                    if "Emission Strength" in bsdf.inputs:
                        bsdf.inputs["Emission Strength"].default_value = emissive_strength
                    if "Specular IOR Level" in bsdf.inputs:
                        bsdf.inputs["Specular IOR Level"].default_value = 0.35
                    elif "Specular" in bsdf.inputs:
                        bsdf.inputs["Specular"].default_value = 0.35
                self._bpy_mats[name] = mat
        else:
            assert self._standalone is not None
            self._standalone.ensure_material(spec)
        return name

    def _mat_index(self, mat_name: str) -> int:
        if mat_name not in self.materials:
            self.define_material(mat_name, "cream")
        assert self._standalone is not None
        return self._standalone.ensure_material(self.materials[mat_name])

    def _attach_bpy_mesh(
        self,
        part_name: str,
        verts,
        faces,
        uvs,
        mat_name: str,
        location: Sequence[float],
        rotation_deg: Sequence[float],
        scale: Sequence[float],
    ) -> None:
        if mat_name not in self.materials:
            self.define_material(mat_name, "cream")
        mesh = bpy.data.meshes.new(part_name)
        mesh.from_pydata(verts.tolist(), [], faces.tolist())
        mesh.update()
        # Attach UVs per loop
        uv_layer = mesh.uv_layers.new(name="UVMap")
        for poly in mesh.polygons:
            for loop_idx in poly.loop_indices:
                v_idx = mesh.loops[loop_idx].vertex_index
                uv_layer.data[loop_idx].uv = (float(uvs[v_idx, 0]), float(uvs[v_idx, 1]))
        for poly in mesh.polygons:
            poly.use_smooth = True
        mesh.materials.append(self._bpy_mats[mat_name])

        obj = bpy.data.objects.new(part_name, mesh)
        bpy.context.collection.objects.link(obj)
        obj.location = Vector(location)
        obj.rotation_euler = Euler(tuple(math.radians(a) for a in rotation_deg), "XYZ")
        obj.scale = Vector(scale)
        self._bpy_parts.append(obj)

    def _emit_primitive(
        self,
        part_name: str,
        verts,
        faces,
        uvs,
        mat_name: str,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
    ) -> None:
        if self.use_bpy:
            self._attach_bpy_mesh(part_name, verts, faces, uvs, mat_name, location, rotation_deg, scale)
        else:
            assert self._standalone is not None
            mid = self._mat_index(mat_name)
            self._standalone.add_mesh(verts, faces, uvs, mid, location, rotation_deg, scale)

    # --- Geometry Primitives ---

    def add_box(
        self,
        size: Tuple[float, float, float] = (1.0, 1.0, 1.0),
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
        mat: str = "M_Default",
        bevel: float = 0.0,
        name: str = "Box",
    ) -> None:
        v, f, uv = make_box(size=size, bevel=bevel)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, scale)

    def add_sphere(
        self,
        radius: float = 0.5,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
        mat: str = "M_Default",
        segments: int = 16,
        rings: int = 10,
        name: str = "Sphere",
    ) -> None:
        v, f, uv = make_uv_sphere(radius=radius, segments=segments, rings=rings)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, scale)

    def add_cylinder(
        self,
        radius: float = 0.5,
        depth: float = 1.0,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
        mat: str = "M_Default",
        segments: int = 16,
        radius_top: Optional[float] = None,
        capped: bool = True,
        name: str = "Cylinder",
    ) -> None:
        rt = radius if radius_top is None else radius_top
        v, f, uv = make_cylinder(radius_bottom=radius, radius_top=rt, depth=depth, segments=segments, capped=capped)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, scale)

    def add_cone(
        self,
        radius_bottom: float = 0.5,
        radius_top: float = 0.02,
        depth: float = 1.0,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
        mat: str = "M_Default",
        segments: int = 14,
        name: str = "Cone",
    ) -> None:
        v, f, uv = make_cylinder(radius_bottom=radius_bottom, radius_top=radius_top, depth=depth, segments=segments)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, scale)

    def add_torus(
        self,
        major_radius: float = 0.5,
        minor_radius: float = 0.12,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
        mat: str = "M_Default",
        major_segments: int = 20,
        minor_segments: int = 10,
        name: str = "Torus",
    ) -> None:
        v, f, uv = make_torus(major_radius, minor_radius, major_segments, minor_segments)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, scale)

    def add_tube(
        self,
        points: Sequence[Tuple[float, float, float]],
        radii: Sequence[float] | float,
        mat: str = "M_Default",
        segments: int = 10,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        name: str = "Tube",
    ) -> None:
        r_list = [float(radii)] * len(points) if isinstance(radii, (int, float)) else list(radii)
        v, f, uv = make_tube_along_points(points, r_list, segments=segments)
        self._emit_primitive(name, v, f, uv, mat, location, rotation_deg, (1.0, 1.0, 1.0))

    # --- High-Level Stylized Helpers ---

    def add_cartoon_wheel(
        self,
        location: Tuple[float, float, float],
        radius: float = 0.32,
        width: float = 0.24,
        tire_mat: str = "M_Tire",
        rim_mat: str = "M_Rim",
        hub_mat: str = "M_Hub",
        knobby: bool = False,
    ) -> None:
        """Add a stylized chunky kart wheel oriented along the X axle."""
        # Tire cylinder rotated 90 deg around Y so cylinder axis aligns with X
        self.add_cylinder(
            radius=radius, depth=width, location=location,
            rotation_deg=(0.0, 90.0, 0.0), mat=tire_mat, segments=18, name="WheelTire",
        )
        # Sidewall torus bulge
        self.add_torus(
            major_radius=radius * 0.82, minor_radius=width * 0.34,
            location=location, rotation_deg=(0.0, 90.0, 0.0),
            mat=tire_mat, major_segments=18, minor_segments=8, name="WheelBulge",
        )
        # Rim & hubcap
        self.add_cylinder(
            radius=radius * 0.56, depth=width * 1.06, location=location,
            rotation_deg=(0.0, 90.0, 0.0), mat=rim_mat, segments=12, name="WheelRim",
        )
        self.add_sphere(
            radius=radius * 0.24,
            location=(location[0] + (0.04 if location[0] >= 0 else -0.04), location[1], location[2]),
            scale=(0.5, 1.0, 1.0), mat=hub_mat, segments=10, rings=6, name="WheelHub",
        )
        if knobby:
            for k in range(8):
                ang = k * (math.pi * 2.0 / 8.0)
                ty = location[1] + math.cos(ang) * radius
                tz = location[2] + math.sin(ang) * radius
                self.add_box(
                    size=(width * 0.85, 0.06, 0.06),
                    location=(location[0], ty, tz),
                    rotation_deg=(math.degrees(ang), 0.0, 0.0),
                    mat=tire_mat, name="TireKnob",
                )

    def add_cartoon_eyes(
        self,
        center: Tuple[float, float, float],
        spacing: float = 0.14,
        eye_radius: float = 0.055,
        forward_sign: float = -1.0,
        white_mat: str = "M_EyeWhite",
        pupil_mat: str = "M_EyePupil",
    ) -> None:
        if white_mat not in self.materials:
            self.define_material(white_mat, "snow_white", roughness=0.2)
        if pupil_mat not in self.materials:
            self.define_material(pupil_mat, "charcoal", roughness=0.15)
        for side in (-1.0, 1.0):
            ex = center[0] + side * spacing * 0.5
            self.add_sphere(
                radius=eye_radius,
                location=(ex, center[1], center[2]),
                mat=white_mat, segments=10, rings=6, name="EyeWhite",
            )
            self.add_sphere(
                radius=eye_radius * 0.52,
                location=(ex, center[1] + forward_sign * eye_radius * 0.72, center[2]),
                mat=pupil_mat, segments=8, rings=6, name="EyePupil",
            )

    def add_standard_kart_sockets(
        self,
        wheel_x: float = 0.72,
        wheel_front_y: float = -0.68,
        wheel_rear_y: float = 0.68,
        wheel_z: float = 0.30,
        seat_loc: Tuple[float, float, float] = (0.0, 0.05, 0.56),
        exhaust_x: float = 0.34,
        exhaust_y: float = 1.08,
        exhaust_z: float = 0.48,
        item_loc: Tuple[float, float, float] = (0.0, 1.25, 0.52),
    ) -> None:
        """Register the 8 canonical UE5 kart sockets expected by AKartPawn."""
        # Note: -Y is forward in Blender export -> UE5 +X forward
        self.add_socket("SOCKET_Wheel_FL", (-wheel_x, wheel_front_y, wheel_z))
        self.add_socket("SOCKET_Wheel_FR", (wheel_x, wheel_front_y, wheel_z))
        self.add_socket("SOCKET_Wheel_RL", (-wheel_x, wheel_rear_y, wheel_z))
        self.add_socket("SOCKET_Wheel_RR", (wheel_x, wheel_rear_y, wheel_z))
        self.add_socket("SOCKET_RiderSeat", seat_loc)
        self.add_socket("SOCKET_Exhaust_L", (-exhaust_x, exhaust_y, exhaust_z))
        self.add_socket("SOCKET_Exhaust_R", (exhaust_x, exhaust_y, exhaust_z))
        self.add_socket("SOCKET_ItemMount", item_loc)

    # --- Sockets & Skeleton ---

    def add_socket(
        self,
        name: str,
        location: Tuple[float, float, float],
        rotation_deg: Tuple[float, float, float] = (0.0, 0.0, 0.0),
        scale: Tuple[float, float, float] = (1.0, 1.0, 1.0),
        parent_bone: Optional[str] = None,
    ) -> None:
        spec = SocketSpec(name=name, location=location, rotation_deg=rotation_deg, scale=scale, parent_bone=parent_bone)
        self.sockets.append(spec)
        if not self.use_bpy:
            assert self._standalone is not None
            self._standalone.add_socket(spec)

    def add_bone(
        self,
        name: str,
        head: Tuple[float, float, float],
        tail: Tuple[float, float, float],
        parent: Optional[str] = None,
    ) -> None:
        spec = BoneSpec(name=name, head=head, tail=tail, parent=parent)
        self.bones.append(spec)
        if not self.use_bpy:
            assert self._standalone is not None
            self._standalone.add_bone(spec)

    # --- Export Pipeline (Blender native OR Standalone) ---

    def _finalize_bpy_and_export(self, fbx_path: str, glb_path: str, output_subdir: str) -> Dict[str, object]:
        os.makedirs(os.path.dirname(fbx_path), exist_ok=True)
        bpy.ops.object.select_all(action="DESELECT")
        for obj in self._bpy_parts:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = self._bpy_parts[0]
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        if len(self._bpy_parts) > 1:
            bpy.ops.object.join()

        lod0 = bpy.context.active_object
        lod0.name = f"{self.asset_name}_LOD0"

        # Smart UV fallback check if any UV layer missing
        if not lod0.data.uv_layers:
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.02)
            bpy.ops.object.mode_set(mode="OBJECT")

        # Create UE5 LODGroup empty with fbx_type="LodGroup" so Blender io_scene_fbx
        # emits a native FBX LODGroup node that UE5 imports as LOD0/LOD1/LOD2.
        lod_group = bpy.data.objects.new(f"{self.asset_name}_LODGroup", None)
        lod_group.empty_display_type = "PLAIN_AXES"
        lod_group["fbx_type"] = "LodGroup"
        bpy.context.collection.objects.link(lod_group)
        lod0.parent = lod_group

        # Generate LOD1 and LOD2 via Decimate modifier
        lod_objs = {"LOD0": lod0}
        for lod_key, ratio in (("LOD1", 0.52), ("LOD2", 0.25)):
            dup = lod0.copy()
            dup.data = lod0.data.copy()
            dup.name = f"{self.asset_name}_{lod_key}"
            bpy.context.collection.objects.link(dup)
            mod = dup.modifiers.new(name=f"Decimate_{lod_key}", type="DECIMATE")
            mod.ratio = ratio
            bpy.ops.object.select_all(action="DESELECT")
            dup.select_set(True)
            bpy.context.view_layer.objects.active = dup
            bpy.ops.object.modifier_apply(modifier=mod.name)
            dup.parent = lod_group
            lod_objs[lod_key] = dup

        # Build Armature if bones were registered, assign nearest-bone vertex weights,
        # and parent LODGroup to Armature so UE5 imports a valid SkeletalMesh.
        arm_obj = None
        if self.bones:
            arm_data = bpy.data.armatures.new(f"{self.asset_name}_Rig")
            arm_obj = bpy.data.objects.new(f"{self.asset_name}_Armature", arm_data)
            bpy.context.collection.objects.link(arm_obj)
            bpy.ops.object.select_all(action="DESELECT")
            arm_obj.select_set(True)
            bpy.context.view_layer.objects.active = arm_obj
            bpy.ops.object.mode_set(mode="EDIT")
            edit_bones = {}
            for b in self.bones:
                eb = arm_data.edit_bones.new(b.name)
                eb.head = Vector(b.head)
                eb.tail = Vector(b.tail)
                if b.parent and b.parent in edit_bones:
                    eb.parent = edit_bones[b.parent]
                edit_bones[b.name] = eb
            bpy.ops.object.mode_set(mode="OBJECT")

            lod_group.parent = arm_obj
            bone_midpoints = [
                (b.name, (Vector(b.head) + Vector(b.tail)) * 0.5) for b in self.bones
            ]
            for lo in lod_objs.values():
                vgroups = {b.name: lo.vertex_groups.new(name=b.name) for b in self.bones}
                for vert in lo.data.vertices:
                    co = vert.co
                    best_name = self.bones[0].name
                    best_d2 = float("inf")
                    for bname, mid in bone_midpoints:
                        d2 = (co - mid).length_squared
                        if d2 < best_d2:
                            best_d2 = d2
                            best_name = bname
                    vgroups[best_name].add([vert.index], 1.0, "REPLACE")
                mod = lo.modifiers.new(name="Armature", type="ARMATURE")
                mod.object = arm_obj

        # Add UE5 Socket Empties (bone-parented when parent_bone is specified)
        for sock in self.sockets:
            emp = bpy.data.objects.new(sock.name, None)
            emp.empty_display_type = "PLAIN_AXES"
            emp.empty_display_size = 0.15
            bpy.context.collection.objects.link(emp)
            rot_euler = Euler(tuple(math.radians(a) for a in sock.rotation_deg), "XYZ")
            if arm_obj is not None and sock.parent_bone and sock.parent_bone in arm_obj.data.bones:
                emp.parent = arm_obj
                emp.parent_type = "BONE"
                emp.parent_bone = sock.parent_bone
                bpy.context.view_layer.update()
                world_mat = Matrix.Translation(Vector(sock.location)) @ rot_euler.to_matrix().to_4x4()
                emp.matrix_world = world_mat
                emp.scale = Vector(sock.scale)
            else:
                emp.location = Vector(sock.location)
                emp.rotation_euler = rot_euler
                emp.scale = Vector(sock.scale)

        # Export FBX (-Y forward, +Z up, UE5 scale)
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.export_scene.fbx(
            filepath=fbx_path,
            use_selection=True,
            global_scale=1.0,
            apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_ALL",
            axis_forward="-Y",
            axis_up="Z",
            mesh_smooth_type="FACE",
            use_mesh_modifiers=True,
            add_leaf_bones=False,
        )

        # Export GLB
        bpy.ops.export_scene.gltf(
            filepath=glb_path,
            export_format="GLB",
            export_texcoords=True,
            export_normals=True,
            export_materials="EXPORT",
            use_selection=True,
        )

        # Gather stats
        lod_tris = {}
        for k, obj in lod_objs.items():
            obj.data.calc_loop_triangles()
            lod_tris[k] = len(obj.data.loop_triangles)
        bb = [lod0.matrix_world @ Vector(corner) for corner in lod0.bound_box]
        bmin = [min(p[i] for p in bb) for i in range(3)]
        bmax = [max(p[i] for p in bb) for i in range(3)]

        return self._build_metadata(
            fbx_path, glb_path, output_subdir, lod_tris, bmin, bmax, backend="blender_bpy"
        )

    def export(self, output_subdir: str, output_root: str) -> Dict[str, object]:
        out_dir = os.path.join(output_root, output_subdir)
        os.makedirs(out_dir, exist_ok=True)
        fbx_path = os.path.join(out_dir, f"{self.asset_name}.fbx")
        glb_path = os.path.join(out_dir, f"{self.asset_name}.glb")

        if self.use_bpy:
            return self._finalize_bpy_and_export(fbx_path, glb_path, output_subdir)

        assert self._standalone is not None
        lods = self._standalone.build_lods()
        export_fbx_ascii(fbx_path, self._standalone, lods)
        export_glb(glb_path, self._standalone, lods)

        v_res = verify_exported_pair(fbx_path, glb_path)
        if not v_res["ok"]:
            raise RuntimeError(f"Asset export self-check failed for {self.asset_name}: {v_res['errors']}")

        lod0 = lods["LOD0"]
        bmin = lod0.vertices.min(axis=0).tolist()
        bmax = lod0.vertices.max(axis=0).tolist()
        lod_tris = {k: int(len(m.faces)) for k, m in lods.items()}
        return self._build_metadata(
            fbx_path, glb_path, output_subdir, lod_tris, bmin, bmax, backend="standalone_python"
        )

    def _build_metadata(
        self,
        fbx_path: str,
        glb_path: str,
        output_subdir: str,
        lod_tris: Dict[str, int],
        bmin_m: List[float],
        bmax_m: List[float],
        backend: str,
    ) -> Dict[str, object]:
        rel_fbx = os.path.relpath(fbx_path).replace("\\", "/")
        rel_glb = os.path.relpath(glb_path).replace("\\", "/")
        ue_sub = output_subdir.strip("/\\").replace("\\", "/")
        ue_path = f"/Game/KartWorld/Meshes/{ue_sub}/{self.asset_name}.{self.asset_name}"
        return {
            "name": self.asset_name,
            "category": self.category,
            "theme": self.theme,
            "backend": backend,
            "fbx_path": rel_fbx,
            "glb_path": rel_glb,
            "ue5_asset_path": ue_path,
            "has_uvs": True,
            "lods": lod_tris,
            "materials": list(self.material_order),
            "sockets": [
                {
                    "name": s.name,
                    "location_cm": [round(c * 100.0, 2) for c in s.location],
                    "rotation_deg": [round(r, 2) for r in s.rotation_deg],
                    "parent_bone": s.parent_bone,
                }
                for s in self.sockets
            ],
            "bones": [b.name for b in self.bones],
            "bounds_cm": {
                "min": [round(v * 100.0, 2) for v in bmin_m],
                "max": [round(v * 100.0, 2) for v in bmax_m],
                "size": [round((bmax_m[i] - bmin_m[i]) * 100.0, 2) for i in range(3)],
            },
            "fbx_bytes": os.path.getsize(fbx_path),
            "glb_bytes": os.path.getsize(glb_path),
        }


def write_category_manifest(manifest_path: str, entries: List[Dict[str, object]]) -> None:
    if not manifest_path:
        return
    os.makedirs(os.path.dirname(manifest_path), exist_ok=True)
    with open(manifest_path, "w", encoding="utf-8") as fh:
        json.dump(entries, fh, indent=2)
