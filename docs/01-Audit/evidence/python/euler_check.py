"""COD-02 evidence: compares the attitude composition used by both Python viewers
(rotate(yaw, z) -> rotate(pitch, y) -> rotate(roll, x), all with local=False, i.e. tr * T)
against the aerospace ZYX convention R = Rz(yaw) * Ry(pitch) * Rx(roll), using pyqtgraph itself."""
from pyqtgraph.Qt import QtGui
from pyqtgraph.Transform3D import Transform3D


def viewer(roll, pitch, yaw):
    t = Transform3D()
    for angle, axis in ((yaw, (0, 0, 1)), (pitch, (0, 1, 0)), (roll, (1, 0, 0))):
        tr = Transform3D()
        tr.rotate(angle, *axis)
        t = tr * t  # GLGraphicsItem.applyTransform(local=False)
    return t


def zyx(roll, pitch, yaw):
    t = Transform3D()
    t.rotate(yaw, 0, 0, 1)
    t.rotate(pitch, 0, 1, 0)
    t.rotate(roll, 1, 0, 0)
    return t


for r, p, y in [(0, 30, 0), (0, 30, 90), (20, 30, 90)]:
    nose = QtGui.QVector3D(1, 0, 0)
    a, b = viewer(r, p, y).map(nose), zyx(r, p, y).map(nose)
    print(f"roll={r:>3} pitch={p:>3} yaw={y:>3} | viewer nose=({a.x():+.3f},{a.y():+.3f},{a.z():+.3f})"
          f"  ZYX nose=({b.x():+.3f},{b.y():+.3f},{b.z():+.3f})")
