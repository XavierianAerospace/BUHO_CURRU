"""Entrada histórica para abrir solo la vista de actitud."""

from pathlib import Path
import sys


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Source_Py"))
    from client_viewer import main

    sys.exit(main(attitude_only=True))
