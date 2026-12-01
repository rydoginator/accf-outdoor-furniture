"""Repository paths for tests run directly, independent of working directory."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'src'
QC = ROOT / 'qc'
for directory in (ROOT, SOURCE, QC):
    sys.path.insert(0, str(directory))
