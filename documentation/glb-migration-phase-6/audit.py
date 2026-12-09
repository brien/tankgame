"""Audit Phase 6 runtime isolation and unchanged migration assets; run at repo root."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
baseline = '0daa2db458bc4617067d22a9fd4ea4a1e2bd28b5'
legacy = root / 'tools/model-export/legacy'
forbidden = re.compile(r'igtl_QGLMesh|igtl_qmesh|LegacyGsmMesh|LegacyEnemyGeometry|'
                       r'CreateEnemy(?:Body|Barrel|Turret)|CreateItemFallback|'
                       r'Tank(?:Body|Turret)(?:Edges|Extruded)|LoadGSM|SaveOBJ|LoadOBJ|'
                       r'\.(?:gsm|obj)\b')
source_hits = []
for directory in ('src', 'tests', 'web'):
    for path in (root / directory).rglob('*'):
        if path.is_file() and path.suffix in ('.h', '.cpp', '.json', '.txt', '.html'):
            if forbidden.search(path.read_text()):
                source_hits.append(str(path.relative_to(root)))
assert not source_hits, source_hits
tracked = set(subprocess.check_output(['git', 'ls-files', 'runtime'], cwd=root, text=True).splitlines())
local_legacy_assets = [str(p.relative_to(root)) for p in (root / 'runtime').rglob('*')
                       if p.suffix.lower() in ('.gsm', '.obj')]
legacy_assets = sorted(p for p in local_legacy_assets if p in tracked)
assert not legacy_assets, legacy_assets
assets = {}
for path in sorted((root / 'runtime/models').glob('*.glb')):
    original = subprocess.check_output(['git', 'show', baseline + ':' + str(path.relative_to(root))], cwd=root)
    assert path.read_bytes() == original, path
    assets[path.name] = hashlib.sha256(original).hexdigest()
provenance = json.loads((legacy / 'gsm-source-hashes.json').read_text())
for original, sha in provenance['sha256'].items():
    data = subprocess.check_output(['git', 'show', baseline + ':' + original], cwd=root)
    assert hashlib.sha256(data).hexdigest() == sha
    if original.endswith('.gsm'):
        assert (legacy / Path(original).name).read_bytes() == data
original = subprocess.check_output(['git', 'show', baseline + ':src/igtl_qmesh.cpp'], cwd=root).decode()
methods = original[original.index('bool igtl_QGLMesh::LoadGSM'):original.index('//Regenerates facets')]
methods += original[original.index('Geometry igtl_QGLMesh::CreateTriangleGeometry'):original.index('Geometry igtl_QGLMesh::CreateTriangleColoredGeometry')]
methods = '\n'.join(line.rstrip() for line in methods.replace('igtl_QGLMesh', 'LegacyGsmMesh').splitlines()) + '\n'
assert (legacy / 'GsmGeometry.cpp').read_text().rstrip().endswith(methods.rstrip())
symbols = subprocess.check_output(['nm', '-C', str(root / 'runtime/tankgame-linux')], text=True)
assert not forbidden.search(symbols)
for build in ('build', 'build-browser'):
    link_dir = root / build / 'src/CMakeFiles/tankgame-linux.dir'
    for path in [link_dir / 'link.txt', *link_dir.glob('*.rsp')]:
        assert not forbidden.search(path.read_text()), path
        assert 'tools/model-export' not in path.read_text(), path
browser_js = (root / 'runtime/tankgame-linux.js').read_text()
assert not re.search(r'\.gsm\b|\.obj\b|tools/model-export', browser_js)
for name in assets:
    assert '/models/' + name in browser_js, name
report = dict(baseline=baseline, runtime_source_hits=source_hits, runtime_legacy_assets=legacy_assets,
              ignored_local_legacy_assets=sorted(set(local_legacy_assets) - tracked),
              legacy_symbols=False, offline_linkage=False, browser_legacy_preloads=False,
              snapshot_methods_unchanged=True, original_source_hashes_verified=True,
              unchanged_glb_sha256=assets)
Path(sys.argv[1]).write_text(json.dumps(report, indent=2) + '\n')
print('Runtime, packaging, native symbols, snapshot provenance and GLB hashes passed')
