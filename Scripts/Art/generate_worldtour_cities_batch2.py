"""Generate the remaining 19 stylized World Tour 3D city landmarks + 4 shared building tiers (Issue #36).

Outputs:
  - <out>/Cities/SM_City_<idx>_<name>.fbx (19 cities; complements #19 Istanbul, #32 Paris, #34 Londra -> 22/22)
  - <out>/Buildings/SM_Building_<tier>_<name>.fbx (4 shared tiers: Ev, Apartman, Site, GokdelenDefault)

Convention (identical to generate_worldtour_cities.py):
  - Meters (1.0 BU = 100 cm in Unreal Engine).
  - Pivot at bottom-center (0, 0, 0), min Z = 0.0.
  - Plinth footprint: 1.52 m (Y) x 0.74 m (X) x 0.12 m (Z), front facing +X.
  - Total height: cities ~1.30 - 1.58 m; shared buildings: 0.55 / 0.85 / 1.12 / 1.48 m.
  - Shared PBR material palette (M_WT_*) for lean UE shader compile & Git LFS footprint.
"""

import argparse
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector


# ---------------------------------------------------------------------------
# Color / Material Palette (shared M_WT_* across all 23 assets)
# ---------------------------------------------------------------------------

def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def hex_to_rgba(h, alpha=1.0):
    h = h.lstrip("#")
    return (
        srgb_to_linear(int(h[0:2], 16) / 255.0),
        srgb_to_linear(int(h[2:4], 16) / 255.0),
        srgb_to_linear(int(h[4:6], 16) / 255.0),
        alpha,
    )


MAT_SPECS = {
    "M_WT_Plinth":       ("#DDD5C7", 0.82, 0.00),
    "M_WT_PlinthTrim":   ("#7A8B99", 0.72, 0.00),
    "M_WT_Sandstone":    ("#D8BE93", 0.80, 0.00),
    "M_WT_CreamStone":   ("#E8DFCF", 0.76, 0.00),
    "M_WT_Terracotta":   ("#C75B3A", 0.68, 0.00),
    "M_WT_Crimson":      ("#B83B32", 0.55, 0.05),
    "M_WT_Gold":         ("#C99E3C", 0.30, 0.82),
    "M_WT_Bronze":       ("#8E6E46", 0.42, 0.65),
    "M_WT_SlateRoof":    ("#3E505B", 0.58, 0.12),
    "M_WT_Teal":         ("#2B7D7D", 0.46, 0.18),
    "M_WT_Water":        ("#3F8EA8", 0.22, 0.05),
    "M_WT_Glass":        ("#6FA6C4", 0.18, 0.35),
    "M_WT_Steel":        ("#9DA9B3", 0.36, 0.72),
    "M_WT_DarkWin":      ("#232B33", 0.25, 0.15),
    "M_WT_Foliage":      ("#487A45", 0.84, 0.00),
    "M_WT_Sakura":       ("#E7A4B6", 0.78, 0.00),
    "M_WT_Rose":         ("#D78B87", 0.74, 0.00),
    "M_WT_Bark":         ("#6B4F37", 0.88, 0.00),
    "M_WT_Snow":         ("#F2F5F8", 0.72, 0.00),
    "M_WT_Marble":       ("#ECE8E0", 0.48, 0.00),
}


def get_mat(name):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    hex_col, rough, metal = MAT_SPECS[name]
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = mat.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    rgba = hex_to_rgba(hex_col)
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = float(rough)
    bsdf.inputs["Metallic"].default_value = float(metal)
    mat.diffuse_color = rgba
    mat.roughness = float(rough)
    mat.metallic = float(metal)
    return mat


# ---------------------------------------------------------------------------
# BMesh Builder Helper
# ---------------------------------------------------------------------------

class MeshBuilder:
    def __init__(self, col):
        self.col = col
        self.bms = {}

    def bm(self, mat_name):
        if mat_name not in self.bms:
            self.bms[mat_name] = bmesh.new()
        return self.bms[mat_name]

    def box(self, mat, center, size, rot_z=0.0, rot_y=0.0, rot_x=0.0):
        sx, sy, sz = size
        m = Matrix.Translation(Vector(center))
        if rot_z:
            m = m @ Matrix.Rotation(rot_z, 4, "Z")
        if rot_y:
            m = m @ Matrix.Rotation(rot_y, 4, "Y")
        if rot_x:
            m = m @ Matrix.Rotation(rot_x, 4, "X")
        m = m @ Matrix.Diagonal((sx, sy, sz, 1.0))
        bmesh.ops.create_cube(self.bm(mat), size=1.0, matrix=m)

    def cyl(self, mat, center, r_bot, r_top, height, segs=16, rot_z=0.0, rot_y=0.0, rot_x=0.0):
        m = Matrix.Translation(Vector(center))
        if rot_z:
            m = m @ Matrix.Rotation(rot_z, 4, "Z")
        if rot_y:
            m = m @ Matrix.Rotation(rot_y, 4, "Y")
        if rot_x:
            m = m @ Matrix.Rotation(rot_x, 4, "X")
        bmesh.ops.create_cone(
            self.bm(mat), cap_ends=True, cap_tris=False, segments=segs,
            radius1=r_bot, radius2=r_top, depth=height, matrix=m,
        )

    def sphere(self, mat, center, radius, u=10, v=8, scale=(1.0, 1.0, 1.0)):
        m = Matrix.Translation(Vector(center)) @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1.0))
        bmesh.ops.create_uvsphere(self.bm(mat), u_segments=u, v_segments=v, radius=radius, matrix=m)

    def beam(self, mat, p0, p1, ta, tb=None):
        if tb is None:
            tb = ta
        v0, v1 = Vector(p0), Vector(p1)
        d = v1 - v0
        ln = d.length
        if ln < 1e-6:
            return
        z = d.normalized()
        up = Vector((0, 0, 1)) if abs(z.z) < 0.92 else Vector((1, 0, 0))
        x = up.cross(z).normalized()
        y = z.cross(x).normalized()
        rot = Matrix(((x.x, y.x, z.x, 0), (x.y, y.y, z.y, 0), (x.z, y.z, z.z, 0), (0, 0, 0, 1)))
        m = Matrix.Translation((v0 + v1) * 0.5) @ rot @ Matrix.Diagonal((ta, tb, ln, 1.0))
        bmesh.ops.create_cube(self.bm(mat), size=1.0, matrix=m)

    def pyramid(self, mat, center_xy, base_z, base_x, base_y, height, rot_z=0.0):
        cx, cy = center_xy
        hx, hy = base_x * 0.5, base_y * 0.5
        pts = [
            Vector((-hx, -hy, 0)), Vector((hx, -hy, 0)),
            Vector((hx, hy, 0)), Vector((-hx, hy, 0)),
            Vector((0, 0, height)),
        ]
        rm = Matrix.Rotation(rot_z, 3, "Z") if rot_z else Matrix.Identity(3)
        bm = self.bm(mat)
        vs = [bm.verts.new(Vector((cx, cy, base_z)) + (rm @ p)) for p in pts]
        bm.faces.new((vs[3], vs[2], vs[1], vs[0]))
        bm.faces.new((vs[0], vs[1], vs[4]))
        bm.faces.new((vs[1], vs[2], vs[4]))
        bm.faces.new((vs[2], vs[3], vs[4]))
        bm.faces.new((vs[3], vs[0], vs[4]))

    def gable_roof(self, mat, center, wx, ly, h, ridge_y=True):
        cx, cy, cz = center
        hx, hy, hz = wx * 0.5, ly * 0.5, h * 0.5
        if ridge_y:
            pts = [
                (-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
                (0, -hy, hz), (0, hy, hz),
            ]
            faces = [(3, 2, 1, 0), (0, 1, 4), (2, 3, 5), (0, 4, 5, 3), (1, 2, 5, 4)]
        else:
            pts = [
                (-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
                (-hx, 0, hz), (hx, 0, hz),
            ]
            faces = [(3, 2, 1, 0), (0, 3, 4), (1, 5, 2), (0, 4, 5, 1), (3, 2, 5, 4)]
        bm = self.bm(mat)
        vs = [bm.verts.new((cx + p[0], cy + p[1], cz + p[2])) for p in pts]
        for f in faces:
            bm.faces.new([vs[i] for i in f])

    def plinth(self, trim_mat="M_WT_PlinthTrim", sx=0.74, sy=1.52, h=0.12):
        # Chamfered two-tier ceramic base matching Issue #36 v1 cities
        self.box(trim_mat, (0, 0, 0.025), (sx, sy, 0.05))
        self.box("M_WT_Plinth", (0, 0, 0.085), (sx - 0.03, sy - 0.03, h - 0.05))

    def tree(self, x, y, base_z=0.12, h=0.18, r=0.075, crown_mat="M_WT_Foliage"):
        self.cyl("M_WT_Bark", (x, y, base_z + h * 0.28), 0.016, 0.012, h * 0.56, segs=6)
        self.sphere(crown_mat, (x, y, base_z + h * 0.72), r, u=8, v=6, scale=(1.0, 1.0, 1.08))

    def cypress(self, x, y, base_z=0.12, h=0.30, r=0.048):
        self.cyl("M_WT_Bark", (x, y, base_z + 0.03), 0.012, 0.010, 0.06, segs=6)
        self.cyl("M_WT_Foliage", (x, y, base_z + 0.06 + h * 0.45), r, 0.008, h * 0.9, segs=8)

    def palm(self, x, y, base_z=0.12, h=0.28):
        self.cyl("M_WT_Bark", (x, y, base_z + h * 0.45), 0.018, 0.010, h * 0.9, segs=6, rot_x=0.08)
        top = (x, y - 0.012, base_z + h * 0.90)
        for k in range(5):
            ang = k * (2.0 * math.pi / 5.0)
            tip = (top[0] + math.cos(ang) * 0.11, top[1] + math.sin(ang) * 0.11, top[2] - 0.045)
            self.beam("M_WT_Foliage", top, tip, 0.026, 0.012)

    def window_grid(self, cx, cy, z0, z1, ny, nz, x_face, sy=0.055, sz=0.065, span_y=0.22):
        for iy in range(ny):
            fy = -0.5 + (iy + 0.5) / ny
            wy = cy + fy * span_y
            for iz in range(nz):
                fz = (iz + 0.5) / nz
                wz = z0 + fz * (z1 - z0)
                self.box("M_WT_DarkWin", (x_face, wy, wz), (0.014, sy, sz))

    def finish(self, name):
        objs = []
        for mat_name, bm in self.bms.items():
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            mesh = bpy.data.meshes.new(f"{name}_{mat_name}")
            bm.to_mesh(mesh)
            bm.free()
            obj = bpy.data.objects.new(f"{name}_{mat_name}", mesh)
            obj.data.materials.append(get_mat(mat_name))
            self.col.objects.link(obj)
            objs.append(obj)
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.join()
        joined = bpy.context.view_layer.objects.active
        joined.name = name
        joined.data.name = name
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
        min_z = min(v.co.z for v in joined.data.vertices)
        for v in joined.data.vertices:
            v.co.z -= min_z
        joined.data.update()
        deps = bpy.context.evaluated_depsgraph_get()
        ev = joined.evaluated_get(deps)
        me = ev.to_mesh()
        me.calc_loop_triangles()
        xs = [v.co.x for v in joined.data.vertices]
        ys = [v.co.y for v in joined.data.vertices]
        zs = [v.co.z for v in joined.data.vertices]
        tris = len(me.loop_triangles)
        verts = len(me.vertices)
        ev.to_mesh_clear()
        print(
            f"[EXPORT_STATS] {name}: verts={verts} tris={tris} "
            f"dims_cm=({(max(xs)-min(xs))*100:.1f}, {(max(ys)-min(ys))*100:.1f}, {(max(zs)-min(zs))*100:.1f})"
        )
        return joined


# ---------------------------------------------------------------------------
# 19 Remaining World Tour Cities
# ---------------------------------------------------------------------------

def build_kahire(mb):
    mb.plinth("M_WT_Sandstone")
    mb.pyramid("M_WT_Sandstone", (-0.04, -0.22), 0.12, 0.56, 0.56, 0.62)
    mb.pyramid("M_WT_Gold", (-0.04, -0.22), 0.63, 0.12, 0.12, 0.12)
    mb.pyramid("M_WT_CreamStone", (0.04, 0.34), 0.12, 0.42, 0.42, 0.46)
    mb.pyramid("M_WT_Gold", (0.04, 0.34), 0.50, 0.08, 0.08, 0.085)
    # Sphinx
    mb.box("M_WT_Sandstone", (0.16, 0.02, 0.18), (0.20, 0.11, 0.10))
    mb.box("M_WT_Sandstone", (0.26, 0.02, 0.14), (0.10, 0.09, 0.05))
    mb.sphere("M_WT_CreamStone", (0.20, 0.02, 0.27), 0.055, scale=(1.0, 1.0, 1.15))
    mb.box("M_WT_Gold", (0.19, 0.02, 0.27), (0.05, 0.12, 0.08))
    mb.palm(0.20, -0.58, 0.12, 0.28)
    mb.palm(-0.20, 0.58, 0.12, 0.25)


def build_kazablanka(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.24, 0.0, 0.122), (0.22, 1.44, 0.015))
    # Hassan II Mosque hall + oceanfront arches
    mb.box("M_WT_Marble", (-0.04, 0.14, 0.28), (0.42, 0.80, 0.32))
    mb.gable_roof("M_WT_Teal", (-0.04, 0.14, 0.49), 0.46, 0.84, 0.11)
    mb.box("M_WT_Teal", (-0.04, 0.14, 0.45), (0.44, 0.82, 0.03))
    for iy in range(5):
        y = -0.18 + iy * 0.16
        mb.box("M_WT_DarkWin", (0.175, y, 0.24), (0.016, 0.08, 0.15))
        mb.box("M_WT_Gold", (0.175, y, 0.33), (0.018, 0.09, 0.02))
    # Tall square Moroccan minaret
    mb.box("M_WT_CreamStone", (-0.06, -0.44, 0.62), (0.22, 0.22, 1.00))
    mb.box("M_WT_Teal", (-0.06, -0.44, 0.96), (0.24, 0.24, 0.07))
    mb.box("M_WT_Teal", (-0.06, -0.44, 1.08), (0.24, 0.24, 0.05))
    mb.box("M_WT_CreamStone", (-0.06, -0.44, 1.18), (0.13, 0.13, 0.16))
    mb.sphere("M_WT_Teal", (-0.06, -0.44, 1.29), 0.068)
    mb.cyl("M_WT_Gold", (-0.06, -0.44, 1.38), 0.008, 0.003, 0.12, segs=6)
    mb.window_grid(-0.06, -0.44, 0.42, 0.88, 1, 3, 0.055, sy=0.06, sz=0.09, span_y=0.06)
    mb.palm(0.18, 0.56, 0.12, 0.26)


def build_buenos_aires(mb):
    mb.plinth("M_WT_PlinthTrim")
    # Casa Rosada wing
    mb.box("M_WT_Rose", (-0.06, -0.34, 0.28), (0.40, 0.58, 0.32))
    mb.box("M_WT_CreamStone", (-0.06, -0.34, 0.45), (0.43, 0.61, 0.035))
    mb.box("M_WT_Rose", (-0.06, -0.34, 0.52), (0.20, 0.24, 0.12))
    mb.gable_roof("M_WT_SlateRoof", (-0.06, -0.34, 0.61), 0.22, 0.26, 0.06)
    mb.window_grid(-0.06, -0.34, 0.19, 0.41, 4, 2, 0.145, sy=0.06, sz=0.08, span_y=0.44)
    # Obelisco de Buenos Aires
    mb.cyl("M_WT_Marble", (0.04, 0.26, 0.66), 0.115, 0.068, 1.08, segs=4, rot_z=math.pi / 4)
    mb.pyramid("M_WT_Marble", (0.04, 0.26), 1.20, 0.096, 0.096, 0.14, rot_z=math.pi / 4)
    mb.box("M_WT_DarkWin", (0.04 + 0.08, 0.26, 0.22), (0.02, 0.045, 0.09))
    mb.tree(0.20, 0.56, 0.12, 0.24, 0.09, "M_WT_Sakura")
    mb.tree(-0.20, 0.54, 0.12, 0.22, 0.08, "M_WT_Foliage")
    mb.tree(0.20, -0.02, 0.12, 0.20, 0.075, "M_WT_Sakura")


def build_rio(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.23, 0.0, 0.122), (0.24, 1.44, 0.015))
    # Corcovado green mountain peak
    mb.cyl("M_WT_Foliage", (-0.06, -0.22, 0.46), 0.34, 0.13, 0.68, segs=9)
    mb.cyl("M_WT_Sandstone", (-0.06, -0.22, 0.56), 0.28, 0.11, 0.52, segs=7)
    mb.cyl("M_WT_CreamStone", (-0.06, -0.22, 0.86), 0.095, 0.090, 0.14, segs=8)
    # Christ the Redeemer statue
    mb.box("M_WT_Marble", (-0.06, -0.22, 1.07), (0.055, 0.075, 0.28))
    mb.box("M_WT_Marble", (-0.06, -0.22, 1.16), (0.040, 0.36, 0.042))
    mb.sphere("M_WT_Marble", (-0.06, -0.22, 1.24), 0.036)
    # Sugarloaf peak
    mb.cyl("M_WT_Sandstone", (-0.04, 0.44, 0.36), 0.24, 0.11, 0.48, segs=10)
    mb.sphere("M_WT_Sandstone", (-0.04, 0.44, 0.60), 0.11, scale=(1.0, 1.0, 1.1))
    mb.palm(0.18, 0.12, 0.12, 0.24)
    mb.palm(0.16, -0.58, 0.12, 0.22)


def build_santiago(mb):
    mb.plinth("M_WT_PlinthTrim")
    # Andean snowy peaks backdrop
    mb.pyramid("M_WT_SlateRoof", (-0.16, -0.44), 0.12, 0.36, 0.52, 0.72)
    mb.pyramid("M_WT_Snow", (-0.16, -0.44), 0.56, 0.18, 0.24, 0.28)
    mb.pyramid("M_WT_SlateRoof", (-0.18, 0.46), 0.12, 0.34, 0.46, 0.60)
    mb.pyramid("M_WT_Snow", (-0.18, 0.46), 0.48, 0.16, 0.21, 0.24)
    # Gran Torre Costanera tapered glass skyscraper
    mb.cyl("M_WT_Glass", (0.04, -0.02, 0.74), 0.21, 0.12, 1.24, segs=8)
    for k in range(4):
        ang = k * (math.pi / 2) + math.pi / 4
        mb.beam("M_WT_Steel",
                (0.04 + math.cos(ang) * 0.20, -0.02 + math.sin(ang) * 0.20, 0.12),
                (0.04 + math.cos(ang) * 0.125, -0.02 + math.sin(ang) * 0.125, 1.36),
                0.022, 0.022)
    mb.cyl("M_WT_Steel", (0.04, -0.02, 1.38), 0.12, 0.11, 0.04, segs=8)
    mb.cyl("M_WT_Steel", (0.04, -0.02, 1.44), 0.015, 0.005, 0.10, segs=6)
    mb.tree(0.20, 0.38, 0.12, 0.22, 0.08)
    mb.tree(0.20, -0.38, 0.12, 0.20, 0.075)


def build_bangkok(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.24, 0.0, 0.122), (0.20, 1.44, 0.015))
    # Wat Arun central prang
    mb.box("M_WT_Marble", (-0.04, -0.14, 0.22), (0.44, 0.46, 0.20))
    mb.box("M_WT_Gold", (-0.04, -0.14, 0.33), (0.38, 0.40, 0.04))
    tiers = [(0.17, 0.13, 0.26, 0.35), (0.13, 0.095, 0.22, 0.61), (0.095, 0.06, 0.20, 0.83), (0.06, 0.025, 0.18, 1.03)]
    for rb, rt, h, z0 in tiers:
        mb.cyl("M_WT_CreamStone", (-0.04, -0.14, z0 + h * 0.5), rb, rt, h, segs=8)
        mb.cyl("M_WT_Gold", (-0.04, -0.14, z0 + 0.02), rb + 0.015, rb + 0.008, 0.035, segs=8)
    mb.cyl("M_WT_Gold", (-0.04, -0.14, 1.29), 0.018, 0.004, 0.18, segs=8)
    # 4 corner mini prangs
    for dx, dy in [(-0.17, -0.18), (-0.17, 0.18), (0.17, -0.18), (0.17, 0.18)]:
        mb.cyl("M_WT_Terracotta", (-0.04 + dx, -0.14 + dy, 0.42), 0.055, 0.022, 0.22, segs=6)
    # Golden Chedi beside it
    mb.cyl("M_WT_Gold", (-0.02, 0.44, 0.20), 0.19, 0.16, 0.16, segs=12)
    mb.cyl("M_WT_Gold", (-0.02, 0.44, 0.50), 0.13, 0.015, 0.46, segs=12)
    mb.cyl("M_WT_Crimson", (-0.02, 0.44, 0.78), 0.016, 0.005, 0.12, segs=8)
    mb.palm(0.18, -0.58, 0.12, 0.25)


def build_mumbai(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.25, 0.0, 0.122), (0.18, 1.44, 0.015))
    # Gateway of India (honey basalt triple arch)
    mb.box("M_WT_Sandstone", (0.04, -0.40, 0.34), (0.26, 0.44, 0.44))
    mb.box("M_WT_DarkWin", (0.04, -0.40, 0.25), (0.28, 0.16, 0.26))
    mb.box("M_WT_Sandstone", (0.04, -0.40, 0.59), (0.28, 0.46, 0.06))
    for dy in (-0.18, 0.18):
        mb.cyl("M_WT_Sandstone", (0.04, -0.40 + dy, 0.68), 0.048, 0.045, 0.12, segs=8)
        mb.sphere("M_WT_Gold", (0.04, -0.40 + dy, 0.76), 0.046)
    # Taj Mahal Palace Hotel + red dome
    mb.box("M_WT_CreamStone", (-0.06, 0.26, 0.38), (0.38, 0.74, 0.52))
    mb.box("M_WT_Crimson", (-0.06, 0.26, 0.66), (0.40, 0.76, 0.05))
    mb.cyl("M_WT_CreamStone", (-0.06, 0.26, 0.76), 0.14, 0.14, 0.16, segs=12)
    mb.sphere("M_WT_Crimson", (-0.06, 0.26, 0.88), 0.155, scale=(1.0, 1.0, 1.15))
    mb.cyl("M_WT_Gold", (-0.06, 0.26, 1.11), 0.012, 0.004, 0.14, segs=6)
    for dy in (-0.31, 0.31):
        mb.cyl("M_WT_CreamStone", (0.10, 0.26 + dy, 0.48), 0.055, 0.050, 0.68, segs=8)
        mb.sphere("M_WT_Crimson", (0.10, 0.26 + dy, 0.84), 0.060)
    mb.window_grid(-0.06, 0.26, 0.20, 0.58, 5, 3, 0.135, sy=0.05, sz=0.06, span_y=0.52)


def build_seul(mb):
    mb.plinth("M_WT_PlinthTrim")
    # Gyeongbokgung curved-eave hanok gate
    mb.box("M_WT_Marble", (0.04, 0.32, 0.20), (0.38, 0.58, 0.16))
    mb.box("M_WT_Crimson", (0.04, 0.32, 0.34), (0.30, 0.48, 0.14))
    mb.gable_roof("M_WT_SlateRoof", (0.04, 0.32, 0.46), 0.44, 0.64, 0.10)
    mb.gable_roof("M_WT_SlateRoof", (0.04, 0.32, 0.56), 0.32, 0.46, 0.09)
    mb.box("M_WT_Gold", (0.04, 0.32, 0.61), (0.03, 0.36, 0.025))
    # Namsan green hill + N Seoul Tower
    mb.cyl("M_WT_Foliage", (-0.04, -0.34, 0.24), 0.32, 0.18, 0.24, segs=10)
    mb.cyl("M_WT_Marble", (-0.04, -0.34, 0.66), 0.052, 0.038, 0.64, segs=12)
    mb.cyl("M_WT_Glass", (-0.04, -0.34, 1.00), 0.115, 0.130, 0.09, segs=14)
    mb.cyl("M_WT_Crimson", (-0.04, -0.34, 1.06), 0.132, 0.110, 0.04, segs=14)
    mb.cyl("M_WT_Marble", (-0.04, -0.34, 1.15), 0.045, 0.020, 0.14, segs=10)
    mb.cyl("M_WT_Crimson", (-0.04, -0.34, 1.32), 0.012, 0.004, 0.24, segs=8)
    mb.tree(0.20, -0.58, 0.12, 0.22, 0.085, "M_WT_Sakura")
    mb.tree(-0.20, 0.02, 0.12, 0.20, 0.075, "M_WT_Sakura")


def build_atina(mb):
    mb.plinth("M_WT_Sandstone")
    # Terraced Acropolis rock
    mb.cyl("M_WT_Sandstone", (-0.02, 0.0, 0.22), 0.40, 0.32, 0.20, segs=9, rot_z=0.3)
    mb.box("M_WT_Sandstone", (0.0, 0.0, 0.28), (0.56, 1.24, 0.16))
    # Parthenon stepped stylobate
    mb.box("M_WT_Marble", (0.0, 0.0, 0.39), (0.48, 1.02, 0.06))
    mb.box("M_WT_Marble", (0.0, 0.0, 0.44), (0.44, 0.96, 0.04))
    # Inner cella
    mb.box("M_WT_CreamStone", (0.0, 0.0, 0.62), (0.24, 0.68, 0.32))
    # Doric colonnade (8 along Y, 4 along X)
    for iy in range(8):
        y = -0.44 + iy * (0.88 / 7.0)
        for x in (-0.19, 0.19):
            mb.cyl("M_WT_Marble", (x, y, 0.63), 0.028, 0.022, 0.34, segs=8)
    for ix in range(1, 3):
        x = -0.19 + ix * (0.38 / 3.0)
        for y in (-0.44, 0.44):
            mb.cyl("M_WT_Marble", (x, y, 0.63), 0.028, 0.022, 0.34, segs=8)
    # Entablature + pediment roof
    mb.box("M_WT_Marble", (0.0, 0.0, 0.83), (0.45, 0.98, 0.075))
    mb.gable_roof("M_WT_Terracotta", (0.0, 0.0, 0.93), 0.46, 0.98, 0.14)
    mb.cypress(0.22, -0.58, 0.12, 0.32)
    mb.cypress(-0.22, 0.58, 0.12, 0.28)
    mb.cypress(0.22, 0.56, 0.12, 0.26)


def build_roma(mb):
    mb.plinth("M_WT_Sandstone")
    # Colosseum curved multi-tier elliptical amphitheater
    segs = 20
    rx, ry = 0.29, 0.50
    for k in range(segs):
        a0 = k * (2.0 * math.pi / segs)
        ang = a0
        cx, cy = math.cos(ang) * rx, math.sin(ang) * ry
        # Outer wall slightly higher on back side (classic broken silhouette)
        tiers = 3 if math.sin(ang) < 0.35 else 2
        if k in (4, 5):
            tiers = 3
        for t in range(tiers):
            z = 0.20 + t * 0.18
            mb.box("M_WT_CreamStone", (cx, cy, z), (0.085, 0.145, 0.165), rot_z=math.atan2(cy / (ry * ry), cx / (rx * rx)))
            # Dark arch opening
            if t < 2:
                mb.box("M_WT_DarkWin", (cx * 1.04, cy * 1.04, z - 0.01), (0.025, 0.072, 0.095),
                       rot_z=math.atan2(cy / (ry * ry), cx / (rx * rx)))
    # Inner arena floor
    mb.cyl("M_WT_Sandstone", (0, 0, 0.16), 0.23, 0.23, 0.08, segs=18)
    mb.cypress(0.24, -0.58, 0.12, 0.34)
    mb.cypress(-0.22, -0.58, 0.12, 0.30)
    mb.cypress(0.24, 0.58, 0.12, 0.32)


def build_sidney(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.0, 0.0, 0.125), (0.68, 1.44, 0.02))
    # Harbour Bridge arch in background (-X)
    mb.cyl("M_WT_Steel", (-0.18, -0.44, 0.26), 0.07, 0.06, 0.28, segs=6)
    mb.cyl("M_WT_Steel", (-0.18, 0.44, 0.26), 0.07, 0.06, 0.28, segs=6)
    mb.box("M_WT_Steel", (-0.18, 0.0, 0.28), (0.09, 0.88, 0.04))
    prev = None
    for i in range(13):
        t = i / 12.0
        y = -0.44 + t * 0.88
        z = 0.28 + math.sin(t * math.pi) * 0.42
        cur = (-0.18, y, z)
        if prev:
            mb.beam("M_WT_Steel", prev, cur, 0.042, 0.042)
        if 1 <= i <= 11:
            mb.beam("M_WT_Steel", cur, (-0.18, y, 0.28), 0.012, 0.012)
        prev = cur
    # Sydney Opera House white billowing sail shells
    mb.box("M_WT_CreamStone", (0.08, 0.0, 0.16), (0.34, 0.96, 0.08))
    shells = [
        (0.08, -0.28, 0.36, 0.22, -0.35),
        (0.08, -0.10, 0.50, 0.26, -0.25),
        (0.08, 0.10, 0.42, 0.24, -0.28),
        (0.08, 0.30, 0.30, 0.20, -0.35),
    ]
    for sx, sy, sh, sr, ry_rot in shells:
        mb.cyl("M_WT_Marble", (sx, sy, 0.20 + sh * 0.48), sr * 0.72, 0.02, sh, segs=8, rot_y=ry_rot, rot_x=0.32)
        mb.box("M_WT_Glass", (sx + 0.06, sy, 0.24), (0.06, sr * 0.5, 0.08))


def build_auckland(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.20, 0.0, 0.122), (0.28, 1.44, 0.015))
    # Rolling green hill
    mb.cyl("M_WT_Foliage", (-0.10, 0.38, 0.22), 0.26, 0.16, 0.20, segs=9)
    # Sky Tower
    mb.cyl("M_WT_Marble", (-0.02, -0.14, 0.62), 0.075, 0.048, 1.00, segs=12)
    for k in range(3):
        ang = k * (2.0 * math.pi / 3.0)
        mb.beam("M_WT_Steel",
                (-0.02 + math.cos(ang) * 0.18, -0.14 + math.sin(ang) * 0.18, 0.12),
                (-0.02 + math.cos(ang) * 0.07, -0.14 + math.sin(ang) * 0.07, 0.42),
                0.032, 0.032)
    mb.cyl("M_WT_Glass", (-0.02, -0.14, 1.02), 0.135, 0.155, 0.12, segs=14)
    mb.cyl("M_WT_Marble", (-0.02, -0.14, 1.11), 0.125, 0.065, 0.07, segs=14)
    mb.cyl("M_WT_Steel", (-0.02, -0.14, 1.32), 0.020, 0.005, 0.38, segs=8)
    # Harbor sailboat
    mb.box("M_WT_Marble", (0.20, 0.32, 0.15), (0.06, 0.16, 0.035))
    mb.cyl("M_WT_Marble", (0.20, 0.32, 0.26), 0.05, 0.005, 0.20, segs=4)
    mb.tree(-0.14, -0.52, 0.12, 0.22, 0.085)


def build_singapur(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.22, 0.0, 0.122), (0.24, 1.44, 0.015))
    # Marina Bay Sands: 3 towers + curved SkyPark boat deck
    for y_off in (-0.34, 0.0, 0.34):
        mb.box("M_WT_Glass", (-0.08, y_off, 0.56), (0.20, 0.16, 0.88))
        mb.box("M_WT_CreamStone", (0.03, y_off, 0.56), (0.03, 0.17, 0.88))
        mb.box("M_WT_Glass", (-0.01, y_off, 0.56), (0.07, 0.14, 0.86), rot_y=-0.10)
    mb.box("M_WT_Steel", (-0.04, 0.0, 1.03), (0.26, 1.06, 0.07))
    mb.box("M_WT_Water", (-0.04, 0.0, 1.072), (0.14, 0.86, 0.015))
    # Supertrees in front
    for y_st in (-0.42, 0.42):
        mb.cyl("M_WT_Rose", (0.20, y_st, 0.34), 0.025, 0.055, 0.44, segs=8)
        mb.cyl("M_WT_Foliage", (0.20, y_st, 0.56), 0.11, 0.09, 0.05, segs=10)
        mb.cyl("M_WT_Sakura", (0.20, y_st, 0.59), 0.09, 0.06, 0.025, segs=10)


def build_toronto(mb):
    mb.plinth("M_WT_PlinthTrim")
    # CN Tower
    mb.cyl("M_WT_Marble", (-0.02, -0.22, 0.62), 0.08, 0.042, 1.00, segs=10)
    for k in range(3):
        ang = k * (2.0 * math.pi / 3.0)
        mb.beam("M_WT_Marble",
                (-0.02 + math.cos(ang) * 0.20, -0.22 + math.sin(ang) * 0.20, 0.12),
                (-0.02 + math.cos(ang) * 0.06, -0.22 + math.sin(ang) * 0.06, 0.55),
                0.040, 0.032)
    mb.cyl("M_WT_Marble", (-0.02, -0.22, 1.00), 0.155, 0.145, 0.09, segs=16)
    mb.cyl("M_WT_Glass", (-0.02, -0.22, 1.01), 0.158, 0.158, 0.035, segs=16)
    mb.cyl("M_WT_Marble", (-0.02, -0.22, 1.18), 0.058, 0.042, 0.22, segs=10)
    mb.cyl("M_WT_Crimson", (-0.02, -0.22, 1.38), 0.016, 0.005, 0.22, segs=8)
    # Rogers Centre white dome
    mb.sphere("M_WT_Marble", (0.04, 0.34, 0.12), 0.28, u=14, v=8, scale=(0.95, 1.05, 0.85))
    mb.cyl("M_WT_SlateRoof", (0.04, 0.34, 0.14), 0.28, 0.28, 0.06, segs=14)
    mb.tree(0.20, -0.58, 0.12, 0.22, 0.085)


def build_chicago(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.24, 0.0, 0.122), (0.20, 1.44, 0.015))
    # Willis Tower (9-tube stepped dark glass skyscraper)
    tubes = [
        (-0.18, -0.14, 0.82), (-0.18, 0.00, 1.18), (-0.18, 0.14, 0.96),
        (-0.04, -0.14, 1.04), (-0.04, 0.00, 1.34), (-0.04, 0.14, 1.12),
        (0.10, -0.14, 0.68),  (0.10, 0.00, 0.92),  (0.10, 0.14, 0.78),
    ]
    for tx, ty, th in tubes:
        mb.box("M_WT_SlateRoof", (tx, ty - 0.14, 0.12 + th * 0.5), (0.138, 0.138, th))
    mb.cyl("M_WT_Steel", (-0.18, -0.14, 1.38), 0.010, 0.004, 0.20, segs=6)
    mb.cyl("M_WT_Steel", (-0.04, -0.14, 1.52), 0.010, 0.004, 0.16, segs=6)
    # Cloud Gate ("The Bean") metallic sculpture in Millennium Park
    mb.sphere("M_WT_Steel", (0.04, 0.44, 0.24), 0.14, u=14, v=10, scale=(0.95, 1.45, 0.78))
    mb.tree(0.18, 0.62, 0.12, 0.20, 0.075)
    mb.tree(-0.18, 0.60, 0.12, 0.22, 0.08)


def build_new_york(mb):
    mb.plinth("M_WT_PlinthTrim")
    # Empire State Building Art Deco tiers
    mb.box("M_WT_CreamStone", (-0.04, -0.26, 0.30), (0.36, 0.44, 0.36))
    mb.box("M_WT_CreamStone", (-0.04, -0.26, 0.68), (0.28, 0.32, 0.44))
    mb.box("M_WT_CreamStone", (-0.04, -0.26, 1.02), (0.19, 0.22, 0.28))
    mb.box("M_WT_Steel", (-0.04, -0.26, 1.24), (0.11, 0.11, 0.18))
    mb.cyl("M_WT_Steel", (-0.04, -0.26, 1.44), 0.025, 0.006, 0.26, segs=8)
    mb.window_grid(-0.04, -0.26, 0.18, 0.86, 4, 6, 0.142, sy=0.04, sz=0.055, span_y=0.28)
    # Chrysler-style companion tower
    mb.box("M_WT_Marble", (-0.06, 0.22, 0.50), (0.22, 0.22, 0.76))
    mb.cyl("M_WT_Steel", (-0.06, 0.22, 0.96), 0.11, 0.05, 0.16, segs=8)
    mb.cyl("M_WT_Steel", (-0.06, 0.22, 1.12), 0.014, 0.004, 0.18, segs=6)
    # Statue of Liberty teal silhouette
    mb.box("M_WT_Sandstone", (0.10, 0.54, 0.26), (0.16, 0.16, 0.28))
    mb.cyl("M_WT_Teal", (0.10, 0.54, 0.54), 0.065, 0.045, 0.30, segs=8)
    mb.sphere("M_WT_Teal", (0.10, 0.54, 0.71), 0.040)
    mb.beam("M_WT_Teal", (0.10, 0.54, 0.62), (0.14, 0.59, 0.82), 0.022, 0.018)
    mb.sphere("M_WT_Gold", (0.14, 0.59, 0.85), 0.026)


def build_amsterdam(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.22, 0.0, 0.125), (0.26, 1.44, 0.02))
    # 4 narrow canal houses with stepped/bell gables
    houses = [
        (-0.46, 0.58, "M_WT_Terracotta", "M_WT_CreamStone"),
        (-0.16, 0.68, "M_WT_SlateRoof",  "M_WT_CreamStone"),
        (0.14,  0.60, "M_WT_Rose",       "M_WT_Marble"),
        (0.44,  0.74, "M_WT_Bronze",     "M_WT_CreamStone"),
    ]
    for hy, hh, wall, trim in houses:
        mb.box(wall, (-0.08, hy, 0.12 + hh * 0.5), (0.34, 0.28, hh))
        mb.box(trim, (-0.08, hy, 0.12 + hh + 0.03), (0.36, 0.24, 0.06))
        mb.box(trim, (-0.08, hy, 0.12 + hh + 0.09), (0.36, 0.16, 0.06))
        mb.box(trim, (-0.08, hy, 0.12 + hh + 0.14), (0.36, 0.09, 0.045))
        mb.window_grid(-0.08, hy, 0.22, 0.12 + hh - 0.06, 2, 3, 0.095, sy=0.07, sz=0.10, span_y=0.18)
    # Canal bridge arch
    mb.box("M_WT_Terracotta", (0.22, 0.0, 0.17), (0.22, 0.28, 0.055))
    mb.box("M_WT_DarkWin", (0.22, 0.0, 0.138), (0.24, 0.14, 0.04))
    mb.tree(0.20, -0.56, 0.12, 0.22, 0.085)
    mb.tree(0.20, 0.56, 0.12, 0.20, 0.08)


def build_dubai(mb):
    mb.plinth("M_WT_Water")
    mb.box("M_WT_Water", (0.22, 0.0, 0.122), (0.24, 1.44, 0.015))
    # Burj Khalifa spiraling Y-plan needle
    base_x, base_y = -0.06, -0.22
    step_heights = [0.22, 0.36, 0.52, 0.68, 0.84, 1.00, 1.16]
    for i, hz in enumerate(step_heights):
        r = 0.22 * (1.0 - i * 0.125)
        for leg in range(3):
            ang = leg * (2.0 * math.pi / 3.0) + i * 0.18
            lx = base_x + math.cos(ang) * (r * 0.48)
            ly = base_y + math.sin(ang) * (r * 0.48)
            mb.cyl("M_WT_Glass", (lx, ly, 0.12 + hz * 0.5), r * 0.52, r * 0.40, hz, segs=8)
    mb.cyl("M_WT_Steel", (base_x, base_y, 1.38), 0.032, 0.004, 0.36, segs=8)
    # Burj Al Arab sail hotel
    mb.box("M_WT_Marble", (0.04, 0.44, 0.46), (0.14, 0.30, 0.68), rot_x=-0.12)
    mb.cyl("M_WT_Glass", (0.08, 0.44, 0.46), 0.16, 0.08, 0.68, segs=8)
    mb.box("M_WT_Steel", (0.04, 0.58, 0.50), (0.04, 0.04, 0.76))
    mb.cyl("M_WT_Marble", (0.14, 0.44, 0.72), 0.085, 0.085, 0.025, segs=12)  # helipad
    mb.palm(0.20, 0.06, 0.12, 0.24)


def build_tokyo(mb):
    mb.plinth("M_WT_PlinthTrim")
    # Tokyo Tower red & white lattice
    legs = [(-0.20, -0.44), (-0.20, -0.08), (0.12, -0.44), (0.12, -0.08)]
    top_cx, top_cy = -0.04, -0.26
    for lx, ly in legs:
        mb.beam("M_WT_Crimson", (lx, ly, 0.12), (top_cx + (lx - top_cx) * 0.30, top_cy + (ly - top_cy) * 0.30, 0.90), 0.030, 0.024)
    mb.box("M_WT_Marble", (top_cx, top_cy, 0.56), (0.20, 0.20, 0.07))
    mb.box("M_WT_Crimson", (top_cx, top_cy, 0.90), (0.13, 0.13, 0.08))
    mb.cyl("M_WT_Marble", (top_cx, top_cy, 1.12), 0.034, 0.020, 0.36, segs=8)
    mb.cyl("M_WT_Crimson", (top_cx, top_cy, 1.38), 0.014, 0.004, 0.20, segs=8)
    # 5-tier pagoda
    for t in range(5):
        z = 0.18 + t * 0.13
        s = 0.24 - t * 0.028
        mb.box("M_WT_Crimson", (-0.06, 0.36, z), (s * 0.72, s * 0.72, 0.10))
        mb.gable_roof("M_WT_SlateRoof", (-0.06, 0.36, z + 0.065), s * 1.18, s * 1.18, 0.055)
    mb.cyl("M_WT_Gold", (-0.06, 0.36, 0.88), 0.012, 0.004, 0.16, segs=6)
    # Torii gate + sakura trees
    mb.cyl("M_WT_Crimson", (0.18, 0.36, 0.22), 0.016, 0.014, 0.20, segs=6)
    mb.cyl("M_WT_Crimson", (0.18, 0.54, 0.22), 0.016, 0.014, 0.20, segs=6)
    mb.box("M_WT_Crimson", (0.18, 0.45, 0.32), (0.04, 0.26, 0.035))
    mb.tree(0.20, 0.06, 0.12, 0.24, 0.095, "M_WT_Sakura")
    mb.tree(-0.20, 0.62, 0.12, 0.22, 0.085, "M_WT_Sakura")


# ---------------------------------------------------------------------------
# 4 Shared Building Tiers (Ev < Apartman < Site < GokdelenDefault)
# ---------------------------------------------------------------------------

def build_ev(mb):
    mb.plinth("M_WT_PlinthTrim", sx=0.58, sy=0.72, h=0.08)
    mb.box("M_WT_CreamStone", (0, 0, 0.24), (0.38, 0.48, 0.32))
    mb.gable_roof("M_WT_Terracotta", (0, 0, 0.47), 0.44, 0.54, 0.18)
    mb.box("M_WT_Bark", (0.195, 0, 0.17), (0.02, 0.10, 0.18))
    mb.box("M_WT_DarkWin", (0.195, -0.14, 0.26), (0.02, 0.09, 0.09))
    mb.box("M_WT_DarkWin", (0.195, 0.14, 0.26), (0.02, 0.09, 0.09))
    mb.box("M_WT_Terracotta", (-0.08, 0.14, 0.50), (0.07, 0.07, 0.12))


def build_apartman(mb):
    mb.plinth("M_WT_PlinthTrim", sx=0.64, sy=0.88, h=0.09)
    mb.box("M_WT_CreamStone", (0, 0, 0.40), (0.46, 0.64, 0.62))
    mb.box("M_WT_SlateRoof", (0, 0, 0.74), (0.50, 0.68, 0.08))
    mb.box("M_WT_Teal", (0.24, 0, 0.28), (0.05, 0.42, 0.028))
    mb.box("M_WT_Teal", (0.24, 0, 0.46), (0.05, 0.42, 0.028))
    mb.box("M_WT_Teal", (0.24, 0, 0.62), (0.05, 0.42, 0.028))
    mb.window_grid(0, 0, 0.16, 0.68, 3, 3, 0.235, sy=0.085, sz=0.095, span_y=0.46)
    mb.box("M_WT_Steel", (-0.06, 0.14, 0.82), (0.16, 0.18, 0.09))


def build_site(mb):
    mb.plinth("M_WT_PlinthTrim", sx=0.72, sy=1.32, h=0.10)
    mb.box("M_WT_CreamStone", (-0.06, -0.32, 0.50), (0.44, 0.48, 0.80))
    mb.box("M_WT_SlateRoof", (-0.06, -0.32, 0.93), (0.48, 0.52, 0.07))
    mb.box("M_WT_Rose", (-0.06, 0.32, 0.58), (0.44, 0.48, 0.96))
    mb.box("M_WT_SlateRoof", (-0.06, 0.32, 1.09), (0.48, 0.52, 0.07))
    mb.window_grid(-0.06, -0.32, 0.18, 0.84, 3, 4, 0.165, sy=0.07, sz=0.09, span_y=0.34)
    mb.window_grid(-0.06, 0.32, 0.18, 0.98, 3, 5, 0.165, sy=0.07, sz=0.09, span_y=0.34)
    mb.box("M_WT_Water", (0.16, 0.0, 0.108), (0.18, 0.22, 0.015))
    mb.tree(0.20, -0.56, 0.10, 0.20, 0.07)
    mb.tree(0.20, 0.56, 0.10, 0.20, 0.07)


def build_gokdelen_default(mb):
    mb.plinth("M_WT_PlinthTrim", sx=0.74, sy=1.20, h=0.12)
    mb.box("M_WT_Glass", (0, 0, 0.42), (0.48, 0.68, 0.60))
    mb.box("M_WT_Glass", (0, 0, 0.86), (0.36, 0.50, 0.38))
    mb.box("M_WT_Glass", (0, 0, 1.18), (0.24, 0.34, 0.32))
    mb.box("M_WT_Gold", (0, 0, 0.72), (0.50, 0.70, 0.03))
    mb.box("M_WT_Gold", (0, 0, 1.05), (0.38, 0.52, 0.03))
    mb.box("M_WT_Gold", (0, 0, 1.35), (0.26, 0.36, 0.035))
    mb.cyl("M_WT_Gold", (0, 0, 1.42), 0.025, 0.005, 0.14, segs=8)


# ---------------------------------------------------------------------------
# Export & Preview Rendering
# ---------------------------------------------------------------------------

def export_fbx(obj, fbx_path):
    os.makedirs(os.path.dirname(fbx_path), exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=fbx_path,
        use_selection=True,
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Y",
        axis_up="Z",
        use_mesh_modifiers=True,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
    )
    print(f"[EXPORTED] {fbx_path} ({os.path.getsize(fbx_path)} bytes)")


def render_grid_preview(specs, out_png):
    """Render a grid showcase of all models in one studio render for rapid visual QA."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 900
    scene.render.image_settings.file_format = "PNG"

    world = bpy.data.worlds.new("PreviewWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = hex_to_rgba("#E8EDF2")
        bg.inputs["Strength"].default_value = 0.85

    cols = 6
    rows = math.ceil(len(specs) / cols)
    spacing_x = 2.0
    spacing_y = 2.2
    for idx, (name, fn, _sub) in enumerate(specs):
        r = idx // cols
        c = idx % cols
        col = bpy.data.collections.new(name)
        scene.collection.children.link(col)
        mb = MeshBuilder(col)
        fn(mb)
        obj = mb.finish(name)
        ox = (c - (cols - 1) * 0.5) * spacing_x
        oy = ((rows - 1) * 0.5 - r) * spacing_y
        obj.location = Vector((ox, oy, 0.0))
        obj.rotation_euler = (0.0, 0.0, math.radians(-58.0))

    key = bpy.data.lights.new("Key", type="SUN")
    key.energy = 3.0
    ko = bpy.data.objects.new("Key", key)
    ko.rotation_euler = (math.radians(45), math.radians(15), math.radians(-35))
    scene.collection.objects.link(ko)

    fill = bpy.data.lights.new("Fill", type="SUN")
    fill.energy = 1.4
    fo = bpy.data.objects.new("Fill", fill)
    fo.rotation_euler = (math.radians(60), math.radians(-10), math.radians(145))
    scene.collection.objects.link(fo)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = 13.8
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam_obj)
    cam_obj.location = Vector((0.0, -9.5, 9.2))
    direction = Vector((0.0, 0.0, 0.5)) - cam_obj.location
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam_obj

    os.makedirs(os.path.dirname(out_png), exist_ok=True)
    scene.render.filepath = out_png
    bpy.ops.render.render(write_still=True)
    print(f"[PREVIEW] {out_png}")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True)
    parser.add_argument("--preview-dir", default="")
    args = parser.parse_args(argv)

    specs = [
        ("SM_City_01_Kahire",       build_kahire,           "Cities"),
        ("SM_City_03_Kazablanka",   build_kazablanka,       "Cities"),
        ("SM_City_06_BuenosAires",  build_buenos_aires,     "Cities"),
        ("SM_City_08_RioDeJaneiro", build_rio,              "Cities"),
        ("SM_City_09_Santiago",     build_santiago,         "Cities"),
        ("SM_City_11_Bangkok",      build_bangkok,          "Cities"),
        ("SM_City_13_Mumbai",       build_mumbai,           "Cities"),
        ("SM_City_14_Seul",         build_seul,             "Cities"),
        ("SM_City_16_Atina",        build_atina,            "Cities"),
        ("SM_City_18_Roma",         build_roma,             "Cities"),
        ("SM_City_21_Sidney",       build_sidney,           "Cities"),
        ("SM_City_23_Auckland",     build_auckland,         "Cities"),
        ("SM_City_24_Singapur",     build_singapur,         "Cities"),
        ("SM_City_26_Toronto",      build_toronto,          "Cities"),
        ("SM_City_27_Chicago",      build_chicago,          "Cities"),
        ("SM_City_29_NewYork",      build_new_york,         "Cities"),
        ("SM_City_31_Amsterdam",    build_amsterdam,        "Cities"),
        ("SM_City_37_Dubai",        build_dubai,            "Cities"),
        ("SM_City_39_Tokyo",        build_tokyo,            "Cities"),
        ("SM_Building_1_Ev",              build_ev,               "Buildings"),
        ("SM_Building_2_Apartman",        build_apartman,         "Buildings"),
        ("SM_Building_3_Site",            build_site,             "Buildings"),
        ("SM_Building_4_GokdelenDefault", build_gokdelen_default, "Buildings"),
    ]

    for name, fn, sub in specs:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        col = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(col)
        mb = MeshBuilder(col)
        fn(mb)
        obj = mb.finish(name)
        export_fbx(obj, os.path.join(args.out, sub, f"{name}.fbx"))

    if args.preview_dir:
        render_grid_preview(specs[:12], os.path.join(args.preview_dir, "wt_batch2_sheet1.png"))
        render_grid_preview(specs[12:], os.path.join(args.preview_dir, "wt_batch2_sheet2.png"))


if __name__ == "__main__":
    main()
