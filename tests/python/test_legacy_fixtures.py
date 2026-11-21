"""Línea base de los datos del simulador que estaban versionados en build/Source_Py
(TC-REG-03). Se conservan byte a byte en tests/fixtures/legacy para las pruebas de
compatibilidad de la Etapa 3 (conversión de formatos heredados).
"""
import csv

from conftest import FIXTURES

RAW_HEADER = ("Latitud,Longitud,Fecha,HoraUTC,Segundos,Satélites,HDOP,Roll,Pitch,Yaw,"
              "Servo1,Servo2,Servo3,Servo4,AltDiff,Presion,Temperatura").split(",")
NUMERIC = [i for i in range(17) if i not in (2, 3)]


def _rows(name):
    with open(FIXTURES / "legacy" / name, newline="", encoding="utf-8") as f:
        return list(csv.reader(f))


def test_raw_fixture_has_header_and_1888_numeric_rows():
    rows = _rows("raw_telemetry.csv")
    assert rows[0] == RAW_HEADER
    data = rows[1:]
    assert len(data) == 1888
    assert all(len(r) == 17 for r in data)
    for r in data:
        for i in NUMERIC:
            float(r[i])


def test_processed_fixture_has_no_header_and_same_row_count():
    rows = _rows("processed_telemetry.csv")
    float(rows[0][0])   # la primera fila ya es un dato
    assert len(rows) == 1888
    assert all(len(r) == 17 for r in rows)
