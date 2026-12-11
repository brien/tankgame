"""Verify mandatory enemy assets fail explicitly, without altering runtime files.
Usage: python3 check-missing-models.py NATIVE_FIXTURE OUTPUT_JSON
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
results = []
with tempfile.TemporaryDirectory(prefix='tankgame-missing-enemy-') as temporary:
    stage = Path(temporary)
    for path in (root / 'runtime').iterdir():
        if path.name != 'models':
            (stage / path.name).symlink_to(path, target_is_directory=path.is_dir())
    shutil.copytree(root / 'runtime/models', stage / 'models')
    for part in ('body', 'barrel', 'turret'):
        model = stage / f'models/enemy-{part}.glb'
        original = model.read_bytes()
        model.unlink()
        result = subprocess.run([str(Path(sys.argv[1]).resolve()), str(stage / 'unused')],
                                cwd=stage, env=dict(os.environ, SDL_AUDIODRIVER='dummy'),
                                text=True, capture_output=True, timeout=30)
        assert result.returncode == 3, result
        assert f"models/enemy-{part}.glb" in result.stdout, result.stdout
        assert 'cannot open file' in result.stdout, result.stdout
        results.append({'missing_model': model.name, 'exit_code': result.returncode,
                        'diagnostic': result.stdout.strip()})
        model.write_bytes(original)
Path(sys.argv[2]).write_text(json.dumps(results, indent=2) + '\n')
