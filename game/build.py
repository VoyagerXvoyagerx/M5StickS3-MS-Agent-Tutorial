"""Build Cat Mail from the repository root with Zig 0.14.1. No SDK downloads."""
import os
from base64 import b64encode
import subprocess
import sys
from tempfile import TemporaryDirectory
from pathlib import Path

root = Path(__file__).resolve().parent
os.chdir(root)
cc = [os.environ.get('ZIG', 'zig'), 'cc', '-x', 'c++', '-std=c++17', '-Os',
      '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics', '-nostdinc++',
      '-I', 'demo/adapters/include', '-I', 'firmware/CatMail']
exports = ['init','step','pixels','state','frame','camera','footY','fish','score']
Path('demo/public').mkdir(exist_ok=True)
with TemporaryDirectory() as tmp:
    wasm = Path(tmp) / 'catmail.wasm'
    subprocess.run(cc + ['-target', 'wasm32-wasi', '-mexec-model=reactor'] +
                   ['-Wl,--export=' + e for e in exports] +
                   ['demo/src/core.cpp', '-o', str(wasm)], check=True)
    # Some Studio builders check out LFS pointers instead of the binary.
    Path('demo/public/catmail.b64').write_bytes(b64encode(wasm.read_bytes()) + b'\n')
if '--test' in sys.argv:
    with TemporaryDirectory() as tmp:
        target = str(Path(tmp) / ('native.exe' if os.name == 'nt' else 'native'))
        subprocess.run(cc + ['tests/fidelity/native.cpp', '-o', target], check=True)
        subprocess.run(['node', 'tests/fidelity/check.mjs', target], check=True)
