"""Documentación ↔ código (Etapa 7; criterio: revisión cruzada sin discrepancias).

- tools/check_docs.py: lo que citan los Markdown existe (enlaces, anclas, rutas,
  claves de configuración, variables de entorno, presets y pruebas).
- Los documentos generados están al día con su fuente.
- La guía de solución de problemas cubre cada origen de aviso del código.
"""
import importlib.util
import re
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]


def tool(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_documents_only_cite_what_exists(capsys):
    assert tool("check_docs").main([]) == 0, capsys.readouterr().out


@pytest.mark.parametrize("generator", ["gen_config_doc", "gen_design_system", "gen_class_index", "gen_pending"])
def test_generated_documents_are_up_to_date(generator, capsys):
    assert tool(generator).main(["--check"]) == 0, capsys.readouterr().out


def notification_sources():
    sources = set()
    for path in (ROOT / "Source_Files").glob("*.cpp"):
        text = path.read_text(encoding="utf-8")
        for m in re.finditer(r"(?:notifications\(\)|m_notifications|m_center)->post\(\s*Theme::Level::\w+,\s*(?:tr\(|QCoreApplication::translate\(\"\w+\", )?\"([^\"]+)\"", text):
            sources.add(m.group(1))
    return sources


def test_troubleshooting_covers_every_notification_source():
    sources = notification_sources()
    assert len(sources) >= 7   # Reproducción, Exportación, Telemetría, Puerto serie, Almacenamiento, Configuración, Proceso externo
    guide = (ROOT / "docs" / "10-Maintenance" / "Troubleshooting.md").read_text(encoding="utf-8")
    rows = {line.split("|")[1].strip() for line in guide.splitlines() if line.startswith("| ") and line.count("|") > 5}
    missing = sorted(s for s in sources if s not in rows)
    assert not missing, f"Orígenes de aviso sin apartado en Troubleshooting.md: {missing}"
