"""Caracterización del orden de rotaciones de los visores 3D (COD-02).

Código bajo prueba: on_attitude_update de Source_Py/client_viewer.py y de
Source_Files/PyWindow/client_viewer.py, ejecutado sobre un GLGraphicsItem real
de pyqtgraph (sin ventana ni contexto OpenGL).

Los visores aplican yaw, pitch y roll con local=False, es decir T = Rx·Ry·Rz:
el yaw se aplica primero. La convención aeroespacial ZYX es R = Rz·Ry·Rx. Con un
solo eje coinciden; combinados no (con yaw 90° el pitch se ve como roll).
"""
from types import SimpleNamespace

import pytest

from conftest import REPO, load_function

pytest.importorskip("pyqtgraph")
pytest.importorskip("OpenGL")
from pyqtgraph.opengl.GLGraphicsItem import GLGraphicsItem  # noqa: E402
from pyqtgraph.Qt import QtGui  # noqa: E402
from pyqtgraph.Transform3D import Transform3D  # noqa: E402

VIEWERS = {
    "Source_Py/client_viewer.py": REPO / "Source_Py" / "client_viewer.py",
    "PyWindow/client_viewer.py": REPO / "Source_Files" / "PyWindow" / "client_viewer.py",
}


class _Label:
    def setText(self, text):
        self.text = text


def _rounded(v):
    return (round(v.x(), 3) + 0.0, round(v.y(), 3) + 0.0, round(v.z(), 3) + 0.0)


def viewer_nose(source, roll, pitch, yaw):
    on_attitude_update = load_function(source, "on_attitude_update", {})
    me = SimpleNamespace(mesh_item=GLGraphicsItem(), lbl_att=_Label())
    on_attitude_update(me, roll, pitch, yaw)
    return _rounded(me.mesh_item.transform().map(QtGui.QVector3D(1, 0, 0)))


def zyx_nose(roll, pitch, yaw):
    t = Transform3D()
    t.rotate(yaw, 0, 0, 1)
    t.rotate(pitch, 0, 1, 0)
    t.rotate(roll, 1, 0, 0)
    return _rounded(t.map(QtGui.QVector3D(1, 0, 0)))


@pytest.mark.parametrize("viewer", VIEWERS)
def test_single_axis_rotation_matches_zyx(viewer):
    assert viewer_nose(VIEWERS[viewer], 0, 30, 0) == zyx_nose(0, 30, 0) == (0.866, 0.0, -0.5)


@pytest.mark.parametrize("viewer", VIEWERS)
def test_combined_rotation_uses_reversed_order(viewer):
    assert zyx_nose(0, 30, 90) == (0.0, 0.866, -0.5)
    assert viewer_nose(VIEWERS[viewer], 0, 30, 90) == (0.0, 1.0, 0.0)
