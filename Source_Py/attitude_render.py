"""Renderizado de la misma malla de actitud con OpenGL o QPainter."""

import numpy as np
from OpenGL.error import Error as OpenGlError
import pyqtgraph.opengl as gl
from PyQt6.QtCore import QLineF, QPointF, QTimer, pyqtSignal
from PyQt6.QtGui import QColor, QPainter, QPen
from PyQt6.QtWidgets import QWidget


class AttitudeOpenGlView(gl.GLViewWidget):
    renderFailed = pyqtSignal(str)

    def __init__(self):
        super().__init__()
        self._failed = False

    def initializeGL(self):
        try:
            super().initializeGL()
        except (OpenGlError, RuntimeError) as exc:
            self._fail(exc)

    def paintGL(self, *args, **kwargs):
        if not self._failed:
            try:
                super().paintGL(*args, **kwargs)
            except (OpenGlError, RuntimeError) as exc:
                self._fail(exc)

    def _fail(self, error):
        if not self._failed:
            self._failed = True
            self.renderFailed.emit(str(error))


class SoftwareAttitudeView(QWidget):
    """Proyecta las aristas del STL en una vista oblicua a 15 fps como máximo."""

    # Base ortogonal de una cámara a 45° de azimut y 30° de elevación.
    PROJECTION = np.array(((0.7071, -0.7071, 0), (0.3536, 0.3536, -0.8660)))

    def __init__(self):
        super().__init__()
        self.setAccessibleName("Modelo de actitud con renderizado por software")
        self._vertices = np.empty((0, 3))
        self._edges = np.empty((0, 2), dtype=int)
        self._rotation = np.eye(3)
        self._redraw = QTimer(self)
        self._redraw.setSingleShot(True)
        self._redraw.setInterval(67)
        self._redraw.timeout.connect(self.update)

    def set_model(self, vertices, faces):
        self._vertices = vertices
        edges = np.concatenate((faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]))
        edges = np.unique(np.sort(edges, axis=1), axis=0)
        # Un STL importado puede tener muchas más aristas que el modelo incluido.
        self._edges = edges[::max(1, (len(edges) + 15999) // 16000)]
        self.update()

    def set_transform(self, matrix):
        self._rotation = np.asarray(matrix.copyDataTo()).reshape(4, 4)[:3, :3]
        if self.isVisible() and not self._redraw.isActive():
            self._redraw.start()

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.fillRect(self.rect(), QColor("#101822"))
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        center = np.array((self.width() / 2, self.height() / 2))
        scale = min(self.width(), self.height()) / 130
        for label, direction, color in zip("XYZ", np.eye(3), ("#ef817c", "#81d0a6", "#83b6ff")):
            delta = self.PROJECTION @ direction * (45 * scale)
            painter.setPen(QColor(color))
            painter.drawLine(QPointF(*(center - delta)), QPointF(*(center + delta)))
            painter.drawText(QPointF(*(center + delta)), label)
        points = self._vertices @ self._rotation.T @ self.PROJECTION.T * scale + center
        painter.setPen(QPen(QColor("#e6edf3"), 1))
        if len(self._edges):
            painter.drawLines([QLineF(*points[a], *points[b]) for a, b in self._edges])
        painter.drawText(10, 20, "Renderizado por software")
