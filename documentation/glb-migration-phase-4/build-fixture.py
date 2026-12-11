"""Link the fixture against native/browser game objects after the CMake build.
Usage: python3 build-fixture.py BUILD_DIRECTORY OUTPUT_EXECUTABLE [--legacy-reference]
"""
import pathlib
import shlex
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[2]
build = pathlib.Path(sys.argv[1]).resolve() / 'src'
output = pathlib.Path(sys.argv[2]).resolve()
output.parent.mkdir(parents=True, exist_ok=True)
args = shlex.split((build / 'CMakeFiles/tankgame-linux.dir/link.txt').read_text())
expanded = []
for arg in args:
    expanded.extend(shlex.split((build / arg[1:]).read_text()) if arg.startswith('@') else [arg])
args = [arg for arg in expanded if not arg.endswith('/main.cpp.o') and
        not arg.startswith('-Wl,--dependency-file=')]
args[args.index('-o') + 1] = str(output)
if '--legacy-reference' in sys.argv:
    args.append('-DGLB_MIGRATION_LEGACY_REFERENCE')
    if output.suffix == '.html':
        for name in ('nowbody.gsm', 'nowturret.gsm', 'body.gsm'):
            args.append('--preload-file=' + str(root / 'runtime' / name) + '@/' + name)
args += ['-std=c++14', '-iquote' + str(root / 'src'),
         str(pathlib.Path(__file__).with_name('fixture.cpp'))]
if output.suffix == '.html':
    args += ['-sEXPORTED_RUNTIME_METHODS=FS']
subprocess.run(args, cwd=build, check=True)
