"""Generate the 17 new stylized Europe 3D city landmarks (Issue #36, art-europe-concepts-v1).

Outputs:
  - <out>/SM_EU_<idx>_<name>.fbx (17 new cities; complements 5 shared WorldTour cities -> 22/22)
    Shared: #16 Atina, #19 Roma, #32 Amsterdam, #34 Paris, #39 Londra

Convention (identical to generate_worldtour_cities.py & batch2):
  - Meters (1.0 BU = 100 cm in Unreal Engine).
  - Pivot at bottom-center (0, 0, 0), min Z = 0.0.
  - Plinth footprint: 1.52 m (Y) x 0.74 m (X) x 0.12 m (Z), front facing +X.
  - Shared PBR material palette (M_EU_*) for lean UE shader compile & Git LFS footprint.
"""

import argparse
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector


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
    "M_EU_Plinth":       ("#E2DBD0", 0.82, 0.00),
    "M_EU_PlinthTrim":   ("#70808F", 0.72, 0.00),
    "M_EU_Limestone":    ("#D8C9AE", 0.78, 0.00),
    "M_EU_Cream":        ("#EAE2D1", 0.75, 0.00),
    "M_EU_Marble":       ("#EFECE8", 0.42, 0.00),
    "M_EU_RedBrick":     ("#A2493A", 0.82, 0.00),
    "M_EU_Terracotta":   ("#C26244", 0.68, 0.00),
    "M_EU_Crimson":      ("#9B3434", 0.52, 0.05),
    "M_EU_Ochre":        ("#DCA94A", 0.72, 0.00),
    "M_EU_Yellow":       ("#E8C96D", 0.70, 0.00),
    "M_EU_TramYellow":   ("#E6B83A", 0.34, 0.08),
    "M_EU_Sage":         ("#8FA395", 0.76, 0.00),
    "M_EU_Copper":       ("#5B8A7A", 0.46, 0.28),
    "M_EU_Slate":        ("#45505C", 0.56, 0.14),
    "M_EU_Gold":         ("#D4AF37", 0.24, 0.90),
    "M_EU_Bronze":       ("#544A3C", 0.34, 0.82),
    "M_EU_Steel":        ("#C5CCD2", 0.26, 0.88),
    "M_EU_Water":        ("#417D9F", 0.14, 0.05),
    "M_EU_Glass":        ("#6E94B0", 0.14, 0.35),
    "M_EU_DarkWin":      ("#222930", 0.24, 0.15),
    "M_EU_Foliage":      ("#4B6E4A", 0.82, 0.00),
    "M_EU_Bark":         ("#6B4F37", 0.88, 0.00),
    "M_EU_Snow":         ("#F0F4F8", 0.80, 0.00),
    "M_EU_BlueGlass":    ("#3A6BA5", 0.16, 0.30),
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


class MB:
    def __init__(self, col):
        self.col = col
        self.bms = {}

    def bm(self, mat):
        if mat not in self.bms:
            self.bms[mat] = bmesh.new()
        return self.bms[mat]

    def box(self, mat, c, s, rz=0.0, ry=0.0, rx=0.0):
        m = Matrix.Translation(Vector(c))
        if rz: m = m @ Matrix.Rotation(rz, 4, "Z")
        if ry: m = m @ Matrix.Rotation(ry, 4, "Y")
        if rx: m = m @ Matrix.Rotation(rx, 4, "X")
        m = m @ Matrix.Diagonal((s[0], s[1], s[2], 1.0))
        bmesh.ops.create_cube(self.bm(mat), size=1.0, matrix=m)

    def cyl(self, mat, c, rb, rt, h, segs=14, rz=0.0, ry=0.0, rx=0.0):
        m = Matrix.Translation(Vector(c))
        if rz: m = m @ Matrix.Rotation(rz, 4, "Z")
        if ry: m = m @ Matrix.Rotation(ry, 4, "Y")
        if rx: m = m @ Matrix.Rotation(rx, 4, "X")
        bmesh.ops.create_cone(self.bm(mat), cap_ends=True, cap_tris=False, segments=segs,
                              radius1=rb, radius2=rt, depth=h, matrix=m)

    def sphere(self, mat, c, r, u=10, v=8, scale=(1, 1, 1)):
        m = Matrix.Translation(Vector(c)) @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1.0))
        bmesh.ops.create_uvsphere(self.bm(mat), u_segments=u, v_segments=v, radius=r, matrix=m)

    def beam(self, mat, p0, p1, ta, tb=None):
        if tb is None: tb = ta
        v0, v1 = Vector(p0), Vector(p1)
        d = v1 - v0
        if d.length < 1e-6: return
        z = d.normalized()
        up = Vector((0, 0, 1)) if abs(z.z) < 0.92 else Vector((1, 0, 0))
        x = up.cross(z).normalized()
        y = z.cross(x).normalized()
        rot = Matrix(((x.x, y.x, z.x, 0), (x.y, y.y, z.y, 0), (x.z, y.z, z.z, 0), (0, 0, 0, 1)))
        bmesh.ops.create_cube(self.bm(mat), size=1.0, matrix=Matrix.Translation((v0 + v1) * 0.5) @ rot @ Matrix.Diagonal((ta, tb, d.length, 1.0)))

    def pyramid(self, mat, cxy, z0, bx, by, h):
        cx, cy = cxy
        hx, hy = bx * 0.5, by * 0.5
        bm = self.bm(mat)
        vs = [bm.verts.new(p) for p in [
            (cx - hx, cy - hy, z0), (cx + hx, cy - hy, z0),
            (cx + hx, cy + hy, z0), (cx - hx, cy + hy, z0),
            (cx, cy, z0 + h),
        ]]
        bm.faces.new((vs[3], vs[2], vs[1], vs[0]))
        for a, b in ((0, 1), (1, 2), (2, 3), (3, 0)):
            bm.faces.new((vs[a], vs[b], vs[4]))

    def gable(self, mat, c, wx, ly, h):
        cx, cy, cz = c
        hx, hy, hz = wx * 0.5, ly * 0.5, h * 0.5
        bm = self.bm(mat)
        vs = [bm.verts.new(p) for p in [
            (cx - hx, cy - hy, cz - hz), (cx + hx, cy - hy, cz - hz),
            (cx + hx, cy + hy, cz - hz), (cx - hx, cy + hy, cz - hz),
            (cx, cy - hy, cz + hz), (cx, cy + hy, cz + hz),
        ]]
        for f in ((3, 2, 1, 0), (0, 1, 4), (2, 3, 5), (0, 4, 5, 3), (1, 2, 5, 4)):
            bm.faces.new([vs[i] for i in f])

    def plinth(self, trim="M_EU_PlinthTrim"):
        self.box(trim, (0, 0, 0.025), (0.74, 1.52, 0.05))
        self.box("M_EU_Plinth", (0, 0, 0.085), (0.71, 1.49, 0.07))

    def tree(self, x, y, z0=0.12, h=0.20, r=0.075):
        self.cyl("M_EU_Bark", (x, y, z0 + h * 0.28), 0.015, 0.012, h * 0.56, 6)
        self.sphere("M_EU_Foliage", (x, y, z0 + h * 0.72), r, 8, 6)

    def wins(self, cx, cy, z0, z1, ny, nz, x_face, sy=0.055, sz=0.065, span_y=0.28):
        for iy in range(ny):
            wy = cy + (-0.5 + (iy + 0.5) / ny) * span_y
            for iz in range(nz):
                wz = z0 + ((iz + 0.5) / nz) * (z1 - z0)
                self.box("M_EU_DarkWin", (x_face, wy, wz), (0.014, sy, sz))

    def finish(self, name):
        objs = []
        for mat_name, bm in self.bms.items():
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            me = bpy.data.meshes.new(f"{name}_{mat_name}")
            bm.to_mesh(me)
            bm.free()
            o = bpy.data.objects.new(f"{name}_{mat_name}", me)
            o.data.materials.append(get_mat(mat_name))
            self.col.objects.link(o)
            objs.append(o)
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs: o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.join()
        j = bpy.context.view_layer.objects.active
        j.name = name
        j.data.name = name
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
        mz = min(v.co.z for v in j.data.vertices)
        for v in j.data.vertices: v.co.z -= mz
        j.data.update()
        deps = bpy.context.evaluated_depsgraph_get()
        ev = j.evaluated_get(deps)
        me = ev.to_mesh()
        me.calc_loop_triangles()
        xs = [v.co.x for v in j.data.vertices]
        ys = [v.co.y for v in j.data.vertices]
        zs = [v.co.z for v in j.data.vertices]
        print(f"[EXPORT_STATS] {name}: verts={len(me.vertices)} tris={len(me.loop_triangles)} dims_cm=({(max(xs)-min(xs))*100:.1f}, {(max(ys)-min(ys))*100:.1f}, {(max(zs)-min(zs))*100:.1f})")
        ev.to_mesh_clear()
        return j


# ---------------------------------------------------------------------------
# 17 New Europe Cities
# ---------------------------------------------------------------------------

def build_belgrad(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.24, 0, 0.122), (0.20, 1.44, 0.015))
    # Kalemegdan fortress bastion
    mb.box("M_EU_Limestone", (-0.06, -0.22, 0.28), (0.42, 0.80, 0.32))
    for i in range(6):
        mb.box("M_EU_Limestone", (0.12, -0.56 + i * 0.135, 0.46), (0.06, 0.075, 0.07))
    mb.cyl("M_EU_Limestone", (-0.08, -0.44, 0.56), 0.11, 0.10, 0.44, 10)
    mb.cyl("M_EU_Terracotta", (-0.08, -0.44, 0.86), 0.12, 0.01, 0.20, 10)
    # Victor monument
    mb.cyl("M_EU_Marble", (0.02, 0.44, 0.52), 0.065, 0.042, 0.80, 10)
    mb.cyl("M_EU_Bronze", (0.02, 0.44, 1.00), 0.036, 0.025, 0.22, 8)
    mb.sphere("M_EU_Bronze", (0.02, 0.44, 1.14), 0.034)
    mb.tree(0.16, 0.18, 0.12, 0.20, 0.07)


def build_sofya(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Alexander Nevsky Cathedral
    mb.box("M_EU_Cream", (-0.02, 0.0, 0.30), (0.48, 0.96, 0.36))
    mb.box("M_EU_Terracotta", (-0.02, 0.0, 0.49), (0.50, 0.98, 0.04))
    # Main gold dome
    mb.cyl("M_EU_Cream", (-0.02, 0.0, 0.62), 0.20, 0.19, 0.24, 14)
    mb.sphere("M_EU_Gold", (-0.02, 0.0, 0.76), 0.205, 14, 10, scale=(1, 1, 0.85))
    mb.cyl("M_EU_Gold", (-0.02, 0.0, 0.98), 0.012, 0.004, 0.14, 6)
    # Copper side domes + front bell tower
    for dy in (-0.30, 0.30):
        mb.sphere("M_EU_Copper", (-0.02, dy, 0.56), 0.13, 12, 8, scale=(1, 1, 0.85))
    mb.box("M_EU_Cream", (-0.02, -0.50, 0.58), (0.18, 0.18, 0.72))
    mb.sphere("M_EU_Gold", (-0.02, -0.50, 0.98), 0.095)
    mb.cyl("M_EU_Gold", (-0.02, -0.50, 1.13), 0.010, 0.004, 0.14, 6)
    mb.wins(-0.02, 0.0, 0.20, 0.42, 6, 1, 0.225, sy=0.055, sz=0.14, span_y=0.72)


def build_varsova(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Royal Castle red brick + Sigismund tower
    mb.box("M_EU_RedBrick", (-0.04, -0.26, 0.34), (0.44, 0.68, 0.44))
    mb.gable("M_EU_Slate", (-0.04, -0.26, 0.62), 0.46, 0.70, 0.14)
    mb.box("M_EU_RedBrick", (0.04, -0.52, 0.58), (0.18, 0.18, 0.88))
    mb.cyl("M_EU_Copper", (0.04, -0.52, 1.12), 0.09, 0.01, 0.28, 8)
    mb.wins(-0.04, -0.26, 0.20, 0.48, 4, 2, 0.185, sy=0.055, sz=0.08, span_y=0.50)
    # Old Town colorful townhouses
    for hy, hh, wall in [(0.22, 0.46, "M_EU_Ochre"), (0.46, 0.54, "M_EU_Sage")]:
        mb.box(wall, (-0.04, hy, 0.12 + hh * 0.5), (0.36, 0.22, hh))
        mb.gable("M_EU_Terracotta", (-0.04, hy, 0.12 + hh + 0.07), 0.38, 0.24, 0.14)
        mb.wins(-0.04, hy, 0.20, 0.12 + hh - 0.06, 2, 3, 0.145, sy=0.045, sz=0.07, span_y=0.14)


def build_budapeste(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.22, 0, 0.122), (0.24, 1.44, 0.015))
    # Hungarian Parliament neo-Gothic cream facade + crimson dome
    mb.box("M_EU_Cream", (-0.06, 0.0, 0.28), (0.36, 1.18, 0.32))
    mb.box("M_EU_Crimson", (-0.06, 0.0, 0.45), (0.38, 1.20, 0.04))
    mb.cyl("M_EU_Cream", (-0.06, 0.0, 0.58), 0.17, 0.15, 0.24, 12)
    mb.sphere("M_EU_Crimson", (-0.06, 0.0, 0.78), 0.165, 14, 10, scale=(1, 1, 1.25))
    mb.cyl("M_EU_Gold", (-0.06, 0.0, 1.06), 0.012, 0.004, 0.18, 6)
    for dy in (-0.42, 0.42):
        mb.box("M_EU_Cream", (-0.06, dy, 0.52), (0.14, 0.14, 0.24))
        mb.cyl("M_EU_Crimson", (-0.06, dy, 0.72), 0.075, 0.01, 0.18, 8)
    # Chain Bridge hint along Danube
    mb.box("M_EU_Steel", (0.20, 0, 0.18), (0.10, 0.88, 0.028))
    for dy in (-0.28, 0.28):
        mb.box("M_EU_Cream", (0.20, dy, 0.28), (0.12, 0.07, 0.22))
    mb.wins(-0.06, 0.0, 0.20, 0.38, 8, 2, 0.125, sy=0.045, sz=0.07, span_y=1.02)


def build_prag(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.24, 0, 0.122), (0.20, 1.44, 0.015))
    # Tyn Church twin Gothic dark spires
    mb.box("M_EU_Cream", (-0.06, -0.20, 0.34), (0.38, 0.46, 0.44))
    mb.gable("M_EU_Terracotta", (-0.06, -0.20, 0.62), 0.40, 0.48, 0.14)
    for dy in (-0.40, 0.00):
        mb.box("M_EU_Slate", (-0.04, dy, 0.54), (0.17, 0.17, 0.68))
        mb.cyl("M_EU_Slate", (-0.04, dy, 1.06), 0.095, 0.008, 0.38, 8)
        mb.cyl("M_EU_Gold", (-0.04, dy, 1.28), 0.012, 0.004, 0.10, 6)
    # Astronomical Clock tower (blank gold circle, no digits)
    mb.box("M_EU_Limestone", (0.02, 0.36, 0.46), (0.22, 0.22, 0.68))
    mb.cyl("M_EU_Slate", (0.02, 0.36, 0.92), 0.13, 0.012, 0.28, 4, rz=math.pi / 4)
    mb.cyl("M_EU_Gold", (0.135, 0.36, 0.48), 0.065, 0.065, 0.02, 14, ry=math.pi / 2)
    mb.cyl("M_EU_BlueGlass", (0.142, 0.36, 0.48), 0.052, 0.052, 0.018, 14, ry=math.pi / 2)
    mb.tree(0.20, -0.58, 0.12, 0.20, 0.07)


def build_lizbon(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.20, 0, 0.122), (0.28, 1.44, 0.015))
    # Belem Tower limestone
    mb.box("M_EU_Limestone", (-0.04, -0.26, 0.26), (0.42, 0.48, 0.28))
    mb.box("M_EU_Limestone", (-0.06, -0.26, 0.64), (0.26, 0.28, 0.54))
    for i in range(4):
        mb.box("M_EU_Cream", (0.06, -0.38 + i * 0.08, 0.94), (0.04, 0.04, 0.06))
    for dy in (-0.12, 0.12):
        mb.cyl("M_EU_Limestone", (0.06, -0.26 + dy, 0.66), 0.038, 0.038, 0.14, 8)
        mb.sphere("M_EU_Cream", (0.06, -0.26 + dy, 0.75), 0.040)
    # Yellow Lisbon tram on cobblestone strip
    mb.box("M_EU_TramYellow", (0.10, 0.34, 0.22), (0.16, 0.34, 0.18))
    mb.box("M_EU_Cream", (0.10, 0.34, 0.31), (0.17, 0.35, 0.03))
    mb.box("M_EU_DarkWin", (0.185, 0.34, 0.24), (0.014, 0.26, 0.08))
    mb.box("M_EU_Terracotta", (-0.12, 0.42, 0.34), (0.26, 0.36, 0.44))
    mb.gable("M_EU_Terracotta", (-0.12, 0.42, 0.61), 0.28, 0.38, 0.10)


def build_barselona(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Sagrada Familia sculpted basilica + soaring tapered spires
    mb.box("M_EU_Limestone", (-0.02, 0, 0.32), (0.44, 0.88, 0.40))
    spire_specs = [
        (-0.08, -0.30, 1.08), (-0.08, -0.10, 1.24), (-0.08, 0.10, 1.24), (-0.08, 0.30, 1.08),
        (0.08,  -0.22, 0.96), (0.08,  0.22,  0.96),
        (-0.02,  0.00, 1.48),  # Central spire
    ]
    for sx, sy, sh in spire_specs:
        mb.cyl("M_EU_Limestone", (sx, sy, 0.12 + sh * 0.5), 0.072, 0.024, sh, 10)
        mb.sphere("M_EU_Gold", (sx, sy, 0.12 + sh + 0.025), 0.026)
    # Stained glass mosaic strips
    mb.box("M_EU_BlueGlass", (0.205, -0.16, 0.34), (0.016, 0.10, 0.24))
    mb.box("M_EU_Crimson", (0.205, 0.0, 0.34), (0.016, 0.10, 0.26))
    mb.box("M_EU_Copper", (0.205, 0.16, 0.34), (0.016, 0.10, 0.24))
    mb.tree(0.20, -0.56, 0.12, 0.22, 0.08)
    mb.tree(0.20, 0.56, 0.12, 0.22, 0.08)


def build_madrid(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Palacio Real symmetrical pearl-stone palace
    mb.box("M_EU_Marble", (-0.06, 0.0, 0.36), (0.42, 1.18, 0.48))
    mb.box("M_EU_Slate", (-0.06, 0.0, 0.62), (0.44, 1.20, 0.06))
    mb.box("M_EU_Marble", (-0.04, 0.0, 0.68), (0.28, 0.40, 0.10))
    mb.cyl("M_EU_Slate", (-0.04, 0.0, 0.78), 0.16, 0.04, 0.14, 12)
    mb.wins(-0.06, 0.0, 0.18, 0.54, 8, 3, 0.155, sy=0.05, sz=0.075, span_y=1.02)
    # Formal boxwood garden parterres
    for gy in (-0.36, 0.0, 0.36):
        mb.box("M_EU_Foliage", (0.22, gy, 0.145), (0.14, 0.24, 0.05))
    mb.sphere("M_EU_Water", (0.22, 0.0, 0.16), 0.055, 10, 6, scale=(1, 1, 0.4))


def build_milano(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Duomo di Milano white-pink marble cathedral + Gothic spires
    mb.box("M_EU_Marble", (-0.02, 0.0, 0.34), (0.46, 0.96, 0.44))
    mb.gable("M_EU_Marble", (-0.02, 0.0, 0.64), 0.48, 0.98, 0.20)
    # Forest of marble pinnacles
    for iy in range(7):
        py = -0.42 + iy * 0.14
        ph = 0.28 + (3 - abs(iy - 3)) * 0.08
        mb.cyl("M_EU_Marble", (0.16, py, 0.56 + ph * 0.5), 0.026, 0.005, ph, 6)
        mb.cyl("M_EU_Marble", (-0.18, py, 0.56 + ph * 0.5), 0.026, 0.005, ph, 6)
    # Central Madonnina spire
    mb.cyl("M_EU_Marble", (-0.02, 0.0, 0.98), 0.065, 0.015, 0.48, 8)
    mb.sphere("M_EU_Gold", (-0.02, 0.0, 1.24), 0.028)
    mb.wins(0.0, 0.0, 0.20, 0.44, 5, 1, 0.215, sy=0.06, sz=0.22, span_y=0.66)


def build_kopenhag(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.22, 0, 0.122), (0.24, 1.44, 0.015))
    # Nyhavn colorful canal houses
    houses = [
        (-0.50, 0.54, "M_EU_Ochre"),
        (-0.24, 0.62, "M_EU_Terracotta"),
        (0.02,  0.52, "M_EU_Copper"),
        (0.28,  0.60, "M_EU_Cream"),
        (0.52,  0.48, "M_EU_Crimson"),
    ]
    for hy, hh, wall in houses:
        mb.box(wall, (-0.08, hy, 0.12 + hh * 0.5), (0.34, 0.24, hh))
        mb.gable("M_EU_Slate", (-0.08, hy, 0.12 + hh + 0.08), 0.36, 0.26, 0.16)
        mb.wins(-0.08, hy, 0.20, 0.12 + hh - 0.06, 2, 3, 0.095, sy=0.05, sz=0.08, span_y=0.14)
    # Wooden sailboat
    mb.box("M_EU_Bark", (0.22, -0.18, 0.15), (0.06, 0.20, 0.04))
    mb.cyl("M_EU_Marble", (0.22, -0.18, 0.28), 0.055, 0.005, 0.22, 4)


def build_stockholm(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.22, 0, 0.122), (0.24, 1.44, 0.015))
    # Stockholm City Hall red brick + Three Crowns gold spire
    mb.box("M_EU_RedBrick", (-0.06, -0.22, 0.30), (0.40, 0.68, 0.36))
    mb.box("M_EU_Slate", (-0.06, -0.22, 0.50), (0.42, 0.70, 0.05))
    mb.box("M_EU_RedBrick", (-0.04, -0.44, 0.66), (0.20, 0.20, 1.08))
    mb.cyl("M_EU_Copper", (-0.04, -0.44, 1.24), 0.08, 0.06, 0.10, 8)
    mb.cyl("M_EU_Gold", (-0.04, -0.44, 1.38), 0.018, 0.005, 0.22, 8)
    mb.sphere("M_EU_Gold", (-0.04, -0.44, 1.46), 0.032)
    # Gamla Stan ochre house
    mb.box("M_EU_Ochre", (-0.06, 0.36, 0.32), (0.34, 0.38, 0.40))
    mb.gable("M_EU_Terracotta", (-0.06, 0.36, 0.59), 0.36, 0.40, 0.14)
    mb.wins(-0.06, -0.22, 0.20, 0.42, 4, 2, 0.145, sy=0.05, sz=0.08, span_y=0.46)


def build_oslo(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.20, 0, 0.122), (0.28, 1.44, 0.015))
    # Oslo Opera House angled white Carrara marble roof sloping into fjord
    mb.box("M_EU_Marble", (-0.04, 0.0, 0.22), (0.46, 1.12, 0.14), ry=0.22)
    mb.box("M_EU_Glass", (-0.08, 0.0, 0.28), (0.34, 0.88, 0.22))
    mb.box("M_EU_Marble", (-0.14, 0.0, 0.42), (0.28, 0.72, 0.18))
    mb.box("M_EU_Marble", (-0.02, -0.34, 0.24), (0.36, 0.40, 0.06), ry=0.30)
    mb.box("M_EU_Marble", (-0.02, 0.34, 0.20), (0.36, 0.34, 0.06), ry=0.26)
    mb.tree(-0.20, -0.58, 0.12, 0.20, 0.07)
    mb.tree(-0.20, 0.58, 0.12, 0.22, 0.075)


def build_viyana(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Schonbrunn Palace iconic yellow facade + oxidized green trim
    mb.box("M_EU_Yellow", (-0.06, 0.0, 0.32), (0.38, 1.24, 0.40))
    mb.box("M_EU_Copper", (-0.06, 0.0, 0.54), (0.40, 1.26, 0.05))
    mb.box("M_EU_Yellow", (-0.04, 0.0, 0.62), (0.32, 0.44, 0.14))
    mb.gable("M_EU_Copper", (-0.04, 0.0, 0.74), 0.34, 0.46, 0.10)
    mb.wins(-0.06, 0.0, 0.18, 0.46, 8, 2, 0.135, sy=0.055, sz=0.085, span_y=1.08)
    for gy in (-0.42, -0.14, 0.14, 0.42):
        mb.box("M_EU_Foliage", (0.20, gy, 0.145), (0.14, 0.20, 0.05))
    mb.tree(0.20, -0.58, 0.12, 0.18, 0.065)
    mb.tree(0.20, 0.58, 0.12, 0.18, 0.065)


def build_munih(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Frauenkirche red brick nave + twin copper onion domes
    mb.box("M_EU_RedBrick", (-0.06, -0.22, 0.34), (0.40, 0.72, 0.44))
    mb.gable("M_EU_Terracotta", (-0.06, -0.22, 0.62), 0.42, 0.74, 0.16)
    for dx in (-0.12, 0.12):
        mb.box("M_EU_RedBrick", (dx - 0.02, -0.48, 0.62), (0.16, 0.16, 0.92))
        mb.sphere("M_EU_Copper", (dx - 0.02, -0.48, 1.14), 0.095, 12, 8, scale=(1, 1, 1.25))
        mb.cyl("M_EU_Gold", (dx - 0.02, -0.48, 1.30), 0.010, 0.004, 0.12, 6)
    # Rathaus-Glockenspiel limestone tower
    mb.box("M_EU_Limestone", (0.04, 0.42, 0.46), (0.24, 0.28, 0.68))
    mb.cyl("M_EU_Slate", (0.04, 0.42, 0.94), 0.12, 0.01, 0.30, 6)
    mb.wins(0.04, 0.42, 0.22, 0.72, 2, 4, 0.165, sy=0.055, sz=0.075, span_y=0.16)


def build_berlin(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Brandenburg Gate sandstone colonnade + bronze quadriga
    mb.box("M_EU_Limestone", (0.04, -0.24, 0.56), (0.26, 0.74, 0.08))
    for i in range(6):
        cy = -0.54 + i * 0.12
        mb.cyl("M_EU_Limestone", (0.04, cy, 0.32), 0.032, 0.028, 0.40, 8)
    mb.box("M_EU_Bronze", (0.04, -0.24, 0.66), (0.14, 0.22, 0.12))
    # Fernsehturm steel needle + iconic sphere
    mb.cyl("M_EU_Cream", (-0.06, 0.42, 0.58), 0.055, 0.034, 0.92, 12)
    mb.sphere("M_EU_Steel", (-0.06, 0.42, 0.98), 0.145, 16, 12)
    mb.cyl("M_EU_Crimson", (-0.06, 0.42, 1.32), 0.016, 0.004, 0.42, 8)
    mb.tree(0.20, 0.56, 0.12, 0.20, 0.075)
    mb.tree(-0.20, -0.56, 0.12, 0.20, 0.075)


def build_bruksel(mb):
    mb.plinth("M_EU_PlinthTrim")
    # Atomium: central + 8 corner brushed-steel spheres linked by tubes
    c = Vector((-0.04, -0.22, 0.72))
    offs = [
        Vector((0, 0, 0)),
        Vector((0, 0, 0.36)), Vector((0, 0, -0.36)),
        Vector((0.22, 0.22, 0.16)), Vector((-0.22, -0.22, 0.16)),
        Vector((0.22, -0.22, -0.16)), Vector((-0.22, 0.22, -0.16)),
    ]
    mb.cyl("M_EU_Steel", (-0.04, -0.22, 0.24), 0.036, 0.030, 0.24, 8)
    for off in offs:
        p = c + off
        mb.sphere("M_EU_Steel", p, 0.095, 12, 8)
        if off.length > 0.01:
            mb.beam("M_EU_Steel", c, p, 0.028, 0.028)
    # Grand Place gilded facade
    mb.box("M_EU_Cream", (-0.06, 0.44, 0.34), (0.34, 0.46, 0.44))
    mb.box("M_EU_Gold", (-0.06, 0.44, 0.57), (0.36, 0.48, 0.035))
    mb.gable("M_EU_Slate", (-0.06, 0.44, 0.65), 0.36, 0.46, 0.12)
    mb.cyl("M_EU_Gold", (-0.06, 0.44, 0.86), 0.038, 0.008, 0.34, 8)
    mb.wins(-0.06, 0.44, 0.20, 0.50, 3, 2, 0.115, sy=0.05, sz=0.08, span_y=0.32)


def build_zurih(mb):
    mb.plinth("M_EU_Water")
    mb.box("M_EU_Water", (0.22, 0, 0.122), (0.24, 1.44, 0.015))
    # Grossmunster twin Romanesque towers + green copper domes
    mb.box("M_EU_Limestone", (-0.06, -0.18, 0.34), (0.36, 0.56, 0.44))
    for dy in (-0.36, -0.02):
        mb.box("M_EU_Limestone", (0.0, dy, 0.58), (0.18, 0.18, 0.84))
        mb.cyl("M_EU_Copper", (0.0, dy, 1.06), 0.085, 0.055, 0.14, 10)
        mb.sphere("M_EU_Copper", (0.0, dy, 1.15), 0.065)
    # Snowy Alpine peak behind
    mb.pyramid("M_EU_Slate", (-0.12, 0.42), 0.12, 0.42, 0.56, 0.72)
    mb.pyramid("M_EU_Snow", (-0.12, 0.42), 0.54, 0.21, 0.28, 0.30)
    mb.tree(0.20, 0.32, 0.12, 0.20, 0.075)


def export_fbx(obj, fbx_path):
    os.makedirs(os.path.dirname(fbx_path), exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=fbx_path, use_selection=True, global_scale=1.0,
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Y", axis_up="Z", use_mesh_modifiers=True,
        mesh_smooth_type="FACE", add_leaf_bones=False,
    )
    print(f"[EXPORTED] {fbx_path} ({os.path.getsize(fbx_path)} bytes)")


def render_grid_preview(specs, out_png):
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
    for idx, (name, fn) in enumerate(specs):
        r, c = idx // cols, idx % cols
        col = bpy.data.collections.new(name)
        scene.collection.children.link(col)
        mb = MB(col)
        fn(mb)
        obj = mb.finish(name)
        obj.location = Vector(((c - (cols - 1) * 0.5) * 2.0, ((rows - 1) * 0.5 - r) * 2.2, 0.0))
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

    cd = bpy.data.cameras.new("Cam")
    cd.type = "ORTHO"
    cd.ortho_scale = 13.8
    co = bpy.data.objects.new("Cam", cd)
    scene.collection.objects.link(co)
    co.location = Vector((0.0, -9.5, 9.2))
    co.rotation_euler = (Vector((0.0, 0.0, 0.5)) - co.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = co

    os.makedirs(os.path.dirname(out_png), exist_ok=True)
    scene.render.filepath = out_png
    bpy.ops.render.render(write_still=True)
    print(f"[PREVIEW] {out_png}")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    p = argparse.ArgumentParser()
    p.add_argument("--out", required=True)
    p.add_argument("--preview-dir", default="")
    args = p.parse_args(argv)

    specs = [
        ("SM_EU_01_Belgrad",   build_belgrad),
        ("SM_EU_03_Sofya",     build_sofya),
        ("SM_EU_06_Varsova",   build_varsova),
        ("SM_EU_08_Budapeste", build_budapeste),
        ("SM_EU_09_Prag",      build_prag),
        ("SM_EU_11_Lizbon",    build_lizbon),
        ("SM_EU_13_Barselona", build_barselona),
        ("SM_EU_14_Madrid",    build_madrid),
        ("SM_EU_18_Milano",    build_milano),
        ("SM_EU_21_Kopenhag",  build_kopenhag),
        ("SM_EU_23_Stockholm", build_stockholm),
        ("SM_EU_24_Oslo",      build_oslo),
        ("SM_EU_26_Viyana",    build_viyana),
        ("SM_EU_27_Munih",     build_munih),
        ("SM_EU_29_Berlin",    build_berlin),
        ("SM_EU_31_Bruksel",   build_bruksel),
        ("SM_EU_37_Zurih",     build_zurih),
    ]

    for name, fn in specs:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        col = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(col)
        mb = MB(col)
        fn(mb)
        obj = mb.finish(name)
        export_fbx(obj, os.path.join(args.out, f"{name}.fbx"))

    if args.preview_dir:
        render_grid_preview(specs[:12], os.path.join(args.preview_dir, "eu_sheet1.png"))
        render_grid_preview(specs[12:], os.path.join(args.preview_dir, "eu_sheet2.png"))


if __name__ == "__main__":
    main()
