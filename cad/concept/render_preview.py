"""Render a quick preview PNG of the assembled TR-BLU3 body from the STL parts."""
import os
import numpy as np
import trimesh
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

HERE = os.path.dirname(os.path.abspath(__file__))
COLORS = {"pod_left": "#3b3f46", "pod_right": "#3b3f46", "chassis_tray": "#59606b",
          "torso": "#2f6fb5", "neck": "#8a9099", "head": "#3d86d1", "antenna": "#d9d9d9"}

meshes = {n: trimesh.load(os.path.join(HERE, "stl", n + ".stl")) for n in COLORS}
light = np.array([-0.4, -0.7, 0.8]); light /= np.linalg.norm(light)


def draw(ax, elev, azim):
    for name, m in meshes.items():
        tri = m.triangles
        shade = 0.45 + 0.55 * np.clip(m.face_normals @ light, 0, 1)
        base = np.array(matplotlib.colors.to_rgb(COLORS[name]))
        fc = np.clip(base[None, :] * shade[:, None], 0, 1)
        ax.add_collection3d(Poly3DCollection(tri, facecolors=fc, edgecolors="none"))
    ax.set_xlim(-130, 130); ax.set_ylim(-130, 130); ax.set_zlim(0, 260)
    ax.set_box_aspect((260, 260, 260))
    ax.view_init(elev=elev, azim=azim)
    ax.set_axis_off()


views = [("Front 3/4", 18, -52), ("Front", 4, -90), ("Side", 4, 0), ("Back 3/4", 18, 130)]
fig = plt.figure(figsize=(16, 9), dpi=110)
for i, (title, el, az) in enumerate(views):
    ax = fig.add_subplot(1, 4, i + 1, projection="3d")
    draw(ax, el, az)
    ax.set_title(title, fontsize=12)
fig.suptitle("TR-BLU3 body, first concept (assumed sizes in mm: 210 wide, 175 long, 305 tall with antenna)", fontsize=13)
fig.tight_layout()
fig.savefig(os.path.join(HERE, "preview.png"), facecolor="white")
print("saved preview.png")
