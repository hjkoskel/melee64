#!/usr/bin/env python3
"""mksphere.py OUT: ORBIT's turning planet's geometry (game/orbsph64.h),
data/sphere64.h.

The sphere is SX x SY pixels (multicolour: a pixel 2 hires pixels wide;
the sprites doubled in height: 2 lines tall) in 3 x 2 multicolour
sprites (36 x 42 such pixels).  Its pixel (i, j) is UQM's
CreateSphereTiltMap's point (x, y) = its offset from the centre in
RADIUS (37) units, mapped onto the map (no tilt): newx = xadj + (multx
acos (-x / R) - xadj) / sin (ya), newy = multy ya, ya = acos (-y / R),
with SPHERE_SPAN_X = MAP_HEIGHT (75) columns over the face; the half
map's cell (newx / 2, newy / 2) (topo64.h topo_half: the map's even
cells).  A row's half row is its centre's (no tilt: the row's).

The tables:
  sph_hrow[SY]   each sphere row's half map row (game/orbtopo64.c keeps
                 those rows, one slot each);
  sph_b0[SY], sph_nb[SY]   the row's sprite bytes (0 .. 8, 4 pixels each,
                 across the 3 sprites of its sprite row) that hold its
                 pixels: the first, how many;
  sph_rowoff[SY] the row's first sprite byte's offset (192 sprite row +
                 3 line) in the buffer;
  sph_coloff[9]  a row's byte's offset from it (64 sprite + byte);
  sph_lon[]      each of those bytes' 4 pixels (left first), the rows in
                 order: the half map's column from the turn's (0 .. 37),
                 LON_NONE outside the sphere;
  sph_nx[36], sph_ny[SY]   a pixel's column's and row's offset from the
                 centre, 64 the rim (the light: game/orbsph64.c);
  sph_nz[65]     64 sqrt (1 - r) for r = k / 64 (r: the squared radius).
"""
import math
import sys

SX, SY = 35, 33                 # the sphere's pixels (36 x 42 the sprites')
R = 37                          # UQM's RADIUS
SPAN_X = 75                     # SPHERE_SPAN_X (MAP_HEIGHT)
MAP_H = 75
HW, HH = 121, 38                # topo64.h TOPO_HW, TOPO_HH
LON_NONE = 63
OX = (36 - SX) // 2             # the sphere's pixel 0 in the sprites'
OY = (42 - SY) // 2


def inside(i, j):
    u = (i - (SX - 1) / 2) / (SX / 2)
    v = (j - (SY - 1) / 2) / (SY / 2)
    return u * u + v * v < 1.0


def uqm_xy(i, j):
    """pixel (i, j): UQM's (x, y), RADIUS units"""
    return ((i - (SX - 1) / 2) * R / (SX / 2),
            (j - (SY - 1) / 2) * R / (SY / 2))


def lon_lat(x, y):
    """CreateSphereTiltMap (angle 0): the map's (newx, newy)"""
    multx = SPAN_X / math.pi
    multy = MAP_H / math.pi
    xadj = SPAN_X / 2.0
    rad = math.hypot(x, y)
    if rad >= R:
        s = (R - 0.1) / rad
        x, y = x * s, y * s
    xa = math.acos(max(-1.0, min(1.0, -x / R)))
    ya = math.acos(max(-1.0, min(1.0, -y / R)))
    newx = multx * xa
    newy = multy * ya
    if ya <= 0.05 or ya >= 3.1:
        newx = xadj
    else:
        newx = xadj + (newx - xadj) / math.sin(ya)
    newx = max(0.0, min(SPAN_X - 1.0, newx))
    newy = max(0.0, min(MAP_H - 1.0, newy))
    return newx, newy


def half(v, n):
    return max(0, min(n - 1, int(round(v / 2.0))))


def carr(name, data, typ="ph_u8", per=16):
    out = ["const %s %s[%d] = {" % (typ, name, len(data))]
    for k in range(0, len(data), per):
        out.append("    " + ", ".join(str(d) for d in data[k: k + per])
                   + ",")
    out.append("};")
    return out


def main():
    dst = sys.argv[1]
    hrow, b0, nb, rowoff, lon = [], [], [], [], []
    for j in range(SY):
        _, y = uqm_xy((SX - 1) / 2, j)
        _, ny = lon_lat(0.0, y)
        hrow.append(half(ny, HH))
        cols = [i for i in range(SX) if inside(i, j)]
        first, last = (cols[0] + OX) // 4, (cols[-1] + OX) // 4
        b0.append(first)
        nb.append(last - first + 1)
        sr, r = divmod(j + OY, 21)
        rowoff.append(192 * sr + 3 * r)
        for b in range(first, last + 1):
            for k in range(4):
                i = 4 * b + k - OX
                if 0 <= i < SX and inside(i, j):
                    nx, _ = lon_lat(*uqm_xy(i, j))
                    lon.append(half(nx, 38))
                else:
                    lon.append(LON_NONE)
    coloff = [64 * (b // 3) + b % 3 for b in range(9)]
    nxs = [int(round((4 * 0 + p - OX - (SX - 1) / 2) * 64 / (SX / 2)))
           for p in range(36)]
    nys = [int(round((j - (SY - 1) / 2) * 64 / (SY / 2))) for j in range(SY)]
    nz = [int(round(64 * math.sqrt(max(0.0, 1 - k / 64.0))))
          for k in range(65)]
    assert max(lon[k] for k in range(len(lon)) if lon[k] != LON_NONE) <= 37
    assert max(rowoff) < 256 and max(nb) <= 9

    out = ["/*",
           " *  sphere64.h - ORBIT's turning planet's geometry (made by",
           " *  tools/mksphere.py: see it; game/orbsph64.h uses it).",
           " */", "",
           "#ifndef SPHERE64_DATA_H", "#define SPHERE64_DATA_H", "",
           "#define SPH_SX %d" % SX,
           "#define SPH_SY %d" % SY,
           "#define SPH_OX %d" % OX,
           "#define SPH_OY %d" % OY,
           "#define SPH_LON_N %d    /* sph_lon's bytes */" % len(lon),
           "#define SPH_LON_NONE %d" % LON_NONE,
           "#define SPH_SPAN %d     /* the columns a row reads */"
           % (max(x for x in lon if x != LON_NONE) + 1),
           "",
           "/* (SPHERE64_HROW: sph_hrow alone, game/orbtopo64.c's) */",
           "#if defined (SPHERE64_DATA) || defined (SPHERE64_HROW)"]
    # (in order, the last the highest: game/orbtopo64.c's topo_h)
    assert hrow == sorted(hrow), "sph_hrow out of order"
    out += carr("sph_hrow", hrow)
    out += ["#else", "extern const ph_u8 sph_hrow[%d];" % SY, "#endif", "",
            "#ifdef SPHERE64_DATA"]
    out += carr("sph_b0", b0)
    out += carr("sph_nb", nb)
    out += carr("sph_rowoff", rowoff)
    out += carr("sph_coloff", coloff)
    out += carr("sph_lon", lon)
    out += carr("sph_nx", nxs, "ph_s8")
    out += carr("sph_ny", nys, "ph_s8")
    out += carr("sph_nz", nz)
    out += ["#else"]
    for n, a, t in (("sph_b0", b0, "ph_u8"),
                    ("sph_nb", nb, "ph_u8"), ("sph_rowoff", rowoff, "ph_u8"),
                    ("sph_coloff", coloff, "ph_u8"), ("sph_lon", lon, "ph_u8"),
                    ("sph_nx", nxs, "ph_s8"), ("sph_ny", nys, "ph_s8"),
                    ("sph_nz", nz, "ph_u8")):
        out.append("extern const %s %s[%d];" % (t, n, len(a)))
    out += ["#endif", "", "#endif", ""]
    with open(dst, "w") as f:
        f.write("\n".join(out))
    print("mksphere: %d x %d pixels, %d in the sphere, %d table bytes; "
          "half rows %s" % (SX, SY, sum(1 for x in lon if x != LON_NONE),
                            len(lon), hrow))


if __name__ == "__main__":
    main()
