"""Build the native reference fixture against existing CMake game objects."""
import pathlib
import shlex
import subprocess
root = pathlib.Path(__file__).resolve().parents[2]
build = root / 'build/src'
args = shlex.split((build / 'CMakeFiles/tankgame-linux.dir/link.txt').read_text())
args = [a for a in args if not a.endswith('/main.cpp.o') and not a.startswith('-Wl,--dependency-file=')]
args[args.index('-o') + 1] = '/tmp/tankgame-model-fixture'
args += ['-std=c++14', '-iquote' + str(root / 'src'), str(pathlib.Path(__file__).with_name('fixture.cpp'))]
subprocess.run(args, cwd=build, check=True)
