#!/usr/bin/env python3
"""
KartWorld Standalone Procedural 3D Geometry Kernel & FBX 7.4 / GLB 2.0 Exporter.

Provides a pure-Python (stdlib + numpy) 3D mesh builder, UV projector,
spatial vertex-clustering LOD0/LOD1/LOD2 generator, skeletal rig & UE5 socket
hierarchy manager, standards-compliant ASCII FBX 7.4 writer (UE5 cm scale,
+Z up, -Y forward), and Khronos binary glTF 2.0 (.glb) writer.

Used automatically by kartworld_bpy_utils.py when running outside Blender
(e.g., CI / Linux headless hosts without Blender installed) or when
--standalone-export is passed.
"""

from __future__ import annotations

import json
import math
import os
import struct
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np


# ---------------------------------------------------------------------------
# Math helpers
# ---------------------------------------------------------------------------

def _euler_xyz_matrix(rx_deg: float, ry_deg: float, rz_deg: float) -> np.ndarray:
    rx, ry, rz = math.radians(rx_deg), math.radians(ry_deg), math.radians(rz_deg)
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    mx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]], dtype=np.float64)
    my = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]], dtype=np.float64)
    mz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]], dtype=np.float64)
    return mz @ my @ mx


def _euler_to_quat_gltf(rx_deg: float, ry_deg: float, rz_deg: float) -> List[float]:
    """Convert Blender XYZ Euler degrees (Z-up) to glTF quaternion [x, y, z, w] (Y-up)."""
    # Map Blender rotation matrix R_b to glTF basis via P = [[1,0,0],[0,0,1],[0,-1,0]]
    p = np.array([[1.0, 0.0, 0.0], [0.0, 0.0, 1.0], [0.0, -1.0, 0.0]], dtype=np.float64)
    r_b = _euler_xyz_matrix(rx_deg, ry_deg, rz_deg)
    m = p @ r_b @ p.T
    tr = float(m[0, 0] + m[1, 1] + m[2, 2])
    if tr > 0.0:
        s = math.sqrt(tr + 1.0) * 2.0
        w = 0.25 * s
        x = (m[2, 1] - m[1, 2]) / s
        y = (m[0, 2] - m[2, 0]) / s
        z = (m[1, 0] - m[0, 1]) / s
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = math.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2.0
        w = (m[2, 1] - m[1, 2]) / s
        x = 0.25 * s
        y = (m[0, 1] + m[1, 0]) / s
        z = (m[0, 2] + m[2, 0]) / s
    elif m[1, 1] > m[2, 2]:
        s = math.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2.0
        w = (m[0, 2] - m[2, 0]) / s
        x = (m[0, 1] + m[1, 0]) / s
        y = 0.25 * s
        z = (m[1, 2] + m[2, 1]) / s
    else:
        s = math.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2.0
        w = (m[1, 0] - m[0, 1]) / s
        x = (m[0, 2] + m[2, 0]) / s
        y = (m[1, 2] + m[2, 1]) / s
        z = 0.25 * s
    norm = math.sqrt(x * x + y * y + z * z + w * w) or 1.0
    return [float(x / norm), float(y / norm), float(z / norm), float(w / norm)]


def _blender_to_gltf_vec(v: Sequence[float]) -> List[float]:
    return [float(v[0]), float(v[2]), float(-v[1])]


# ---------------------------------------------------------------------------
# Data structures
# ---------------------------------------------------------------------------

@dataclass
class MaterialSpec:
    name: str
    base_color: Tuple[float, float, float, float] = (0.8, 0.8, 0.8, 1.0)
    metallic: float = 0.0
    roughness: float = 0.5
    emissive: Tuple[float, float, float] = (0.0, 0.0, 0.0)
    emissive_strength: float = 0.0


@dataclass
class SocketSpec:
    name: str
    location: Tuple[float, float, float] = (0.0, 0.0, 0.0)
    rotation_deg: Tuple[float, float, float] = (0.0, 0.0, 0.0)
    scale: Tuple[float, float, float] = (1.0, 1.0, 1.0)
    parent_bone: Optional[str] = None


@dataclass
class BoneSpec:
    name: str
    head: Tuple[float, float, float]
    tail: Tuple[float, float, float]
    parent: Optional[str] = None


@dataclass
class MeshData:
    vertices: np.ndarray       # (N, 3) float64 in meters (Blender Z-up)
    faces: np.ndarray          # (F, 3) int32 triangle indices
    uvs: np.ndarray            # (N, 2) float64
    mat_indices: np.ndarray    # (F,) int32 material slot index per triangle
    normals: Optional[np.ndarray] = None  # (N, 3) float64

    def compute_normals(self) -> np.ndarray:
        n_verts = len(self.vertices)
        normals = np.zeros((n_verts, 3), dtype=np.float64)
        if len(self.faces) > 0:
            v0 = self.vertices[self.faces[:, 0]]
            v1 = self.vertices[self.faces[:, 1]]
            v2 = self.vertices[self.faces[:, 2]]
            fn = np.cross(v1 - v0, v2 - v0)
            np.add.at(normals, self.faces[:, 0], fn)
            np.add.at(normals, self.faces[:, 1], fn)
            np.add.at(normals, self.faces[:, 2], fn)
        lens = np.linalg.norm(normals, axis=1, keepdims=True)
        safe = np.where(lens > 1e-10, lens, 1.0)
        normals = normals / safe
        zero_mask = (lens[:, 0] <= 1e-10)
        normals[zero_mask] = np.array([0.0, 0.0, 1.0])
        self.normals = normals
        return normals


# ---------------------------------------------------------------------------
# Procedural Primitive Generators (all UV-mapped in Blender Z-up meters)
# ---------------------------------------------------------------------------

def _transform_verts(
    verts: np.ndarray,
    location: Sequence[float],
    rotation_deg: Sequence[float],
    scale: Sequence[float],
) -> np.ndarray:
    s = np.asarray(scale, dtype=np.float64)
    r = _euler_xyz_matrix(rotation_deg[0], rotation_deg[1], rotation_deg[2])
    t = np.asarray(location, dtype=np.float64)
    return (verts * s) @ r.T + t


def _box_project_uvs(verts: np.ndarray, faces: np.ndarray) -> np.ndarray:
    """Clean tri-planar box projection UV unwrap guaranteeing [0, 1] UVs for every vertex."""
    n = len(verts)
    if n == 0:
        return np.zeros((0, 2), dtype=np.float64)
    # Estimate vertex normals from faces
    vnorm = np.zeros((n, 3), dtype=np.float64)
    if len(faces) > 0:
        v0 = verts[faces[:, 0]]
        v1 = verts[faces[:, 1]]
        v2 = verts[faces[:, 2]]
        fn = np.cross(v1 - v0, v2 - v0)
        np.add.at(vnorm, faces[:, 0], fn)
        np.add.at(vnorm, faces[:, 1], fn)
        np.add.at(vnorm, faces[:, 2], fn)
    abs_n = np.abs(vnorm)
    vmin = verts.min(axis=0)
    vmax = verts.max(axis=0)
    span = np.maximum(vmax - vmin, 1e-4)
    norm_v = (verts - vmin) / span
    uv = np.zeros((n, 2), dtype=np.float64)
    dominant = np.argmax(abs_n, axis=1)
    # X-facing -> (Y, Z), Y-facing -> (X, Z), Z-facing -> (X, Y)
    m0 = dominant == 0
    m1 = dominant == 1
    m2 = dominant == 2
    uv[m0, 0] = norm_v[m0, 1]
    uv[m0, 1] = norm_v[m0, 2]
    uv[m1, 0] = norm_v[m1, 0]
    uv[m1, 1] = norm_v[m1, 2]
    uv[m2, 0] = norm_v[m2, 0]
    uv[m2, 1] = norm_v[m2, 1]
    return np.clip(uv, 0.0, 1.0)


def make_box(
    size: Tuple[float, float, float] = (1.0, 1.0, 1.0),
    bevel: float = 0.0,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Create a box (or chamfered/beveled chunky cartoon box) centered at origin."""
    sx, sy, sz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
    if bevel > 0.0:
        b = min(bevel, min(sx, sy, sz) * 0.4)
        # 3-ring beveled box profile for stylized chunky edges
        z_levels = [-sz, -sz + b, sz - b, sz]
        xy_scales = [
            ((sx - b) / max(sx, 1e-5), (sy - b) / max(sy, 1e-5)),
            (1.0, 1.0),
            (1.0, 1.0),
            ((sx - b) / max(sx, 1e-5), (sy - b) / max(sy, 1e-5)),
        ]
        # 8-point chamfered octagon per ring
        ring_pts = [
            (sx - b, -sy), (sx, -sy + b),
            (sx, sy - b), (sx - b, sy),
            (-sx + b, sy), (-sx, sy - b),
            (-sx, -sy + b), (-sx + b, -sy),
        ]
        verts = []
        for zl, (kx, ky) in zip(z_levels, xy_scales):
            for px, py in ring_pts:
                verts.append([px * kx, py * ky, zl])
        # Bottom and top centers
        bot_c = len(verts)
        verts.append([0.0, 0.0, -sz])
        top_c = len(verts)
        verts.append([0.0, 0.0, sz])
        faces = []
        m = 8
        for r in range(3):
            b0 = r * m
            b1 = (r + 1) * m
            for i in range(m):
                ni = (i + 1) % m
                faces.append([b0 + i, b0 + ni, b1 + ni])
                faces.append([b0 + i, b1 + ni, b1 + i])
        # Bottom cap
        for i in range(m):
            ni = (i + 1) % m
            faces.append([bot_c, ni, i])
        # Top cap
        t0 = 3 * m
        for i in range(m):
            ni = (i + 1) % m
            faces.append([top_c, t0 + i, t0 + ni])
        v_arr = np.array(verts, dtype=np.float64)
        f_arr = np.array(faces, dtype=np.int32)
        uv_arr = _box_project_uvs(v_arr, f_arr)
        return v_arr, f_arr, uv_arr

    # 24-vertex crisp box with clean per-face UVs
    verts = np.array([
        # +Z top
        [-sx, -sy, sz], [sx, -sy, sz], [sx, sy, sz], [-sx, sy, sz],
        # -Z bottom
        [-sx, sy, -sz], [sx, sy, -sz], [sx, -sy, -sz], [-sx, -sy, -sz],
        # +X right
        [sx, -sy, -sz], [sx, sy, -sz], [sx, sy, sz], [sx, -sy, sz],
        # -X left
        [-sx, sy, -sz], [-sx, -sy, -sz], [-sx, -sy, sz], [-sx, sy, sz],
        # +Y back
        [sx, sy, -sz], [-sx, sy, -sz], [-sx, sy, sz], [sx, sy, sz],
        # -Y front
        [-sx, -sy, -sz], [sx, -sy, -sz], [sx, -sy, sz], [-sx, -sy, sz],
    ], dtype=np.float64)
    uvs = np.tile(np.array([[0, 0], [1, 0], [1, 1], [0, 1]], dtype=np.float64), (6, 1))
    faces = []
    for f in range(6):
        o = f * 4
        faces.append([o, o + 1, o + 2])
        faces.append([o, o + 2, o + 3])
    return verts, np.array(faces, dtype=np.int32), uvs


def make_uv_sphere(
    radius: float = 0.5,
    segments: int = 16,
    rings: int = 10,
    squash: Tuple[float, float, float] = (1.0, 1.0, 1.0),
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    verts = []
    uvs = []
    for r in range(rings + 1):
        v = r / rings
        phi = math.pi * v
        sin_p = math.sin(phi)
        cos_p = math.cos(phi)
        for s in range(segments + 1):
            u = s / segments
            theta = 2.0 * math.pi * u
            x = radius * sin_p * math.cos(theta) * squash[0]
            y = radius * sin_p * math.sin(theta) * squash[1]
            z = radius * cos_p * squash[2]
            verts.append([x, y, z])
            uvs.append([u, 1.0 - v])
    faces = []
    stride = segments + 1
    for r in range(rings):
        for s in range(segments):
            a = r * stride + s
            b = a + 1
            c = (r + 1) * stride + s
            d = c + 1
            if r > 0:
                faces.append([a, c, b])
            if r < rings - 1:
                faces.append([b, c, d])
    return (
        np.array(verts, dtype=np.float64),
        np.array(faces, dtype=np.int32),
        np.array(uvs, dtype=np.float64),
    )


def make_cylinder(
    radius_bottom: float = 0.5,
    radius_top: float = 0.5,
    depth: float = 1.0,
    segments: int = 16,
    capped: bool = True,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    hz = depth * 0.5
    verts = []
    uvs = []
    # Side rings
    for ring_idx, (rad, z, v_coord) in enumerate([
        (radius_bottom, -hz, 0.0),
        (radius_top, hz, 1.0),
    ]):
        for s in range(segments + 1):
            u = s / segments
            ang = 2.0 * math.pi * u
            verts.append([rad * math.cos(ang), rad * math.sin(ang), z])
            uvs.append([u, v_coord])
    faces = []
    stride = segments + 1
    for s in range(segments):
        a = s
        b = s + 1
        c = stride + s
        d = stride + s + 1
        if radius_bottom > 1e-6:
            faces.append([a, b, d])
        if radius_top > 1e-6:
            faces.append([a, d, c])
    if capped:
        if radius_bottom > 1e-6:
            bc = len(verts)
            verts.append([0.0, 0.0, -hz])
            uvs.append([0.5, 0.5])
            b_start = len(verts)
            for s in range(segments):
                ang = 2.0 * math.pi * s / segments
                verts.append([radius_bottom * math.cos(ang), radius_bottom * math.sin(ang), -hz])
                uvs.append([0.5 + 0.5 * math.cos(ang), 0.5 + 0.5 * math.sin(ang)])
            for s in range(segments):
                ns = (s + 1) % segments
                faces.append([bc, b_start + ns, b_start + s])
        if radius_top > 1e-6:
            tc = len(verts)
            verts.append([0.0, 0.0, hz])
            uvs.append([0.5, 0.5])
            t_start = len(verts)
            for s in range(segments):
                ang = 2.0 * math.pi * s / segments
                verts.append([radius_top * math.cos(ang), radius_top * math.sin(ang), hz])
                uvs.append([0.5 + 0.5 * math.cos(ang), 0.5 + 0.5 * math.sin(ang)])
            for s in range(segments):
                ns = (s + 1) % segments
                faces.append([tc, t_start + s, t_start + ns])
    return (
        np.array(verts, dtype=np.float64),
        np.array(faces, dtype=np.int32),
        np.array(uvs, dtype=np.float64),
    )


def make_torus(
    major_radius: float = 0.5,
    minor_radius: float = 0.15,
    major_segments: int = 20,
    minor_segments: int = 10,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    verts = []
    uvs = []
    for i in range(major_segments + 1):
        u = i / major_segments
        theta = 2.0 * math.pi * u
        ct, st = math.cos(theta), math.sin(theta)
        for j in range(minor_segments + 1):
            v = j / minor_segments
            phi = 2.0 * math.pi * v
            cp, sp = math.cos(phi), math.sin(phi)
            r = major_radius + minor_radius * cp
            verts.append([r * ct, r * st, minor_radius * sp])
            uvs.append([u, v])
    faces = []
    stride = minor_segments + 1
    for i in range(major_segments):
        for j in range(minor_segments):
            a = i * stride + j
            b = (i + 1) * stride + j
            c = a + 1
            d = b + 1
            faces.append([a, b, d])
            faces.append([a, d, c])
    return (
        np.array(verts, dtype=np.float64),
        np.array(faces, dtype=np.int32),
        np.array(uvs, dtype=np.float64),
    )


def make_tube_along_points(
    points: Sequence[Tuple[float, float, float]],
    radii: Sequence[float],
    segments: int = 10,
    capped: bool = True,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Sweep a circular cross-section along a 3D polyline (for antlers, pipes, vines, handles)."""
    pts = [np.asarray(p, dtype=np.float64) for p in points]
    n_pts = len(pts)
    assert n_pts >= 2
    verts = []
    uvs = []
    prev_n = None
    for idx in range(n_pts):
        if idx == 0:
            tangent = pts[1] - pts[0]
        elif idx == n_pts - 1:
            tangent = pts[-1] - pts[-2]
        else:
            tangent = pts[idx + 1] - pts[idx - 1]
        t_len = np.linalg.norm(tangent)
        tangent = tangent / t_len if t_len > 1e-8 else np.array([0.0, 0.0, 1.0])
        if prev_n is None:
            ref = np.array([0.0, 0.0, 1.0]) if abs(tangent[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
            normal = np.cross(tangent, ref)
        else:
            normal = prev_n - np.dot(prev_n, tangent) * tangent
            if np.linalg.norm(normal) < 1e-6:
                ref = np.array([0.0, 1.0, 0.0]) if abs(tangent[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
                normal = np.cross(tangent, ref)
        normal = normal / (np.linalg.norm(normal) or 1.0)
        binormal = np.cross(tangent, normal)
        prev_n = normal
        rad = float(radii[idx])
        v_coord = idx / max(n_pts - 1, 1)
        for s in range(segments + 1):
            u = s / segments
            ang = 2.0 * math.pi * u
            offset = rad * (math.cos(ang) * normal + math.sin(ang) * binormal)
            verts.append((pts[idx] + offset).tolist())
            uvs.append([u, v_coord])
    faces = []
    stride = segments + 1
    for i in range(n_pts - 1):
        for s in range(segments):
            a = i * stride + s
            b = a + 1
            c = (i + 1) * stride + s
            d = c + 1
            faces.append([a, b, d])
            faces.append([a, d, c])
    if capped:
        c0 = len(verts)
        verts.append(pts[0].tolist())
        uvs.append([0.5, 0.0])
        for s in range(segments):
            faces.append([c0, s + 1, s])
        c1 = len(verts)
        verts.append(pts[-1].tolist())
        uvs.append([0.5, 1.0])
        base = (n_pts - 1) * stride
        for s in range(segments):
            faces.append([c1, base + s, base + s + 1])
    return (
        np.array(verts, dtype=np.float64),
        np.array(faces, dtype=np.int32),
        np.array(uvs, dtype=np.float64),
    )


# ---------------------------------------------------------------------------
# Spatial Vertex-Clustering LOD Decimator
# ---------------------------------------------------------------------------

def decimate_mesh(mesh: MeshData, target_ratio: float, min_triangles: int = 24) -> MeshData:
    """
    Fast deterministic spatial vertex-clustering decimator preserving material
    slots and valid UVs. Guarantees strictly reduced triangle count for LOD1/LOD2.
    """
    n_faces = len(mesh.faces)
    if n_faces <= min_triangles or target_ratio >= 0.99:
        out = MeshData(
            vertices=mesh.vertices.copy(),
            faces=mesh.faces.copy(),
            uvs=mesh.uvs.copy(),
            mat_indices=mesh.mat_indices.copy(),
        )
        out.compute_normals()
        return out

    target_faces = max(min_triangles, int(n_faces * target_ratio))
    vmin = mesh.vertices.min(axis=0)
    vmax = mesh.vertices.max(axis=0)
    diag = float(np.linalg.norm(vmax - vmin))
    if diag < 1e-6:
        diag = 1.0

    # Assign each vertex a primary material so material boundaries stay clean
    vert_mat = np.zeros(len(mesh.vertices), dtype=np.int32)
    if len(mesh.faces) > 0:
        vert_mat[mesh.faces[:, 0]] = mesh.mat_indices
        vert_mat[mesh.faces[:, 1]] = mesh.mat_indices
        vert_mat[mesh.faces[:, 2]] = mesh.mat_indices

    def _cluster(grid_res: float) -> MeshData:
        cell = diag / max(grid_res, 1.5)
        coords = np.floor((mesh.vertices - vmin) / cell).astype(np.int64)
        # Pack (mat, gx, gy, gz) into structured keys
        keys = (
            vert_mat.astype(np.int64) * 1000000000
            + (coords[:, 0] + 1000) * 1000000
            + (coords[:, 1] + 1000) * 1000
            + (coords[:, 2] + 1000)
        )
        uniq_keys, inv = np.unique(keys, return_inverse=True)
        n_new = len(uniq_keys)
        new_verts = np.zeros((n_new, 3), dtype=np.float64)
        new_uvs = np.zeros((n_new, 2), dtype=np.float64)
        counts = np.zeros(n_new, dtype=np.float64)
        np.add.at(new_verts, inv, mesh.vertices)
        np.add.at(new_uvs, inv, mesh.uvs)
        np.add.at(counts, inv, 1.0)
        counts = np.maximum(counts, 1.0)[:, None]
        new_verts /= counts
        new_uvs /= counts

        mapped = inv[mesh.faces].astype(np.int32)
        non_degen = (
            (mapped[:, 0] != mapped[:, 1])
            & (mapped[:, 1] != mapped[:, 2])
            & (mapped[:, 2] != mapped[:, 0])
        )
        new_faces = mapped[non_degen]
        new_mats = mesh.mat_indices[non_degen]

        # Remove unused vertices to keep buffers compact
        if len(new_faces) > 0:
            used, remap = np.unique(new_faces, return_inverse=True)
            new_verts = new_verts[used]
            new_uvs = new_uvs[used]
            new_faces = remap.reshape(-1, 3).astype(np.int32)
        out = MeshData(vertices=new_verts, faces=new_faces, uvs=new_uvs, mat_indices=new_mats)
        out.compute_normals()
        return out

    # Binary search grid resolution for closest triangle count <= 1.05 * target_faces
    lo, hi = 2.0, 96.0
    best = None
    best_err = float("inf")
    for _ in range(9):
        mid = 0.5 * (lo + hi)
        cand = _cluster(mid)
        c_faces = len(cand.faces)
        if c_faces >= min_triangles:
            err = abs(c_faces - target_faces)
            if err < best_err and c_faces < n_faces:
                best = cand
                best_err = err
        if c_faces > target_faces:
            hi = mid
        else:
            lo = mid

    if best is None or len(best.faces) < min_triangles:
        # Fallback: stride subsample faces if clustering collapsed too aggressively
        step = max(2, int(round(1.0 / max(target_ratio, 0.1))))
        keep = np.arange(0, n_faces, step)
        if len(keep) < min_triangles:
            keep = np.linspace(0, n_faces - 1, min(min_triangles, n_faces), dtype=np.int32)
        sub_faces = mesh.faces[keep]
        sub_mats = mesh.mat_indices[keep]
        used, remap = np.unique(sub_faces, return_inverse=True)
        best = MeshData(
            vertices=mesh.vertices[used].copy(),
            faces=remap.reshape(-1, 3).astype(np.int32),
            uvs=mesh.uvs[used].copy(),
            mat_indices=sub_mats.copy(),
        )
        best.compute_normals()
    return best


# ---------------------------------------------------------------------------
# Standalone Scene Container
# ---------------------------------------------------------------------------

class StandaloneScene:
    """Holds all geometry parts, materials, sockets, and bones for one KartWorld asset."""

    def __init__(self, asset_name: str):
        self.asset_name = asset_name
        self.materials: List[MaterialSpec] = []
        self._mat_map: Dict[str, int] = {}
        self._verts_list: List[np.ndarray] = []
        self._faces_list: List[np.ndarray] = []
        self._uvs_list: List[np.ndarray] = []
        self._mats_list: List[np.ndarray] = []
        self._vert_offset: int = 0
        self.sockets: List[SocketSpec] = []
        self.bones: List[BoneSpec] = []

    def ensure_material(self, spec: MaterialSpec) -> int:
        if spec.name in self._mat_map:
            return self._mat_map[spec.name]
        idx = len(self.materials)
        self.materials.append(spec)
        self._mat_map[spec.name] = idx
        return idx

    def add_mesh(
        self,
        verts: np.ndarray,
        faces: np.ndarray,
        uvs: np.ndarray,
        mat_idx: int,
        location: Sequence[float] = (0.0, 0.0, 0.0),
        rotation_deg: Sequence[float] = (0.0, 0.0, 0.0),
        scale: Sequence[float] = (1.0, 1.0, 1.0),
    ) -> None:
        tv = _transform_verts(verts, location, rotation_deg, scale)
        f = faces.astype(np.int32) + self._vert_offset
        # Flip winding if scale has odd number of negative axes
        if (scale[0] * scale[1] * scale[2]) < 0.0:
            f = f[:, [0, 2, 1]]
        m = np.full(len(f), mat_idx, dtype=np.int32)
        self._verts_list.append(tv)
        self._faces_list.append(f)
        self._uvs_list.append(uvs.astype(np.float64))
        self._mats_list.append(m)
        self._vert_offset += len(tv)

    def add_socket(self, sock: SocketSpec) -> None:
        self.sockets.append(sock)

    def add_bone(self, bone: BoneSpec) -> None:
        self.bones.append(bone)

    def build_lods(self) -> Dict[str, MeshData]:
        if not self._verts_list:
            v, f, uv = make_box((0.2, 0.2, 0.2))
            self.add_mesh(v, f, uv, 0)
        if not self.materials:
            self.ensure_material(MaterialSpec("M_Default"))
        lod0 = MeshData(
            vertices=np.vstack(self._verts_list),
            faces=np.vstack(self._faces_list),
            uvs=np.vstack(self._uvs_list),
            mat_indices=np.concatenate(self._mats_list),
        )
        lod0.compute_normals()
        lod1 = decimate_mesh(lod0, target_ratio=0.52, min_triangles=max(24, len(lod0.faces) // 6))
        lod2 = decimate_mesh(lod0, target_ratio=0.25, min_triangles=max(16, len(lod0.faces) // 12))
        return {"LOD0": lod0, "LOD1": lod1, "LOD2": lod2}


# ---------------------------------------------------------------------------
# ASCII FBX 7.4 Exporter (UE5 cm scale, +Z up, -Y forward, LODGroup + Sockets)
# ---------------------------------------------------------------------------

def _fmt_floats(arr: np.ndarray, precision: int = 4) -> str:
    flat = np.round(arr.ravel(), precision)
    return ",".join(f"{x:.{precision}f}".rstrip("0").rstrip(".") or "0" for x in flat)


def _fmt_ints(arr: np.ndarray) -> str:
    return ",".join(str(int(x)) for x in arr.ravel())


def export_fbx_ascii(
    filepath: str,
    scene: StandaloneScene,
    lods: Dict[str, MeshData],
) -> None:
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    next_id = 100000

    def alloc_id() -> int:
        nonlocal next_id
        next_id += 10
        return next_id

    lod_group_attr_id = alloc_id()
    lod_group_model_id = alloc_id()

    mat_ids: List[int] = [alloc_id() for _ in scene.materials]

    lod_entries = []
    for lod_key in ("LOD0", "LOD1", "LOD2"):
        mesh = lods[lod_key]
        lod_entries.append((lod_key, f"{scene.asset_name}_{lod_key}", alloc_id(), alloc_id(), mesh))

    socket_entries = [
        (sock, alloc_id(), alloc_id()) for sock in scene.sockets
    ]

    bone_entries = []
    bone_id_map: Dict[str, int] = {}
    for bone in scene.bones:
        b_attr = alloc_id()
        b_model = alloc_id()
        bone_id_map[bone.name] = b_model
        bone_entries.append((bone, b_attr, b_model))

    n_geoms = len(lod_entries)
    n_models = 1 + len(lod_entries) + len(socket_entries) + len(bone_entries)
    n_node_attrs = 1 + len(socket_entries) + len(bone_entries)
    n_mats = len(mat_ids)

    lines: List[str] = []
    lines.append("; FBX 7.4.0 project file")
    lines.append("; Generated by KartWorld Procedural Asset Pipeline (UE5 cm scale, +Z Up, -Y Forward)")
    lines.append("; ----------------------------------------------------")
    lines.append("")
    lines.append("FBXHeaderExtension:  {")
    lines.append("\tFBXHeaderVersion: 1003")
    lines.append("\tFBXVersion: 7400")
    lines.append('\tCreator: "KartWorld BlenderGen Pipeline 1.0"')
    lines.append("}")
    lines.append("")
    lines.append("GlobalSettings:  {")
    lines.append("\tVersion: 1000")
    lines.append("\tProperties70:  {")
    lines.append('\t\tP: "UpAxis", "int", "Integer", "",2')
    lines.append('\t\tP: "UpAxisSign", "int", "Integer", "",1')
    lines.append('\t\tP: "FrontAxis", "int", "Integer", "",1')
    lines.append('\t\tP: "FrontAxisSign", "int", "Integer", "",-1')
    lines.append('\t\tP: "CoordAxis", "int", "Integer", "",0')
    lines.append('\t\tP: "CoordAxisSign", "int", "Integer", "",1')
    lines.append('\t\tP: "OriginalUpAxis", "int", "Integer", "",2')
    lines.append('\t\tP: "OriginalUpAxisSign", "int", "Integer", "",1')
    lines.append('\t\tP: "UnitScaleFactor", "double", "Number", "",1.0')
    lines.append('\t\tP: "OriginalUnitScaleFactor", "double", "Number", "",1.0')
    lines.append("\t}")
    lines.append("}")
    lines.append("")
    lines.append("Documents:  {")
    lines.append("\tCount: 1")
    lines.append('\tDocument: 1000, "", "Scene" {')
    lines.append("\t\tProperties70:  {")
    lines.append('\t\t\tP: "SourceObject", "object", "", ""')
    lines.append('\t\t\tP: "ActiveAnimStackName", "KString", "", "", ""')
    lines.append("\t\t}")
    lines.append("\t\tRootNode: 0")
    lines.append("\t}")
    lines.append("}")
    lines.append("")
    lines.append("References:  {")
    lines.append("}")
    lines.append("")
    lines.append("Definitions:  {")
    lines.append("\tVersion: 100")
    lines.append(f"\tCount: {1 + n_geoms + n_models + n_node_attrs + n_mats}")
    lines.append('\tObjectType: "GlobalSettings" {')
    lines.append("\t\tCount: 1")
    lines.append("\t}")
    lines.append('\tObjectType: "Geometry" {')
    lines.append(f"\t\tCount: {n_geoms}")
    lines.append("\t}")
    lines.append('\tObjectType: "Model" {')
    lines.append(f"\t\tCount: {n_models}")
    lines.append("\t}")
    lines.append('\tObjectType: "NodeAttribute" {')
    lines.append(f"\t\tCount: {n_node_attrs}")
    lines.append("\t}")
    lines.append('\tObjectType: "Material" {')
    lines.append(f"\t\tCount: {n_mats}")
    lines.append("\t}")
    lines.append("}")
    lines.append("")
    lines.append("Objects:  {")

    # LODGroup NodeAttribute + Model
    lines.append(f'\tNodeAttribute: {lod_group_attr_id}, "NodeAttribute::{scene.asset_name}_LODGroup", "LODGroup" {{')
    lines.append('\t\tTypeFlags: "LODGroup"')
    lines.append("\t\tProperties70:  {")
    lines.append('\t\t\tP: "Thresholds", "Compound", "", ""')
    lines.append("\t\t}")
    lines.append("\t}")
    lines.append(f'\tModel: {lod_group_model_id}, "Model::{scene.asset_name}_LODGroup", "LODGroup" {{')
    lines.append("\t\tVersion: 232")
    lines.append("\t\tProperties70:  {")
    lines.append('\t\t\tP: "Lcl Translation", "Lcl Translation", "", "A",0,0,0')
    lines.append('\t\t\tP: "Lcl Rotation", "Lcl Rotation", "", "A",0,0,0')
    lines.append('\t\t\tP: "Lcl Scaling", "Lcl Scaling", "", "A",1,1,1')
    lines.append("\t\t}")
    lines.append("\t\tShading: T")
    lines.append('\t\tCulling: "CullingOff"')
    lines.append("\t}")

    # Geometry & Model per LOD
    for lod_key, lod_name, geom_id, model_id, mesh in lod_entries:
        verts_cm = mesh.vertices * 100.0  # UE5 native cm
        faces = mesh.faces
        pvi = faces.copy()
        pvi[:, 2] = -(pvi[:, 2] + 1)  # FBX polygon end marker
        normals = mesh.normals if mesh.normals is not None else mesh.compute_normals()
        pv_normals = normals[faces.ravel()]
        uv_indices = faces.ravel()

        lines.append(f'\tGeometry: {geom_id}, "Geometry::{lod_name}", "Mesh" {{')
        lines.append(f"\t\tVertices: *{verts_cm.size} {{")
        lines.append(f"\t\t\ta: {_fmt_floats(verts_cm, 3)}")
        lines.append("\t\t}")
        lines.append(f"\t\tPolygonVertexIndex: *{pvi.size} {{")
        lines.append(f"\t\t\ta: {_fmt_ints(pvi)}")
        lines.append("\t\t}")
        lines.append("\t\tGeometryVersion: 124")
        lines.append("\t\tLayerElementNormal: 0 {")
        lines.append("\t\t\tVersion: 101")
        lines.append('\t\t\tName: ""')
        lines.append('\t\t\tMappingInformationType: "ByPolygonVertex"')
        lines.append('\t\t\tReferenceInformationType: "Direct"')
        lines.append(f"\t\t\tNormals: *{pv_normals.size} {{")
        lines.append(f"\t\t\t\ta: {_fmt_floats(pv_normals, 4)}")
        lines.append("\t\t\t}")
        lines.append("\t\t}")
        lines.append("\t\tLayerElementUV: 0 {")
        lines.append("\t\t\tVersion: 101")
        lines.append('\t\t\tName: "UVMap"')
        lines.append('\t\t\tMappingInformationType: "ByPolygonVertex"')
        lines.append('\t\t\tReferenceInformationType: "IndexToDirect"')
        lines.append(f"\t\t\tUV: *{mesh.uvs.size} {{")
        lines.append(f"\t\t\t\ta: {_fmt_floats(mesh.uvs, 4)}")
        lines.append("\t\t\t}")
        lines.append(f"\t\t\tUVIndex: *{uv_indices.size} {{")
        lines.append(f"\t\t\t\ta: {_fmt_ints(uv_indices)}")
        lines.append("\t\t\t}")
        lines.append("\t\t}")
        lines.append("\t\tLayerElementMaterial: 0 {")
        lines.append("\t\t\tVersion: 101")
        lines.append('\t\t\tName: ""')
        lines.append('\t\t\tMappingInformationType: "ByPolygon"')
        lines.append('\t\t\tReferenceInformationType: "IndexToDirect"')
        lines.append(f"\t\t\tMaterials: *{mesh.mat_indices.size} {{")
        lines.append(f"\t\t\t\ta: {_fmt_ints(mesh.mat_indices)}")
        lines.append("\t\t\t}")
        lines.append("\t\t}")
        lines.append("\t\tLayer: 0 {")
        lines.append("\t\t\tVersion: 100")
        lines.append("\t\t\tLayerElement:  {")
        lines.append('\t\t\t\tType: "LayerElementNormal"')
        lines.append("\t\t\t\tTypedIndex: 0")
        lines.append("\t\t\t}")
        lines.append("\t\t\tLayerElement:  {")
        lines.append('\t\t\t\tType: "LayerElementUV"')
        lines.append("\t\t\t\tTypedIndex: 0")
        lines.append("\t\t\t}")
        lines.append("\t\t\tLayerElement:  {")
        lines.append('\t\t\t\tType: "LayerElementMaterial"')
        lines.append("\t\t\t\tTypedIndex: 0")
        lines.append("\t\t\t}")
        lines.append("\t\t}")
        lines.append("\t}")

        lines.append(f'\tModel: {model_id}, "Model::{lod_name}", "Mesh" {{')
        lines.append("\t\tVersion: 232")
        lines.append("\t\tProperties70:  {")
        lines.append('\t\t\tP: "Lcl Translation", "Lcl Translation", "", "A",0,0,0')
        lines.append('\t\t\tP: "Lcl Rotation", "Lcl Rotation", "", "A",0,0,0')
        lines.append('\t\t\tP: "Lcl Scaling", "Lcl Scaling", "", "A",1,1,1')
        lines.append("\t\t}")
        lines.append("\t\tShading: T")
        lines.append('\t\tCulling: "CullingOff"')
        lines.append("\t}")

    # Skeleton head lookup (used for both bone-local sockets and child bones)
    bone_head_map = {b.name: b.head for b in scene.bones}

    # UE5 Socket Empties (Null models; local to parent bone when parent_bone is set)
    for sock, attr_id, model_id in socket_entries:
        if sock.parent_bone and sock.parent_bone in bone_head_map:
            ph = bone_head_map[sock.parent_bone]
            lx = (sock.location[0] - ph[0]) * 100.0
            ly = (sock.location[1] - ph[1]) * 100.0
            lz = (sock.location[2] - ph[2]) * 100.0
        else:
            lx = sock.location[0] * 100.0
            ly = sock.location[1] * 100.0
            lz = sock.location[2] * 100.0
        rx, ry, rz = sock.rotation_deg
        sx, sy, sz = sock.scale
        lines.append(f'\tNodeAttribute: {attr_id}, "NodeAttribute::{sock.name}", "Null" {{')
        lines.append('\t\tTypeFlags: "Null"')
        lines.append("\t}")
        lines.append(f'\tModel: {model_id}, "Model::{sock.name}", "Null" {{')
        lines.append("\t\tVersion: 232")
        lines.append("\t\tProperties70:  {")
        lines.append(f'\t\t\tP: "Lcl Translation", "Lcl Translation", "", "A",{lx:.3f},{ly:.3f},{lz:.3f}')
        lines.append(f'\t\t\tP: "Lcl Rotation", "Lcl Rotation", "", "A",{rx:.3f},{ry:.3f},{rz:.3f}')
        lines.append(f'\t\t\tP: "Lcl Scaling", "Lcl Scaling", "", "A",{sx:.3f},{sy:.3f},{sz:.3f}')
        lines.append("\t\t}")
        lines.append("\t}")

    # Skeleton Bones (LimbNode hierarchy)
    for bone, attr_id, model_id in bone_entries:
        if bone.parent and bone.parent in bone_head_map:
            ph = bone_head_map[bone.parent]
            rel = (
                (bone.head[0] - ph[0]) * 100.0,
                (bone.head[1] - ph[1]) * 100.0,
                (bone.head[2] - ph[2]) * 100.0,
            )
        else:
            rel = (bone.head[0] * 100.0, bone.head[1] * 100.0, bone.head[2] * 100.0)
        lines.append(f'\tNodeAttribute: {attr_id}, "NodeAttribute::{bone.name}", "LimbNode" {{')
        lines.append('\t\tTypeFlags: "Skeleton"')
        lines.append("\t}")
        lines.append(f'\tModel: {model_id}, "Model::{bone.name}", "LimbNode" {{')
        lines.append("\t\tVersion: 232")
        lines.append("\t\tProperties70:  {")
        lines.append(f'\t\t\tP: "Lcl Translation", "Lcl Translation", "", "A",{rel[0]:.3f},{rel[1]:.3f},{rel[2]:.3f}')
        lines.append('\t\t\tP: "Lcl Rotation", "Lcl Rotation", "", "A",0,0,0')
        lines.append('\t\t\tP: "Lcl Scaling", "Lcl Scaling", "", "A",1,1,1')
        lines.append("\t\t}")
        lines.append("\t}")

    # Materials
    for mat, mid in zip(scene.materials, mat_ids):
        r, g, b, _ = mat.base_color
        er, eg, eb = mat.emissive
        lines.append(f'\tMaterial: {mid}, "Material::{mat.name}", "" {{')
        lines.append("\t\tVersion: 102")
        lines.append('\t\tShadingModel: "phong"')
        lines.append("\t\tMultiLayer: 0")
        lines.append("\t\tProperties70:  {")
        lines.append(f'\t\t\tP: "DiffuseColor", "Color", "", "A",{r:.4f},{g:.4f},{b:.4f}')
        lines.append(f'\t\t\tP: "EmissiveColor", "Color", "", "A",{er:.4f},{eg:.4f},{eb:.4f}')
        lines.append(f'\t\t\tP: "EmissiveFactor", "Number", "", "A",{mat.emissive_strength:.4f}')
        lines.append(f'\t\t\tP: "Roughness", "Number", "", "A",{mat.roughness:.4f}')
        lines.append(f'\t\t\tP: "Metallic", "Number", "", "A",{mat.metallic:.4f}')
        lines.append("\t\t}")
        lines.append("\t}")

    lines.append("}")
    lines.append("")

    # Connections
    lines.append("Connections:  {")
    lines.append(f'\tC: "OO",{lod_group_model_id},0')
    lines.append(f'\tC: "OO",{lod_group_attr_id},{lod_group_model_id}')
    for _, _, geom_id, model_id, _ in lod_entries:
        lines.append(f'\tC: "OO",{model_id},{lod_group_model_id}')
        lines.append(f'\tC: "OO",{geom_id},{model_id}')
        for mid in mat_ids:
            lines.append(f'\tC: "OO",{mid},{model_id}')
    for bone, attr_id, model_id in bone_entries:
        parent_id = bone_id_map.get(bone.parent, 0) if bone.parent else 0
        lines.append(f'\tC: "OO",{model_id},{parent_id}')
        lines.append(f'\tC: "OO",{attr_id},{model_id}')
    for sock, attr_id, model_id in socket_entries:
        parent_id = bone_id_map.get(sock.parent_bone, 0) if sock.parent_bone else 0
        lines.append(f'\tC: "OO",{model_id},{parent_id}')
        lines.append(f'\tC: "OO",{attr_id},{model_id}')
    lines.append("}")
    lines.append("")

    with open(filepath, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines))


# ---------------------------------------------------------------------------
# Binary glTF 2.0 (.glb) Exporter (meters, Y-up, PBR materials, LODs, Sockets)
# ---------------------------------------------------------------------------

def export_glb(
    filepath: str,
    scene: StandaloneScene,
    lods: Dict[str, MeshData],
) -> None:
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    bin_chunks: List[bytes] = []
    bin_offset = 0
    buffer_views: List[dict] = []
    accessors: List[dict] = []

    def append_bytes(data: bytes, target: Optional[int] = None) -> int:
        nonlocal bin_offset
        pad = (4 - (len(data) % 4)) % 4
        padded = data + (b"\x00" * pad)
        bv = {
            "buffer": 0,
            "byteOffset": bin_offset,
            "byteLength": len(data),
        }
        if target is not None:
            bv["target"] = target
        bv_idx = len(buffer_views)
        buffer_views.append(bv)
        bin_chunks.append(padded)
        bin_offset += len(padded)
        return bv_idx

    gltf_materials = []
    for mat in scene.materials:
        m = {
            "name": mat.name,
            "pbrMetallicRoughness": {
                "baseColorFactor": [float(c) for c in mat.base_color],
                "metallicFactor": float(mat.metallic),
                "roughnessFactor": float(mat.roughness),
            },
        }
        if mat.emissive_strength > 0.0 and any(c > 0.0 for c in mat.emissive):
            m["emissiveFactor"] = [
                min(1.0, float(c * mat.emissive_strength)) for c in mat.emissive
            ]
        gltf_materials.append(m)

    gltf_meshes = []
    gltf_nodes = []
    root_children: List[int] = []

    for lod_key in ("LOD0", "LOD1", "LOD2"):
        mesh = lods[lod_key]
        normals = mesh.normals if mesh.normals is not None else mesh.compute_normals()
        # Convert Blender (x, y, z) -> glTF (x, z, -y)
        pos_gltf = np.column_stack([mesh.vertices[:, 0], mesh.vertices[:, 2], -mesh.vertices[:, 1]]).astype(np.float32)
        nrm_gltf = np.column_stack([normals[:, 0], normals[:, 2], -normals[:, 1]]).astype(np.float32)
        nrm_len = np.linalg.norm(nrm_gltf, axis=1, keepdims=True)
        nrm_gltf = np.where(nrm_len > 1e-6, nrm_gltf / np.maximum(nrm_len, 1e-6), np.array([0.0, 1.0, 0.0], dtype=np.float32))
        uv_gltf = np.column_stack([mesh.uvs[:, 0], 1.0 - mesh.uvs[:, 1]]).astype(np.float32)

        pos_bv = append_bytes(pos_gltf.tobytes(), target=34962)
        nrm_bv = append_bytes(nrm_gltf.tobytes(), target=34962)
        uv_bv = append_bytes(uv_gltf.tobytes(), target=34962)

        pos_acc = len(accessors)
        accessors.append({
            "bufferView": pos_bv,
            "componentType": 5126,
            "count": int(len(pos_gltf)),
            "type": "VEC3",
            "min": [float(x) for x in pos_gltf.min(axis=0)],
            "max": [float(x) for x in pos_gltf.max(axis=0)],
        })
        nrm_acc = len(accessors)
        accessors.append({
            "bufferView": nrm_bv,
            "componentType": 5126,
            "count": int(len(nrm_gltf)),
            "type": "VEC3",
        })
        uv_acc = len(accessors)
        accessors.append({
            "bufferView": uv_bv,
            "componentType": 5126,
            "count": int(len(uv_gltf)),
            "type": "VEC2",
        })

        primitives = []
        unique_mats = np.unique(mesh.mat_indices)
        for mat_idx in unique_mats:
            tri_mask = mesh.mat_indices == mat_idx
            tri_idx = mesh.faces[tri_mask].astype(np.uint32).ravel()
            idx_bv = append_bytes(tri_idx.tobytes(), target=34963)
            idx_acc = len(accessors)
            accessors.append({
                "bufferView": idx_bv,
                "componentType": 5125,
                "count": int(len(tri_idx)),
                "type": "SCALAR",
                "min": [int(tri_idx.min())],
                "max": [int(tri_idx.max())],
            })
            primitives.append({
                "attributes": {
                    "POSITION": pos_acc,
                    "NORMAL": nrm_acc,
                    "TEXCOORD_0": uv_acc,
                },
                "indices": idx_acc,
                "material": int(mat_idx),
                "mode": 4,
            })

        mesh_idx = len(gltf_meshes)
        gltf_meshes.append({
            "name": f"{scene.asset_name}_{lod_key}",
            "primitives": primitives,
        })
        node_idx = len(gltf_nodes)
        gltf_nodes.append({
            "name": f"{scene.asset_name}_{lod_key}",
            "mesh": mesh_idx,
            "extras": {"lod_level": int(lod_key[-1])},
        })
        root_children.append(node_idx)

    # Skeleton bone nodes
    bone_node_map: Dict[str, int] = {}
    bone_head_map = {b.name: b.head for b in scene.bones}
    for bone in scene.bones:
        node_idx = len(gltf_nodes)
        bone_node_map[bone.name] = node_idx
        if bone.parent and bone.parent in bone_head_map:
            ph = bone_head_map[bone.parent]
            rel = (bone.head[0] - ph[0], bone.head[1] - ph[1], bone.head[2] - ph[2])
        else:
            rel = bone.head
        gltf_nodes.append({
            "name": bone.name,
            "translation": _blender_to_gltf_vec(rel),
            "extras": {"kartworld_bone": True},
        })
    for bone in scene.bones:
        idx = bone_node_map[bone.name]
        if bone.parent and bone.parent in bone_node_map:
            p_node = gltf_nodes[bone_node_map[bone.parent]]
            p_node.setdefault("children", []).append(idx)
        else:
            root_children.append(idx)

    # Socket nodes (local to parent bone when parent_bone is set)
    for sock in scene.sockets:
        node_idx = len(gltf_nodes)
        if sock.parent_bone and sock.parent_bone in bone_head_map and sock.parent_bone in bone_node_map:
            ph = bone_head_map[sock.parent_bone]
            rel_loc = (
                sock.location[0] - ph[0],
                sock.location[1] - ph[1],
                sock.location[2] - ph[2],
            )
        else:
            rel_loc = sock.location
        s_node: dict = {
            "name": sock.name,
            "translation": _blender_to_gltf_vec(rel_loc),
            "extras": {"kartworld_socket": True},
        }
        if any(abs(r) > 1e-4 for r in sock.rotation_deg):
            s_node["rotation"] = _euler_to_quat_gltf(*sock.rotation_deg)
        if any(abs(s - 1.0) > 1e-4 for s in sock.scale):
            s_node["scale"] = [float(sock.scale[0]), float(sock.scale[2]), float(sock.scale[1])]
        gltf_nodes.append(s_node)
        if sock.parent_bone and sock.parent_bone in bone_node_map:
            gltf_nodes[bone_node_map[sock.parent_bone]].setdefault("children", []).append(node_idx)
        else:
            root_children.append(node_idx)

    root_idx = len(gltf_nodes)
    gltf_nodes.append({
        "name": f"{scene.asset_name}_Root",
        "children": root_children,
        "extras": {
            "asset_name": scene.asset_name,
            "sockets": [s.name for s in scene.sockets],
            "bones": [b.name for b in scene.bones],
            "lods": ["LOD0", "LOD1", "LOD2"],
        },
    })

    bin_blob = b"".join(bin_chunks)
    gltf_doc = {
        "asset": {
            "version": "2.0",
            "generator": "KartWorld Procedural Asset Pipeline 1.0",
        },
        "scene": 0,
        "scenes": [{"name": scene.asset_name, "nodes": [root_idx]}],
        "nodes": gltf_nodes,
        "meshes": gltf_meshes,
        "materials": gltf_materials,
        "accessors": accessors,
        "bufferViews": buffer_views,
        "buffers": [{"byteLength": len(bin_blob)}],
    }

    json_bytes = json.dumps(gltf_doc, separators=(",", ":")).encode("utf-8")
    json_pad = (4 - (len(json_bytes) % 4)) % 4
    json_bytes += b" " * json_pad

    bin_pad = (4 - (len(bin_blob) % 4)) % 4
    bin_blob += b"\x00" * bin_pad

    total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
    with open(filepath, "wb") as fh:
        fh.write(struct.pack("<III", 0x46546C67, 2, total_len))
        fh.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
        fh.write(json_bytes)
        fh.write(struct.pack("<II", len(bin_blob), 0x004E4942))
        fh.write(bin_blob)


# ---------------------------------------------------------------------------
# Self-Verification Helper (FBX + GLB integrity checks)
# ---------------------------------------------------------------------------

def verify_exported_pair(fbx_path: str, glb_path: str) -> Dict[str, object]:
    """Validate an exported FBX 7.4 ASCII file and binary GLB 2.0 file."""
    errors: List[str] = []
    if not os.path.isfile(fbx_path) or os.path.getsize(fbx_path) < 200:
        errors.append(f"FBX missing or too small: {fbx_path}")
    if not os.path.isfile(glb_path) or os.path.getsize(glb_path) < 200:
        errors.append(f"GLB missing or too small: {glb_path}")
    if errors:
        return {"ok": False, "errors": errors}

    # Check FBX text structure
    with open(fbx_path, "r", encoding="utf-8", errors="ignore") as fh:
        fbx_text = fh.read()
    if "FBX 7.4" not in fbx_text[:200] and "Kaydara FBX Binary" not in fbx_text[:64]:
        errors.append("FBX header invalid")
    if fbx_text.startswith("; FBX 7.4"):
        if fbx_text.count("{") != fbx_text.count("}"):
            errors.append("FBX unbalanced braces")
        for req in ("LayerElementUV", "LayerElementNormal", "LOD0", "LOD1", "LOD2"):
            if req not in fbx_text:
                errors.append(f"FBX missing {req}")

    # Check GLB binary header & JSON chunk
    with open(glb_path, "rb") as fh:
        raw = fh.read()
    magic, version, length = struct.unpack("<III", raw[:12])
    if magic != 0x46546C67 or version != 2 or length != len(raw):
        errors.append(f"GLB header mismatch: magic={hex(magic)} ver={version} len={length}/{len(raw)}")
    jlen, jtype = struct.unpack("<II", raw[12:20])
    if jtype != 0x4E4F534A:
        errors.append("GLB chunk 0 is not JSON")
    doc = json.loads(raw[20:20 + jlen].decode("utf-8"))
    if len(doc.get("meshes", [])) < 3:
        errors.append("GLB expected at least 3 LOD meshes")
    has_uv = all(
        "TEXCOORD_0" in p.get("attributes", {})
        for m in doc.get("meshes", [])
        for p in m.get("primitives", [])
    )
    if not has_uv:
        errors.append("GLB primitive missing TEXCOORD_0")

    return {
        "ok": len(errors) == 0,
        "errors": errors,
        "fbx_bytes": os.path.getsize(fbx_path),
        "glb_bytes": os.path.getsize(glb_path),
        "glb_meshes": len(doc.get("meshes", [])),
        "glb_nodes": len(doc.get("nodes", [])),
    }
