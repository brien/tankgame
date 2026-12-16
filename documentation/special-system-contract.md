# Special system contract

Each Player owns a SpecialController and a separate presentation adapter for the
session. Immutable definitions select a fresh charging policy per player. Progress
is in activation units, clamped to [0,1]; capacity is one and accepted attacks
spend one. Invalid numbers never mutate resources. Debug grants use Grant(1).
Damage charging starts at 100 actual damage; timed charging starts at 12 seconds.

The controller and policies have no SDL, App, timer, entity, or rendering
dependencies. The standalone special_controller_tests target exercises this
boundary. Combat supplies value-only facts directly through PlayerManager.
Actual damage is capped at positive pre-hit health. Only living controlled
attackers earn rewards, and only hostile normal-origin damage earns charge.
Special origin and player generation survive projectile copies and splits,
independently of the child projectile's visual/simulation special flag.

During PLAYING, queued collision events resolve first, then GameWorld advances
simulation, then PlayerManager ticks charging once before player input. New
collision events wait for the next queue drain. Pause, menus and game over do
not tick or drain combat. Death clears progress immediately at damage resolution
or the tank health transition. Respawn/new versus rounds clear progress; level
transport, surviving co-op reloads, pickups and difficulty changes preserve it.
Session transitions clear queued pointer events before clearing the world and
rebuilding players. Player generation tokens also prevent surviving projectiles
from rewarding a recreated slot within a manager's lifetime.

SpecialActivation::Context is the shared read-only eligibility operation. A
living controlled tank, supported nonempty pattern, full activation and expired
shared normal/special firing recovery are required. SpecialAttackExecutor prepares
projectiles with explicit input, dt and definitions. Only then does activation
emit them, spend once and reset firing recovery once. Grey has no special pattern.
Player two does not depend on player one's tank for activation.

The simulation drains bounded charge/use/rejection transition flags into the
player's presentation state. Rejections are limited to one every .5 active seconds.
HUD text, progress, readiness overlay and feedback pulse are read-only snapshots;
rendering cannot affect readiness or consume notifications. Full-but-recovering
has its own label and dimmed meter. Input hints come from the selected handler.
The earning-rule label is presentation-only; policies contain no UI strings.

To add a policy, implement IChargePolicy, extend PolicyKind and its explicit
factory, definition validation/codec/schema, and policy tests. Add presentation
rule/detail text if needed. No changes are required to collision resolution,
projectile simulation, activation, attack patterns, or renderers.

Intentional changes: no streak, distance, bounce, kill-charge or miss penalties;
one stored use; no charge on special descendants; no charge refill on weapon
change. Movement, normal fire, energy, scoring and healing retain their existing
rules. Balance and new-player comprehension still require human playtesting.

Enable `TANKGAME_VERBOSE_LOGGING=1` for bounded per-player special request logs.
They report active simulation seconds, time to first activation, cumulative uses,
time spent ready, the latest typed outcome, and rejection counts in Charging /
WeaponRecovering / NoControlledTank / UnsupportedAttack order. Compare counter
deltas between the existing level/encounter logs when playtesting the two policies.
