# Special-system refactor validation

The feature branch replaces combo rewards with player-owned, one-activation
controllers. Built-ins select `damage` (100 actual hostile normal-attack damage);
`timed` uses 12 active simulation seconds. These are provisional playtest values.

## Automated checks

Final native result: **263/263 passed**, including the opt-in OpenGL checks,
with no skipped tests (14.20 seconds). The native visual fixture also passed.

```sh
cmake -S . -B build
cmake --build build -j4
TANKGAME_TEST_GL=1 ctest --test-dir build --output-on-failure
./runtime/tankgame-linux --validate-gameplay-config runtime/gameplay.json
./runtime/tankgame-linux --validate-gameplay-config documentation/special-system-validation/gameplay-two-policies.json
```

The suite covers isolated controller invariants and policies without SDL or App,
per-player policy isolation, attribution/overkill/friendly effects/special
children, stale events and player generations, attack patterns for both player
identities, shared recovery and typed rejections, actual co-op/versus reloads,
pause/menu/game-over freezing, schema rejection/round trips, status/layout, and
native OpenGL rendering. Retired combo assertions were replaced with the new
contract; unrelated movement, energy, healing, projectile and session tests remain.

The native `status-fixture.cpp` renders both policy labels and readiness/input
hints at 801×601, including split-screen viewports. Build with
`python documentation/special-system-validation/build-fixture.py`, then run
`../build/special-status-fixture` from `runtime/`. The fixture checks visible
pixels, unchanged depth, clipping, restored GL state and stable font resources.
`native-1.png` and `native-2.png` are the captured results.

## Browser smoke test

```sh
emcmake cmake -S . -B build-browser -DBUILD_TESTS=OFF -DTANKGAME_GAMEPLAY_CONFIG=
cmake --build build-browser -j4
python -m http.server 8766 --directory runtime
# In another terminal, with an installed Electron executable:
electron --no-sandbox documentation/special-system-validation/browser-smoke.cjs
```

`browser-smoke.json` records packaged schema version 2, WebGL error checks and
captures at 1280×900 and 801×601. The script starts gameplay, grants a debug
activation using the validated controller API, holds special input, and captures
readiness, activation and subsequent charging. The existing browser audio path
emits a ScriptProcessorNode deprecation warning; no runtime or WebGL errors were
observed in the successful smoke run.

For the simultaneous-policy run, configure
`-DTANKGAME_GAMEPLAY_CONFIG=documentation/special-system-validation/gameplay-two-policies.json`,
rebuild, then run the same script with `TANKGAME_SMOKE_COOP=1`. This selects co-op,
with damage for player one and timed for player two. The fixture raises tank
health to 10,000 so idle players survive the timed-recharge capture; attack
patterns and charging thresholds are unchanged. The `coop-` captures show
both viewports and policy labels. Restore `-DTANKGAME_GAMEPLAY_CONFIG=` and rebuild
after testing. Run browser captures after native GL tests finish: those tests
open windows, and loss of browser focus intentionally suspends simulation.

The first browser harness attempt relied on a stdout startup message that this
build does not print. Readiness now checks the initialized runtime and loading
status; packaged configuration is verified directly from the preloaded file.

## Remaining playtesting

Automated validation does not establish balance or usability with new players.
Compare time to first activation, uses per encounter, time spent ready and
rejection reasons using the bounded verbose special logs documented in
[special-system-contract.md](../special-system-contract.md). Ask testers to
explain the earning rule and identify when they can fire before changing tuning.
