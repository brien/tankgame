"""Link the fixture against native/browser game objects after the CMake build.
Usage: python3 build-fixture.py BUILD_DIRECTORY OUTPUT_EXECUTABLE
"""
import pathlib
import shlex
import subprocess
import sys

build_root = pathlib.Path(sys.argv[1]).resolve()
build = build_root / 'src'
# A baseline build may belong to another checkout with a different class layout.
# Compile the fixture against that build's headers, never the active checkout's.
cache = (build_root / 'CMakeCache.txt').read_text().splitlines()
root = pathlib.Path(next(line.split('=', 1)[1] for line in cache
                         if line.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')))
output = pathlib.Path(sys.argv[2]).resolve()
output.parent.mkdir(parents=True, exist_ok=True)
args = shlex.split((build / 'CMakeFiles/tankgame-linux.dir/link.txt').read_text())
expanded = []
for arg in args:
    expanded.extend(shlex.split((build / arg[1:]).read_text()) if arg.startswith('@') else [arg])
args = [arg for arg in expanded if not arg.endswith('/main.cpp.o') and
        not arg.startswith('-Wl,--dependency-file=')]
args[args.index('-o') + 1] = str(output)
args += ['-std=c++14', '-iquote' + str(root / 'src'),
         str(pathlib.Path(__file__).with_name('fixture.cpp'))]
if output.suffix == '.html':
    args += ['-sEXPORTED_RUNTIME_METHODS=FS']
subprocess.run(args, cwd=build, check=True)
