"""Generate the three editable low-poly OBJ character meshes.

Coordinates are world tiles for x/y and world heights for z. Faces are triangles.
"""

from pathlib import Path


def box(vertices, faces, x0, y0, z0, x1, y1, z1):
    base = len(vertices) + 1
    vertices.extend([
        (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
        (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
    ])
    for a, b, c, d in [
        (1, 2, 3, 4), (5, 8, 7, 6), (1, 5, 6, 2),
        (2, 6, 7, 3), (3, 7, 8, 4), (4, 8, 5, 1),
    ]:
        faces.extend([(base + a - 1, base + b - 1, base + c - 1),
                      (base + a - 1, base + c - 1, base + d - 1)])


def make(name, parts):
    vertices, faces = [], []
    for bounds in parts:
        box(vertices, faces, *bounds)
    lines = [f"# {name}: original low-poly mesh for the quarter-view RPG", "o " + name]
    lines.extend(f"v {x:.3f} {y:.3f} {z:.3f}" for x, y, z in vertices)
    lines.extend(f"f {a} {b} {c}" for a, b, c in faces)
    (Path(__file__).parent / f"{name}.obj").write_text("\n".join(lines) + "\n", encoding="ascii")


survivor = [
    (-.12, -.11, 0, -.02, .1, .38), (.02, -.11, 0, .12, .1, .38),
    (-.22, -.12, .35, .22, .12, 1.05),
    (-.30, -.13, .80, -.20, .13, .99), (.20, -.13, .80, .30, .13, .99),
    (-.09, -.11, 1.04, .09, .11, 1.16),
    (-.18, -.17, 1.14, .18, .17, 1.46),
    (-.23, -.19, 1.39, .23, .19, 1.53),
    (-.31, -.08, .45, -.22, .08, .81), (.22, -.08, .45, .31, .08, .81),
]

warden = survivor + [
    (-.27, -.16, .42, .27, .16, 1.04),
    (-.34, -.20, .94, -.18, .20, 1.13), (.18, -.20, .94, .34, .20, 1.13),
    (-.29, -.25, 1.40, .29, .25, 1.58),
    (.18, -.11, .73, .73, -.03, .84),
    (.70, -.12, .70, .92, -.02, .87),
    (-.18, .13, .64, .18, .33, 1.04),
]

infected = [
    (-.12, -.12, 0, -.02, .10, .39), (.04, -.10, 0, .16, .12, .38),
    (-.23, -.13, .36, .18, .13, 1.00),
    (-.34, -.10, .48, -.24, .08, .99), (.18, -.09, .48, .31, .09, .98),
    (-.12, -.10, 1.00, .10, .12, 1.10),
    (-.19, -.16, 1.10, .17, .16, 1.41),
    (-.17, -.17, 1.36, .17, .17, 1.46),
]

make("survivor", survivor)
make("warden", warden)
make("infected", infected)
