"""Exercise host preferences on private disposable HD images."""
from pathlib import Path
import subprocess
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'sdk'))
import furyfs2

with tempfile.TemporaryDirectory(prefix='FM16 setup ') as tmp:
    root=Path(tmp)
    furyfs2.create(root/'one','SYSTEM',1)
    furyfs2.create(root/'two','DATA',2)
    subprocess.run([sys.argv[1],root],check=True)
