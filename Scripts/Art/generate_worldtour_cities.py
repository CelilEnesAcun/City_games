"""Generate stylized low-poly World Tour 3D city landmark FBX assets for City Games (Issue #36).

Cities (matching Issue #34 concepts v1 & Issue #30 / PR #33 tile IDs):
  - #19 Istanbul : Galata Tower + Bosphorus Suspension Bridge + hillside terracotta houses + water strip
  - #32 Paris    : Eiffel Tower + Arc de Triomphe + Haussmann townhouse + plaza trees
  - #34 Londra   : Big Ben (Elizabeth Tower) + Tower Bridge + slate-blue perimeter plinth stripe

Convention:
  - Built in meters (1.0 BU = 100 cm in Unreal Engine).
  - Pivot at bottom-center (0, 0, 0), min Z = 0.0.
  - Plinth footprint: 1.52 m along Y (parallel to board edge) x 0.74 m along X (perpendicular to edge), height 0.12 m.
  - Front faces +X (Yaw=0 on Edge 3 faces inward; Yaw=180 on Edge 1 faces inward).
  - Total height: ~1.40 - 1.55 m (140 - 155 cm in UE).
  - Target triangles: ~3,000 - 7,500 tris per landmark.
"""

import argparse
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector


# ---------------------------------------------------------------------------
# Color & Material Helpers
# ---------------------------------------------------------------------------

def srgb_to_linear(c):
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def hex_to_rgba(hex_str, alpha=1.0):
    h = hex_str.lstrip("#")
    r = srgb_to_linear(int(h[0:2], 16) / 255.0)
    g = srgb_to_linear(int(h[2:4], 16) / 255.0)
    b = srgb_to_linear(int(h[4:6], 16) / 255.0)
    return (r, g, b, alpha)


def make_material(name, hex_color, roughness=0.75, metallic=0.0, spec=0.5):
    if name in bpy.data.materials:
        mat = bpy.data.materials[name]
    else:
        mat = bpy.data.materials.new(name=name)
        mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = mat.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    rgba = hex_to_rgba(hex_color)
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = float(roughness)
    bsdf.inputs["Metallic"].default_value = float(metallic)
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = float(spec)
    mat.diffuse_color = rgba
    mat.roughness = float(roughness)
    mat.metallic = float(metallic)
    return mat


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


# ---------------------------------------------------------------------------
# BMesh Geometry Primitives
# ---------------------------------------------------------------------------

def new_part_obj(name, bm, mat, col):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    col.objects.link(obj)
    return obj


def add_box(bm, center, size, rot_z=0.0, rot_y=0.0, rot_x=0.0):
    sx, sy, sz = size
    mat = Matrix.Translation(Vector(center))
    if rot_z != 0.0:
        mat = mat @ Matrix.Rotation(rot_z, 4, "Z")
    if rot_y != 0.0:
        mat = mat @ Matrix.Rotation(rot_y, 4, "Y")
    if rot_x != 0.0:
        mat = mat @ Matrix.Rotation(rot_x, 4, "X")
    mat = mat @ Matrix.Diagonal((sx, sy, sz, 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat)


def add_cylinder(bm, center, r_bottom, r_top, height, segs=20, rot_z=0.0, rot_y=0.0, rot_x=0.0):
    mat = Matrix.Translation(Vector(center))
    if rot_z != 0.0:
        mat = mat @ Matrix.Rotation(rot_z, 4, "Z")
    if rot_y != 0.0:
        mat = mat @ Matrix.Rotation(rot_y, 4, "Y")
    if rot_x != 0.0:
        mat = mat @ Matrix.Rotation(rot_x, 4, "X")
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r_bottom,
        radius2=r_top,
        depth=height,
        matrix=mat,
    )


def add_beam(bm, p0, p1, thickness_a, thickness_b=None):
    """Add a rectangular beam connecting 3D points p0 and p1."""
    if thickness_b is None:
        thickness_b = thickness_a
    v0 = Vector(p0)
    v1 = Vector(p1)
    delta = v1 - v0
    length = delta.length
    if length < 1e-6:
        return
    mid = (v0 + v1) * 0.5
    z_axis = delta.normalized()
    up_ref = Vector((0, 0, 1)) if abs(z_axis.z) < 0.92 else Vector((1, 0, 0))
    x_axis = up_ref.cross(z_axis).normalized()
    y_axis = z_axis.cross(x_axis).normalized()
    rot = Matrix((
        (x_axis.x, y_axis.x, z_axis.x, 0.0),
        (x_axis.y, y_axis.y, z_axis.y, 0.0),
        (x_axis.z, y_axis.z, z_axis.z, 0.0),
        (0.0, 0.0, 0.0, 1.0),
    ))
    mat = Matrix.Translation(mid) @ rot @ Matrix.Diagonal((thickness_a, thickness_b, length, 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat)


def add_sphere(bm, center, radius, u_segs=10, v_segs=8, scale=(1.0, 1.0, 1.0)):
    mat = Matrix.Translation(Vector(center)) @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1.0))
    bmesh.ops.create_uvsphere(bm, u_segments=u_segs, v_segments=v_segs, radius=radius, matrix=mat)


def add_prism_roof(bm, center, width_x, length_y, height, ridge_along_y=True, rot_z=0.0):
    """Pitched gable roof centered on XY, resting at center.z - height/2."""
    cx, cy, cz = center
    hx, hy, hz = width_x * 0.5, length_y * 0.5, height * 0.5
    if ridge_along_y:
        pts = [
            Vector((-hx, -hy, -hz)),
            Vector((hx, -hy, -hz)),
            Vector((hx, hy, -hz)),
            Vector((-hx, hy, -hz)),
            Vector((0.0, -hy, hz)),
            Vector((0.0, hy, hz)),
        ]
        faces_idx = [(0, 3, 2, 1), (0, 1, 4), (2, 3, 5), (0, 4, 5, 3), (1, 2, 5, 4)]
    else:
        pts = [
            Vector((-hx, -hy, -hz)),
            Vector((hx, -hy, -hz)),
            Vector((hx, hy, -hz)),
            Vector((-hx, hy, -hz)),
            Vector((-hx, 0.0, hz)),
            Vector((hx, 0.0, hz)),
        ]
        faces_idx = [(0, 3, 2, 1), (0, 4, 3), (1, 2, 5), (0, 1, 5, 4), (3, 4, 5, 2)]
    xf = Matrix.Translation(Vector((cx, cy, cz))) @ Matrix.Rotation(rot_z, 4, "Z")
    verts = [bm.verts.new(xf @ p) for p in pts]
    for f in faces_idx:
        bm.faces.new([verts[i] for i in f])


def add_pyramid_cap(bm, center, base_x, base_y, height, rot_z=0.0):
    cx, cy, cz = center
    hx, hy, hz = base_x * 0.5, base_y * 0.5, height * 0.5
    pts = [
        Vector((-hx, -hy, -hz)),
        Vector((hx, -hy, -hz)),
        Vector((hx, hy, -hz)),
        Vector((-hx, hy, -hz)),
        Vector((0.0, 0.0, hz)),
    ]
    xf = Matrix.Translation(Vector((cx, cy, cz))) @ Matrix.Rotation(rot_z, 4, "Z")
    verts = [bm.verts.new(xf @ p) for p in pts]
    for f in [(0, 3, 2, 1), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)]:
        bm.faces.new([verts[i] for i in f])


def add_arch_opening_wall(bm, center, depth_x, span_y, total_h, arch_w, arch_spring_z, arch_r, segs=10):
    """Build a solid wall block facing +X with a true semicircular arched passage pierced along X."""
    cx, cy, cz = center
    hx = depth_x * 0.5
    hy = span_y * 0.5
    ah = arch_w * 0.5
    # Left & right piers up to arch springing
    pier_w = hy - ah
    if pier_w > 1e-4 and arch_spring_z > 1e-4:
        add_box(bm, (cx, cy - ah - pier_w * 0.5, cz + arch_spring_z * 0.5), (depth_x, pier_w, arch_spring_z))
        add_box(bm, (cx, cy + ah + pier_w * 0.5, cz + arch_spring_z * 0.5), (depth_x, pier_w, arch_spring_z))
    # Spandrel segments between springing height and crown top (arch_spring_z + arch_r)
    crown_z = arch_spring_z + arch_r
    for i in range(segs):
        a0 = math.pi * (i / segs)
        a1 = math.pi * ((i + 1) / segs)
        y0 = math.cos(a0) * arch_r
        z0 = arch_spring_z + math.sin(a0) * arch_r
        y1 = math.cos(a1) * arch_r
        z1 = arch_spring_z + math.sin(a1) * arch_r
        # Quadrangle from arch curve to outer wall top edge
        pts_front = [
            Vector((cx + hx, cy + y0, cz + z0)),
            Vector((cx + hx, cy + y1, cz + z1)),
            Vector((cx + hx, cy + y1, cz + crown_z)),
            Vector((cx + hx, cy + y0, cz + crown_z)),
        ]
        pts_back = [
            Vector((cx - hx, cy + y0, cz + z0)),
            Vector((cx - hx, cy + y1, cz + z1)),
            Vector((cx - hx, cy + y1, cz + crown_z)),
            Vector((cx - hx, cy + y0, cz + crown_z)),
        ]
        vf = [bm.verts.new(p) for p in pts_front]
        vb = [bm.verts.new(p) for p in pts_back]
        bm.faces.new(vf)
        bm.faces.new(list(reversed(vb)))
        bm.faces.new([vf[0], vb[0], vb[1], vf[1]])  # inner soffit
        bm.faces.new([vf[2], vb[2], vb[3], vf[3]])  # top edge
    # Side wedges flanking the arch curve
    if pier_w > 1e-4:
        add_box(bm, (cx, cy - ah - pier_w * 0.5, cz + arch_spring_z + arch_r * 0.5), (depth_x, pier_w, arch_r))
        add_box(bm, (cx, cy + ah + pier_w * 0.5, cz + arch_spring_z + arch_r * 0.5), (depth_x, pier_w, arch_r))
    # Upper attic above crown
    top_h = total_h - crown_z
    if top_h > 1e-4:
        add_box(bm, (cx, cy, cz + crown_z + top_h * 0.5), (depth_x, span_y, top_h))


def create_rounded_plinth(name, width_x, length_y, height, mat, col, corner_r=0.09, segs=6):
    """Create a beveled rounded-rectangle ceramic plinth sitting on Z=0..height."""
    bm = bmesh.new()
    hx = width_x * 0.5 - corner_r
    hy = length_y * 0.5 - corner_r
    corners = [
        (hx, hy, 0.0, math.pi * 0.5),
        (-hx, hy, math.pi * 0.5, math.pi),
        (-hx, -hy, math.pi, math.pi * 1.5),
        (hx, -hy, math.pi * 1.5, math.pi * 2.0),
    ]
    ring = []
    for cx, cy, a0, a1 in corners:
        for i in range(segs):
            a = a0 + (a1 - a0) * (i / segs)
            ring.append((cx + math.cos(a) * corner_r, cy + math.sin(a) * corner_r))

    def add_scaled_ring(z, inset):
        verts = []
        for x, y in ring:
            sx = (width_x * 0.5 - inset) / (width_x * 0.5)
            sy = (length_y * 0.5 - inset) / (length_y * 0.5)
            verts.append(bm.verts.new((x * sx, y * sy, z)))
        return verts

    r0 = add_scaled_ring(0.0, 0.012)
    r1 = add_scaled_ring(0.018, 0.0)
    r2 = add_scaled_ring(height - 0.022, 0.0)
    r3 = add_scaled_ring(height, 0.020)

    n = len(ring)
    for ra, rb in [(r0, r1), (r1, r2), (r2, r3)]:
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([ra[i], ra[j], rb[j], rb[i]])
    bm.faces.new(list(reversed(r0)))
    bm.faces.new(r3)
    return new_part_obj(name, bm, mat, col)


def add_rounded_band(bm, width_x, length_y, z0, z1, corner_r=0.09, out_pad=0.005, segs=6):
    hx = width_x * 0.5 - corner_r
    hy = length_y * 0.5 - corner_r
    corners = [
        (hx, hy, 0.0, math.pi * 0.5),
        (-hx, hy, math.pi * 0.5, math.pi),
        (-hx, -hy, math.pi, math.pi * 1.5),
        (hx, -hy, math.pi * 1.5, math.pi * 2.0),
    ]
    ring = []
    for cx, cy, a0, a1 in corners:
        for i in range(segs):
            a = a0 + (a1 - a0) * (i / segs)
            ring.append((cx + math.cos(a) * (corner_r + out_pad), cy + math.sin(a) * (corner_r + out_pad)))
    vb = [bm.verts.new((x, y, z0)) for x, y in ring]
    vt = [bm.verts.new((x, y, z1)) for x, y in ring]
    n = len(ring)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([vb[i], vb[j], vt[j], vt[i]])
    bm.faces.new(list(reversed(vb)))
    bm.faces.new(vt)


# ---------------------------------------------------------------------------
# City 1: #19 Istanbul (Galata Tower + Bosphorus Bridge + Terracotta Houses)
# ---------------------------------------------------------------------------

def build_istanbul(col):
    m_stone = make_material("M_Ist_Limestone", "#D9C7A7", roughness=0.78)
    m_wall = make_material("M_Ist_HouseWall", "#E2D4BC", roughness=0.76)
    m_roof_terra = make_material("M_Ist_Terracotta", "#C85A3A", roughness=0.68)
    m_roof_teal = make_material("M_Ist_GalataRoof", "#4A6B6E", roughness=0.55)
    m_water = make_material("M_Ist_Bosphorus", "#4C9EB0", roughness=0.14, metallic=0.06, spec=0.85)
    m_gold = make_material("M_Ist_BronzeGold", "#B59B72", roughness=0.36, metallic=0.72)
    m_dark = make_material("M_Ist_WindowDark", "#2C3238", roughness=0.35, metallic=0.10)

    plinth_h = 0.12
    create_rounded_plinth("Ist_Plinth", 0.74, 1.52, plinth_h, m_stone, col, corner_r=0.095)

    # Turquoise Bosphorus water strip along front (+X)
    bm_water = bmesh.new()
    add_box(bm_water, (0.20, 0.0, plinth_h + 0.004), (0.22, 1.30, 0.012))
    new_part_obj("Ist_Water", bm_water, m_water, col)

    # Retaining terrace / curved hillside behind the channel
    bm_stone = bmesh.new()
    bm_dark = bmesh.new()
    bm_wall = bmesh.new()
    bm_terra = bmesh.new()
    bm_teal = bmesh.new()
    bm_gold = bmesh.new()

    add_box(bm_stone, (-0.11, -0.05, plinth_h + 0.03), (0.44, 1.24, 0.06))
    # Galata Tower base podium (left of center, Y < 0)
    gx, gy = -0.10, -0.18
    podium_top = plinth_h + 0.11
    add_cylinder(bm_stone, (gx, gy, plinth_h + 0.055), 0.19, 0.175, 0.11, segs=24)
    add_cylinder(bm_stone, (gx, gy, podium_top + 0.02), 0.16, 0.155, 0.04, segs=24)

    # Tapered limestone tower shaft
    shaft_h = 0.62
    shaft_bot = podium_top + 0.04
    shaft_top = shaft_bot + shaft_h
    add_cylinder(bm_stone, (gx, gy, shaft_bot + shaft_h * 0.5), 0.132, 0.118, shaft_h, segs=24)

    # Horizontal string courses
    for frac in (0.22, 0.52, 0.78, 0.90):
        r = 0.132 + (0.118 - 0.132) * frac + 0.010
        add_cylinder(bm_stone, (gx, gy, shaft_bot + shaft_h * frac), r, r, 0.018, segs=24)

    # Arched window rings on Galata shaft (dark recesses + slender stone piers)
    for ring_z, n_win, win_h, win_w, r_off in [
        (shaft_bot + 0.16, 8, 0.062, 0.024, 0.121),
        (shaft_bot + 0.36, 10, 0.068, 0.026, 0.116),
        (shaft_bot + 0.55, 12, 0.088, 0.028, 0.112),
    ]:
        for k in range(n_win):
            ang = 2.0 * math.pi * (k / n_win)
            wx = gx + math.cos(ang) * r_off
            wy = gy + math.sin(ang) * r_off
            add_box(bm_dark, (wx, wy, ring_z), (0.016, win_w, win_h), rot_z=ang)
            add_sphere(bm_dark, (wx, wy, ring_z + win_h * 0.5), win_w * 0.45, u_segs=6, v_segs=4, scale=(0.35, 1.0, 1.0))

    # Observation balcony cornice + parapet pillars
    balc_z = shaft_top + 0.018
    add_cylinder(bm_stone, (gx, gy, balc_z), 0.122, 0.156, 0.036, segs=24)
    add_cylinder(bm_stone, (gx, gy, balc_z + 0.034), 0.156, 0.156, 0.032, segs=24)
    for k in range(16):
        ang = 2.0 * math.pi * (k / 16)
        add_box(bm_stone, (gx + math.cos(ang) * 0.146, gy + math.sin(ang) * 0.146, balc_z + 0.062), (0.016, 0.016, 0.032), rot_z=ang)
    add_cylinder(bm_stone, (gx, gy, balc_z + 0.080), 0.152, 0.152, 0.012, segs=24)

    # Upper arcade drum
    drum_z = balc_z + 0.120
    add_cylinder(bm_stone, (gx, gy, drum_z), 0.112, 0.106, 0.10, segs=20)
    for k in range(12):
        ang = 2.0 * math.pi * (k / 12)
        add_box(bm_dark, (gx + math.cos(ang) * 0.108, gy + math.sin(ang) * 0.108, drum_z), (0.020, 0.024, 0.056), rot_z=ang)

    # Conical slate-teal Galata roof + dormers + golden finial spire
    cone_base = drum_z + 0.050
    cone_h = 0.285
    add_cylinder(bm_teal, (gx, gy, cone_base + cone_h * 0.5), 0.130, 0.012, cone_h, segs=20)
    add_cylinder(bm_teal, (gx, gy, cone_base + 0.008), 0.136, 0.130, 0.022, segs=20)
    for k in range(6):
        ang = 2.0 * math.pi * (k / 6)
        dx = gx + math.cos(ang) * 0.095
        dy = gy + math.sin(ang) * 0.095
        add_box(bm_stone, (dx, dy, cone_base + 0.055), (0.030, 0.026, 0.036), rot_z=ang)
        add_pyramid_cap(bm_teal, (dx, dy, cone_base + 0.082), 0.036, 0.032, 0.026, rot_z=ang)

    spire_base = cone_base + cone_h
    add_cylinder(bm_gold, (gx, gy, spire_base + 0.085), 0.013, 0.002, 0.17, segs=12)
    add_sphere(bm_gold, (gx, gy, spire_base + 0.030), 0.020, u_segs=8, v_segs=6)
    add_sphere(bm_gold, (gx, gy, spire_base + 0.082), 0.012, u_segs=8, v_segs=6)

    # Hillside stepped Beyoglu houses around Galata Tower (14 houses)
    houses = [
        (-0.22, -0.56, 0.10, 0.10, 0.14, 0.08, True),
        (-0.10, -0.58, 0.11, 0.11, 0.18, 0.07, False),
        (0.01, -0.52, 0.10, 0.10, 0.12, 0.07, True),
        (-0.24, -0.40, 0.11, 0.10, 0.17, 0.08, True),
        (-0.01, -0.40, 0.10, 0.09, 0.15, 0.07, False),
        (-0.25, -0.24, 0.11, 0.11, 0.16, 0.08, True),
        (-0.24, -0.06, 0.11, 0.11, 0.19, 0.08, False),
        (-0.22, 0.11, 0.11, 0.10, 0.16, 0.08, True),
        (-0.10, 0.08, 0.10, 0.10, 0.14, 0.07, False),
        (0.02, 0.02, 0.09, 0.09, 0.11, 0.06, True),
        (-0.22, 0.28, 0.11, 0.11, 0.18, 0.08, True),
        (-0.08, 0.26, 0.10, 0.10, 0.15, 0.07, False),
        (-0.21, 0.45, 0.10, 0.10, 0.14, 0.07, True),
        (-0.07, 0.44, 0.10, 0.11, 0.13, 0.07, False),
    ]
    base_z = plinth_h + 0.055
    for hx, hy, sx, sy, sh, rot_d, along_y in houses:
        rz = math.radians(rot_d)
        add_box(bm_wall, (hx, hy, base_z + sh * 0.5), (sx, sy, sh), rot_z=rz)
        add_prism_roof(bm_terra, (hx, hy, base_z + sh + 0.028), sx + 0.016, sy + 0.016, 0.056, ridge_along_y=along_y, rot_z=rz)
        # Tiny front window dots facing +X
        for row_f in (0.35, 0.72):
            for wy_off in (-sy * 0.22, sy * 0.22):
                add_box(bm_dark, (hx + sx * 0.49, hy + wy_off, base_z + sh * row_f), (0.012, 0.018, 0.024), rot_z=rz)

    # Bosphorus Suspension Bridge (right-front spanning the turquoise water strip)
    bx = 0.20
    by_t1, by_t2 = 0.14, 0.52
    deck_z = plinth_h + 0.105
    tower_top = plinth_h + 0.415
    leg_dx = 0.058

    # Deck from hillside abutment across water
    add_box(bm_gold, (bx, (by_t1 + by_t2) * 0.5, deck_z), (0.088, 0.60, 0.022))
    # Anchor abutments
    add_box(bm_stone, (bx, 0.03, plinth_h + 0.055), (0.11, 0.07, 0.11))
    add_box(bm_stone, (bx, 0.61, plinth_h + 0.055), (0.11, 0.07, 0.11))

    for ty in (by_t1, by_t2):
        add_box(bm_stone, (bx, ty, plinth_h + 0.035), (0.15, 0.052, 0.07))
        for side in (-1.0, 1.0):
            add_beam(bm_gold, (bx + side * leg_dx, ty, plinth_h + 0.05), (bx + side * (leg_dx * 0.78), ty, tower_top), 0.020, 0.022)
        for cz in (deck_z + 0.02, plinth_h + 0.24, tower_top - 0.015):
            add_box(bm_gold, (bx, ty, cz), (leg_dx * 1.9, 0.018, 0.020))

    # Main parabolic cables + vertical hanger rods
    def cable_z(y):
        if by_t1 <= y <= by_t2:
            t = (y - (by_t1 + by_t2) * 0.5) / ((by_t2 - by_t1) * 0.5)
            return deck_z + 0.035 + (tower_top - deck_z - 0.035) * (t * t)
        elif y < by_t1:
            t = (y - 0.04) / (by_t1 - 0.04)
            return deck_z + (tower_top - deck_z) * max(0.0, t)
        else:
            t = (0.60 - y) / (0.60 - by_t2)
            return deck_z + (tower_top - deck_z) * max(0.0, t)

    ys = [0.04 + 0.56 * (i / 14.0) for i in range(15)]
    for side in (-1.0, 1.0):
        ox = bx + side * (leg_dx * 0.78)
        for i in range(len(ys) - 1):
            add_beam(bm_gold, (ox, ys[i], cable_z(ys[i])), (ox, ys[i + 1], cable_z(ys[i + 1])), 0.0085, 0.0085)
        for y in ys[1:-1]:
            cz = cable_z(y)
            if cz - deck_z > 0.025:
                add_beam(bm_gold, (ox, y, deck_z), (ox, y, cz), 0.0045, 0.0045)

    new_part_obj("Ist_Stone", bm_stone, m_stone, col)
    new_part_obj("Ist_Walls", bm_wall, m_wall, col)
    new_part_obj("Ist_Terracotta", bm_terra, m_roof_terra, col)
    new_part_obj("Ist_GalataRoof", bm_teal, m_roof_teal, col)
    new_part_obj("Ist_GoldBridge", bm_gold, m_gold, col)
    new_part_obj("Ist_DarkWindows", bm_dark, m_dark, col)


# ---------------------------------------------------------------------------
# City 2: #32 Paris (Eiffel Tower + Arc de Triomphe + Haussmann + Trees)
# ---------------------------------------------------------------------------

def build_paris(col):
    m_plinth = make_material("M_Par_Plinth", "#E0D5BE", roughness=0.78)
    m_iron = make_material("M_Par_EiffelBronze", "#A17B4F", roughness=0.40, metallic=0.68)
    m_cream = make_material("M_Par_Haussmann", "#E6DEC8", roughness=0.78)
    m_zinc = make_material("M_Par_ZincRoof", "#5D6B78", roughness=0.45, metallic=0.35)
    m_tree = make_material("M_Par_Foliage", "#5D8247", roughness=0.82)
    m_trunk = make_material("M_Par_Bark", "#634C38", roughness=0.88)
    m_dark = make_material("M_Par_WindowDark", "#2A323A", roughness=0.25, metallic=0.15)

    plinth_h = 0.12
    create_rounded_plinth("Par_Plinth", 0.74, 1.52, plinth_h, m_plinth, col, corner_r=0.095)

    bm_iron = bmesh.new()
    bm_cream = bmesh.new()
    bm_zinc = bmesh.new()
    bm_tree = bmesh.new()
    bm_trunk = bmesh.new()
    bm_dark = bmesh.new()

    # Eiffel Tower (left side of plinth)
    ex, ey = 0.0, -0.34
    base_z = plinth_h
    total_h = 1.40

    def eiffel_half_width(t):
        # Smooth inward parabolic/exponential Eiffel silhouette
        return 0.255 * ((1.0 - t) ** 1.65) + 0.022

    n_tiers = 7
    tier_ts = [0.0, 0.18, 0.27, 0.43, 0.56, 0.72, 0.85, 0.93]
    corners_sign = [(-1, -1), (1, -1), (1, 1), (-1, 1)]

    # Corner stone pads
    w0 = eiffel_half_width(0.0)
    for sx, sy in corners_sign:
        add_box(bm_cream, (ex + sx * w0, ey + sy * w0, base_z + 0.020), (0.105, 0.105, 0.040))

    # 4 sweeping legs + horizontal braces + diagonal X-braces
    for ti in range(len(tier_ts) - 1):
        t0, t1 = tier_ts[ti], tier_ts[ti + 1]
        z0 = base_z + 0.03 + t0 * (total_h * 0.90)
        z1 = base_z + 0.03 + t1 * (total_h * 0.90)
        hw0 = eiffel_half_width(t0)
        hw1 = eiffel_half_width(t1)
        leg_thick = 0.056 * (1.0 - 0.65 * t0)
        brace_thick = 0.015 * (1.0 - 0.45 * t0)

        pts0 = [Vector((ex + sx * hw0, ey + sy * hw0, z0)) for sx, sy in corners_sign]
        pts1 = [Vector((ex + sx * hw1, ey + sy * hw1, z1)) for sx, sy in corners_sign]

        for i in range(4):
            add_beam(bm_iron, pts0[i], pts1[i], leg_thick, leg_thick)
            j = (i + 1) % 4
            add_beam(bm_iron, pts1[i], pts1[j], brace_thick, brace_thick)
            # Crisp diagonal X bracing on each face
            if ti >= 1:
                add_beam(bm_iron, pts0[i], pts1[j], brace_thick * 0.72, brace_thick * 0.72)
                add_beam(bm_iron, pts0[j], pts1[i], brace_thick * 0.72, brace_thick * 0.72)

    # Decorative semicircular base arches on all 4 sides of Eiffel Tower
    arch_z_top = base_z + 0.255
    arch_hw = eiffel_half_width(0.08)
    for face_i in range(4):
        c0 = corners_sign[face_i]
        c1 = corners_sign[(face_i + 1) % 4]
        segs = 8
        for s in range(segs):
            u0 = s / segs
            u1 = (s + 1) / segs
            a0 = math.pi * u0
            a1 = math.pi * u1
            p0 = Vector((
                ex + (c0[0] + (c1[0] - c0[0]) * u0) * arch_hw,
                ey + (c0[1] + (c1[1] - c0[1]) * u0) * arch_hw,
                base_z + 0.075 + math.sin(a0) * 0.145,
            ))
            p1 = Vector((
                ex + (c0[0] + (c1[0] - c0[0]) * u1) * arch_hw,
                ey + (c0[1] + (c1[1] - c0[1]) * u1) * arch_hw,
                base_z + 0.075 + math.sin(a1) * 0.145,
            ))
            add_beam(bm_iron, p0, p1, 0.022, 0.024)

    # 1st & 2nd cantilevered observation platforms + top cupola & spire
    p1_z = base_z + 0.03 + 0.27 * (total_h * 0.90)
    p1_w = eiffel_half_width(0.27) * 2.0 + 0.065
    add_box(bm_iron, (ex, ey, p1_z), (p1_w, p1_w, 0.044))
    add_box(bm_iron, (ex, ey, p1_z + 0.028), (p1_w + 0.018, p1_w + 0.018, 0.018))

    p2_z = base_z + 0.03 + 0.56 * (total_h * 0.90)
    p2_w = eiffel_half_width(0.56) * 2.0 + 0.052
    add_box(bm_iron, (ex, ey, p2_z), (p2_w, p2_w, 0.038))
    add_box(bm_iron, (ex, ey, p2_z + 0.024), (p2_w + 0.014, p2_w + 0.014, 0.016))

    p3_z = base_z + 0.03 + 0.93 * (total_h * 0.90)
    add_box(bm_iron, (ex, ey, p3_z), (0.088, 0.088, 0.034))
    add_cylinder(bm_iron, (ex, ey, p3_z + 0.052), 0.038, 0.020, 0.075, segs=12)
    add_sphere(bm_iron, (ex, ey, p3_z + 0.095), 0.022, u_segs=8, v_segs=6)
    add_cylinder(bm_iron, (ex, ey, p3_z + 0.165), 0.010, 0.002, 0.14, segs=8)

    # Arc de Triomphe (back-right, Y = +0.34, X = -0.14)
    ax, ay = -0.14, 0.34
    arc_h = 0.52
    add_arch_opening_wall(bm_cream, (ax, ay, base_z), depth_x=0.20, span_y=0.44, total_h=arc_h, arch_w=0.17, arch_spring_z=0.22, arch_r=0.085, segs=10)
    # Molded cornice, attic parapet, relief pilasters
    add_box(bm_cream, (ax, ay, base_z + 0.375), (0.235, 0.475, 0.032))
    add_box(bm_cream, (ax, ay, base_z + arc_h + 0.012), (0.228, 0.468, 0.026))
    for py_off in (-0.155, 0.155):
        add_box(bm_cream, (ax + 0.105, ay + py_off, base_z + 0.16), (0.024, 0.068, 0.16))
        add_box(bm_cream, (ax - 0.105, ay + py_off, base_z + 0.16), (0.024, 0.068, 0.16))
    # Subtle attic coffer blocks
    for i in range(5):
        add_box(bm_cream, (ax + 0.106, ay - 0.15 + i * 0.075, base_z + 0.455), (0.014, 0.044, 0.056))

    # Haussmann townhouse (front-right, X = +0.16, Y = +0.36)
    hx, hy = 0.16, 0.36
    hw, hl, hh = 0.22, 0.28, 0.28
    add_box(bm_cream, (hx, hy, base_z + hh * 0.5), (hw, hl, hh))
    # String courses
    for fz in (0.10, 0.20, 0.28):
        add_box(bm_cream, (hx, hy, base_z + fz), (hw + 0.016, hl + 0.016, 0.014))
    # Mansard zinc-slate roof
    add_cylinder(bm_zinc, (hx, hy, base_z + hh + 0.055), 0.175, 0.132, 0.11, segs=4, rot_z=math.pi * 0.25)
    # Dormers and dark Haussmann windows
    for rz in (0.06, 0.15, 0.24):
        for wy in (-0.085, 0.0, 0.085):
            add_box(bm_dark, (hx + hw * 0.50, hy + wy, base_z + rz), (0.014, 0.036, 0.054))
            add_box(bm_dark, (hx - hw * 0.50, hy + wy, base_z + rz), (0.014, 0.036, 0.054))
        for wx in (-0.055, 0.055):
            add_box(bm_dark, (hx + wx, hy + hl * 0.50, base_z + rz), (0.036, 0.014, 0.054))
            add_box(bm_dark, (hx + wx, hy - hl * 0.50, base_z + rz), (0.036, 0.014, 0.054))
    # Tiny roof dormers
    for wy in (-0.068, 0.068):
        add_box(bm_cream, (hx + 0.095, hy + wy, base_z + hh + 0.050), (0.038, 0.038, 0.048))
        add_box(bm_dark, (hx + 0.114, hy + wy, base_z + hh + 0.048), (0.008, 0.022, 0.032))

    # Stylized Paris park trees flanking Eiffel & Arc
    trees = [
        (-0.24, -0.62, 0.062, 0.11),
        (0.22, -0.61, 0.052, 0.095),
        (-0.24, 0.02, 0.060, 0.11),
        (0.24, 0.06, 0.054, 0.10),
        (-0.22, 0.62, 0.056, 0.105),
    ]
    for tx, ty, tr, th in trees:
        add_cylinder(bm_trunk, (tx, ty, base_z + th * 0.42), 0.013, 0.010, th * 0.84, segs=6)
        add_sphere(bm_tree, (tx, ty, base_z + th * 0.92), tr, u_segs=8, v_segs=6, scale=(1.0, 1.0, 0.88))

    new_part_obj("Par_EiffelIron", bm_iron, m_iron, col)
    new_part_obj("Par_CreamStone", bm_cream, m_cream, col)
    new_part_obj("Par_ZincRoof", bm_zinc, m_zinc, col)
    new_part_obj("Par_Trees", bm_tree, m_tree, col)
    new_part_obj("Par_Trunks", bm_trunk, m_trunk, col)
    new_part_obj("Par_DarkWindows", bm_dark, m_dark, col)


# ---------------------------------------------------------------------------
# City 3: #34 Londra (Big Ben + Tower Bridge + Slate-Blue Plinth Stripe)
# ---------------------------------------------------------------------------

def build_londra(col):
    m_plinth = make_material("M_Lon_Plinth", "#CFC2AB", roughness=0.80)
    m_stone = make_material("M_Lon_GothicStone", "#C9B38C", roughness=0.80)
    m_slate = make_material("M_Lon_SlateBlue", "#4E6268", roughness=0.52, metallic=0.25)
    m_red = make_material("M_Lon_Crimson", "#B83B32", roughness=0.60)
    m_gold = make_material("M_Lon_BrassGold", "#C8A44B", roughness=0.30, metallic=0.82)
    m_dial = make_material("M_Lon_ClockDial", "#F2ECE0", roughness=0.65)
    m_dark = make_material("M_Lon_WindowDark", "#2A3036", roughness=0.32)

    plinth_h = 0.12
    create_rounded_plinth("Lon_Plinth", 0.74, 1.52, plinth_h, m_plinth, col, corner_r=0.095)

    bm_stone = bmesh.new()
    bm_slate = bmesh.new()
    bm_red = bmesh.new()
    bm_gold = bmesh.new()
    bm_dial = bmesh.new()
    bm_dark = bmesh.new()

    # Signature slate-blue horizontal band wrapping around Londra plinth
    add_rounded_band(bm_slate, 0.74, 1.52, 0.044, 0.078, corner_r=0.095, out_pad=0.004)

    base_z = plinth_h

    # --- Big Ben / Elizabeth Tower (left side) ---
    bx, by = 0.0, -0.49
    tw = 0.255
    shaft_h = 0.72
    # Stepped base
    add_box(bm_stone, (bx, by, base_z + 0.03), (tw + 0.04, tw + 0.04, 0.06))
    add_box(bm_stone, (bx, by, base_z + shaft_h * 0.5), (tw, tw, shaft_h))
    # Gothic vertical ribs & crimson accent bands
    for sx in (-1, 1):
        for sy in (-1, 1):
            add_box(bm_stone, (bx + sx * tw * 0.50, by + sy * tw * 0.50, base_z + shaft_h * 0.5), (0.036, 0.036, shaft_h))
    for bz in (0.18, 0.36, 0.54, 0.70):
        add_box(bm_red, (bx, by, base_z + bz), (tw + 0.022, tw + 0.022, 0.024))
    # Narrow Gothic shaft windows
    for fz in (0.27, 0.45, 0.62):
        for off in (-0.055, 0.0, 0.055):
            add_box(bm_dark, (bx + tw * 0.505, by + off, base_z + fz), (0.012, 0.022, 0.078))
            add_box(bm_dark, (bx - tw * 0.505, by + off, base_z + fz), (0.012, 0.022, 0.078))
            add_box(bm_dark, (bx + off, by + tw * 0.505, base_z + fz), (0.022, 0.012, 0.078))
            add_box(bm_dark, (bx + off, by - tw * 0.505, base_z + fz), (0.022, 0.012, 0.078))

    # Clock stage (slightly wider belfry block with crimson frame + gold bezels + clock dials)
    clock_h = 0.255
    clock_w = 0.285
    clock_bot = base_z + shaft_h
    clock_mid = clock_bot + clock_h * 0.5
    add_box(bm_stone, (bx, by, clock_mid), (clock_w, clock_w, clock_h))
    add_box(bm_red, (bx, by, clock_bot + 0.014), (clock_w + 0.024, clock_w + 0.024, 0.024))
    add_box(bm_red, (bx, by, clock_bot + clock_h - 0.014), (clock_w + 0.024, clock_w + 0.024, 0.024))
    for sx in (-1, 1):
        for sy in (-1, 1):
            add_box(bm_red, (bx + sx * clock_w * 0.50, by + sy * clock_w * 0.50, clock_mid), (0.028, 0.028, clock_h))

    # 4 clock dials facing +X, -X, +Y, -Y
    dial_r = 0.082
    for ang, dx, dy, is_x in [
        (0.0, clock_w * 0.512, 0.0, True),
        (math.pi, -clock_w * 0.512, 0.0, True),
        (math.pi * 0.5, 0.0, clock_w * 0.512, False),
        (-math.pi * 0.5, 0.0, -clock_w * 0.512, False),
    ]:
        if is_x:
            add_cylinder(bm_gold, (bx + dx, by, clock_mid), dial_r + 0.014, dial_r + 0.014, 0.020, segs=18, rot_y=math.pi * 0.5)
            add_cylinder(bm_dial, (bx + dx * 1.045, by, clock_mid), dial_r, dial_r, 0.014, segs=18, rot_y=math.pi * 0.5)
            # Clock hands
            sx = 1.0 if dx > 0 else -1.0
            add_beam(bm_dark, (bx + dx * 1.11, by, clock_mid), (bx + dx * 1.11, by, clock_mid + dial_r * 0.68), 0.010, 0.010)
            add_beam(bm_dark, (bx + dx * 1.11, by, clock_mid), (bx + dx * 1.11, by + sx * dial_r * 0.45, clock_mid - dial_r * 0.25), 0.010, 0.010)
        else:
            add_cylinder(bm_gold, (bx, by + dy, clock_mid), dial_r + 0.014, dial_r + 0.014, 0.020, segs=18, rot_x=math.pi * 0.5)
            add_cylinder(bm_dial, (bx, by + dy * 1.045, clock_mid), dial_r, dial_r, 0.014, segs=18, rot_x=math.pi * 0.5)
            sy = 1.0 if dy > 0 else -1.0
            add_beam(bm_dark, (bx, by + dy * 1.11, clock_mid), (bx, by + dy * 1.11, clock_mid + dial_r * 0.68), 0.010, 0.010)
            add_beam(bm_dark, (bx, by + dy * 1.11, clock_mid), (bx + sy * dial_r * 0.45, by + dy * 1.11, clock_mid - dial_r * 0.25), 0.010, 0.010)

    # Steep slate roof + belfry lantern + sharp spire + gold finial
    roof_bot = clock_bot + clock_h
    add_cylinder(bm_slate, (bx, by, roof_bot + 0.085), 0.205, 0.100, 0.17, segs=4, rot_z=math.pi * 0.25)
    add_box(bm_stone, (bx, by, roof_bot + 0.205), (0.125, 0.125, 0.075))
    add_box(bm_dark, (bx, by, roof_bot + 0.205), (0.132, 0.056, 0.044))
    add_box(bm_dark, (bx, by, roof_bot + 0.205), (0.056, 0.132, 0.044))
    add_pyramid_cap(bm_slate, (bx, by, roof_bot + 0.345), 0.142, 0.142, 0.215)
    add_cylinder(bm_gold, (bx, by, roof_bot + 0.480), 0.012, 0.002, 0.085, segs=10)
    add_sphere(bm_gold, (bx, by, roof_bot + 0.455), 0.018, u_segs=8, v_segs=6)

    # --- Tower Bridge (right side) ---
    ty1, ty2 = 0.09, 0.50
    t_mid = (ty1 + ty2) * 0.5
    tb_w = 0.175
    tb_d = 0.165
    tower_h = 0.56
    for ty in (ty1, ty2):
        # Pier base
        add_box(bm_stone, (bx, ty, base_z + 0.045), (tb_w + 0.05, tb_d + 0.05, 0.09))
        # Main Gothic sandstone tower
        add_box(bm_stone, (bx, ty, base_z + 0.09 + tower_h * 0.5), (tb_w, tb_d, tower_h))
        # Dark arched roadway portal
        add_box(bm_dark, (bx, ty, base_z + 0.16), (tb_w + 0.012, 0.085, 0.13))
        # Crimson bands
        for rz in (0.24, 0.42, 0.60):
            add_box(bm_red, (bx, ty, base_z + rz), (tb_w + 0.018, tb_d + 0.018, 0.020))
        # Central steep slate roof + gold finial
        roof_z = base_z + 0.09 + tower_h
        add_pyramid_cap(bm_slate, (bx, ty, roof_z + 0.095), tb_w + 0.012, tb_d + 0.012, 0.19)
        add_cylinder(bm_gold, (bx, ty, roof_z + 0.21), 0.008, 0.002, 0.05, segs=8)
        # 4 corner octagonal turrets
        for sx in (-1, 1):
            for sy in (-1, 1):
                tx = bx + sx * tb_w * 0.49
                tty = ty + sy * tb_d * 0.49
                add_cylinder(bm_stone, (tx, tty, roof_z - 0.08), 0.026, 0.026, 0.18, segs=8)
                add_cylinder(bm_slate, (tx, tty, roof_z + 0.055), 0.032, 0.004, 0.095, segs=8)

    # Twin high-level steel-blue pedestrian walkways
    walk_z = base_z + 0.50
    for wx in (-0.048, 0.048):
        add_box(bm_slate, (bx + wx, t_mid, walk_z), (0.034, ty2 - ty1 - 0.04, 0.036))

    # Lower roadway deck spanning between towers and beyond to bridge abutments
    deck_z = base_z + 0.115
    add_box(bm_slate, (bx, t_mid, deck_z), (0.14, 0.80, 0.028))
    # Outer stone anchor piers
    add_box(bm_stone, (bx, -0.10, base_z + 0.06), (0.16, 0.06, 0.12))
    add_box(bm_stone, (bx, 0.67, base_z + 0.06), (0.16, 0.06, 0.12))

    # Curved steel-blue suspension chains sweeping down to outer piers
    for side in (-1.0, 1.0):
        cx = bx + side * 0.068
        # Left span (ty1 -> -0.10)
        for s in range(6):
            u0, u1 = s / 6.0, (s + 1) / 6.0
            p0 = (cx, ty1 - u0 * 0.19, base_z + 0.44 - (u0 ** 0.65) * 0.30)
            p1 = (cx, ty1 - u1 * 0.19, base_z + 0.44 - (u1 ** 0.65) * 0.30)
            add_beam(bm_slate, p0, p1, 0.016, 0.016)
        # Right span (ty2 -> 0.67)
        for s in range(6):
            u0, u1 = s / 6.0, (s + 1) / 6.0
            p0 = (cx, ty2 + u0 * 0.17, base_z + 0.44 - (u0 ** 0.65) * 0.30)
            p1 = (cx, ty2 + u1 * 0.17, base_z + 0.44 - (u1 ** 0.65) * 0.30)
            add_beam(bm_slate, p0, p1, 0.016, 0.016)

    new_part_obj("Lon_Stone", bm_stone, m_stone, col)
    new_part_obj("Lon_SlateBlue", bm_slate, m_slate, col)
    new_part_obj("Lon_Crimson", bm_red, m_red, col)
    new_part_obj("Lon_BrassGold", bm_gold, m_gold, col)
    new_part_obj("Lon_ClockDials", bm_dial, m_dial, col)
    new_part_obj("Lon_DarkWindows", bm_dark, m_dark, col)


# ---------------------------------------------------------------------------
# Join, Normalize, Export FBX & Render Previews
# ---------------------------------------------------------------------------

def finalize_and_join(col, name):
    objs = list(col.objects)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    joined = bpy.context.view_layer.objects.active
    joined.name = name
    joined.data.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)

    # Shift so bottom-center rests cleanly at Z = 0.0
    xs = [v.co.x for v in joined.data.vertices]
    ys = [v.co.y for v in joined.data.vertices]
    zs = [v.co.z for v in joined.data.vertices]
    min_z = min(zs)
    for v in joined.data.vertices:
        v.co.z -= min_z
    joined.data.update()

    # Count evaluated triangles
    deps = bpy.context.evaluated_depsgraph_get()
    eval_obj = joined.evaluated_get(deps)
    mesh = eval_obj.to_mesh()
    mesh.calc_loop_triangles()
    tri_count = len(mesh.loop_triangles)
    vert_count = len(mesh.vertices)
    eval_obj.to_mesh_clear()

    dims = (max(xs) - min(xs), max(ys) - min(ys), max(zs) - min_z)
    print(f"[EXPORT_STATS] {name}: verts={vert_count} tris={tri_count} dims_m=({dims[0]:.3f}, {dims[1]:.3f}, {dims[2]:.3f}) dims_cm=({dims[0]*100:.1f}, {dims[1]*100:.1f}, {dims[2]*100:.1f})")
    return joined


def render_previews(obj, preview_dir, prefix):
    os.makedirs(preview_dir, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720
    scene.render.image_settings.file_format = "PNG"

    # Studio neutral #E8EDF2 background
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = hex_to_rgba("#E8EDF2")
        bg.inputs["Strength"].default_value = 0.85

    # Key + fill sun lights
    key_data = bpy.data.lights.new("KeySun", type="SUN")
    key_data.energy = 3.2
    key_obj = bpy.data.objects.new("KeySun", key_data)
    key_obj.rotation_euler = (math.radians(48), math.radians(15), math.radians(-38))
    scene.collection.objects.link(key_obj)

    fill_data = bpy.data.lights.new("FillSun", type="SUN")
    fill_data.energy = 1.2
    fill_obj = bpy.data.objects.new("FillSun", fill_data)
    fill_obj.rotation_euler = (math.radians(65), math.radians(-10), math.radians(135))
    scene.collection.objects.link(fill_obj)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 45.0
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    target = Vector((0.0, 0.0, 0.72))
    views = [
        ("34view", Vector((2.75, -2.05, 1.65))),
        ("front", Vector((3.00, 0.0, 0.90))),
        ("top", Vector((0.25, 0.0, 3.10))),
    ]
    for vname, loc in views:
        cam_obj.location = loc
        direction = target - loc
        cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        out_path = os.path.join(preview_dir, f"{prefix}_{vname}.png")
        scene.render.filepath = out_path
        bpy.ops.render.render(write_still=True)


def build_and_export(name, builder_fn, out_dir, preview_dir):
    clear_scene()
    col = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(col)
    builder_fn(col)
    obj = finalize_and_join(col, name)

    os.makedirs(out_dir, exist_ok=True)
    fbx_path = os.path.join(out_dir, f"{name}.fbx")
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
    if preview_dir:
        render_previews(obj, preview_dir, name)


def main():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    else:
        argv = []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True)
    parser.add_argument("--preview-dir", default="")
    args = parser.parse_args(argv)

    specs = [
        ("SM_City_19_Istanbul", build_istanbul),
        ("SM_City_32_Paris", build_paris),
        ("SM_City_34_Londra", build_londra),
    ]
    for name, fn in specs:
        build_and_export(name, fn, args.out, args.preview_dir)


if __name__ == "__main__":
    main()
