"""Orden de rotaciones de los visores 3D — Etapa 1, COD-02.

Código bajo prueba: on_attitude_update del visor compartido, ejecutado sobre un GLGraphicsItem real
de pyqtgraph (sin ventana ni contexto OpenGL).

En la Etapa 0 se fijó el defecto: con local=False la composición era Rx·Ry·Rz
(con yaw 90° el pitch se veía como roll). Ahora la orientación del modelo debe
coincidir con la matriz de referencia ZYX, R = Rz(yaw)·Ry(pitch)·Rx(roll), con
tolerancia 1e-3 (criterio de aceptación de COD-02).
"""
import math
from types import SimpleNamespace

import pytest

from conftest import REPO, import_from_path, load_function

pytest.importorskip("pyqtgraph")
pytest.importorskip("OpenGL")
# WebEngine se importa antes de crear la QApplication; si no, esta prueba fallaba al ejecutarse sola.
pytest.importorskip("PyQt6.QtWebEngineWidgets")
from pyqtgraph.opengl.GLGraphicsItem import GLGraphicsItem  # noqa: E402
from pyqtgraph.Qt import QtGui  # noqa: E402

VIEWER = REPO / "Source_Py" / "client_viewer.py"
ANGLES = [(0, 30, 0), (0, 30, 90), (20, 30, 90), (-45, 10, 270), (170, -60, 33)]


class _Label:
    def setText(self, text):
        self.text = text


def viewer_matrix(source, roll, pitch, yaw):
    on_attitude_update = load_function(source, "on_attitude_update", {})
    me = SimpleNamespace(mesh_item=GLGraphicsItem(), lbl_att=_Label(),
                         software_attitude=SimpleNamespace(set_transform=lambda _: None))
    on_attitude_update(me, roll, pitch, yaw)
    t = me.mesh_item.transform()
    cols = [t.map(QtGui.QVector3D(*axis)) for axis in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
    return [[c.x(), c.y(), c.z()] for c in cols]


def zyx_reference(roll, pitch, yaw):
    """Columnas de Rz(yaw)·Ry(pitch)·Rx(roll), calculadas a mano (sin pyqtgraph)."""
    r, p, y = (math.radians(a) for a in (roll, pitch, yaw))
    cr, sr, cp, sp, cy, sy = math.cos(r), math.sin(r), math.cos(p), math.sin(p), math.cos(y), math.sin(y)
    m = [[cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr],
         [sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr],
         [-sp, cp * sr, cp * cr]]
    return [[m[row][col] for row in range(3)] for col in range(3)]


@pytest.mark.parametrize("angles", ANGLES)
def test_orientation_matches_zyx_reference(angles):
    got = viewer_matrix(VIEWER, *angles)
    want = zyx_reference(*angles)
    for g_col, w_col in zip(got, want):
        assert g_col == pytest.approx(w_col, abs=1e-3)


# El caso medido en la auditoría: con yaw 90° y pitch 30° el morro debe bajar.
def test_nose_points_down_with_pitch_after_yaw():
    nose = viewer_matrix(VIEWER, 0, 30, 90)[0]
    assert nose == pytest.approx([0.0, 0.866, -0.5], abs=1e-3)


def test_software_renderer_draws_and_rotates_the_same_mesh(monkeypatch):
    import numpy as np
    from PyQt6.QtGui import QMatrix4x4
    from PyQt6.QtWidgets import QApplication
    from attitude_render import SoftwareAttitudeView

    monkeypatch.setenv("QT_QPA_PLATFORM", "offscreen")
    app = QApplication.instance() or QApplication([])
    widget = SoftwareAttitudeView()
    widget.resize(320, 240)
    widget.set_model(np.array(((0, 0, 30), (-15, 6, -20), (12, -5, -20))),
                     np.array(((0, 1, 2),)))
    app.processEvents()
    assert not widget.grab().isNull()
    before = widget.grab().toImage()
    rotation = QMatrix4x4()
    rotation.rotate(60, 1, 0, 0)
    widget.set_transform(rotation)
    after = widget.grab().toImage()
    assert after != before


def test_attitude_panel_uses_software_when_opengl_reports_failure(monkeypatch, tmp_path):
    from PyQt6.QtWidgets import QApplication

    monkeypatch.setenv("QT_QPA_PLATFORM", "offscreen")
    app = QApplication.instance() or QApplication([])
    viewer = import_from_path("attitude_software_panel", VIEWER)
    monkeypatch.setattr(viewer.SensorClientWindow, "_client_worker", lambda *_: None)
    warnings = []
    monkeypatch.setattr(viewer, "_report_warning", warnings.append)
    window = viewer.SensorClientWindow(attitude_only=True, stl_fixed_path=str(tmp_path / "ausente.stl"))
    window.view3d.renderFailed.emit("Error de OpenGL")
    app.processEvents()
    assert window.attitude_stack.currentWidget() is window.software_attitude
    assert any("renderizado por software" in warning for warning in warnings)
