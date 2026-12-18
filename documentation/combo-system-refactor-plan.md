# Combo system refactor implementation plan

Status: implemented, 2026-12-18. All five implementation stages and acceptance
gates are complete. Native and browser validation evidence is recorded in
[`special-system-validation/README.md`](special-system-validation/README.md).
Human playtesting for balance and new-player comprehension remains follow-up
work; see [Validation and playtesting](#validation-and-playtesting).

## Direction

Replace the existing combo-to-special coupling with a player-owned special
controller and interchangeable charging policies. Start with damage charging
and timed recharge. Make damage charging the initial default for playtesting.

Architectural quality takes precedence over reproducing current formulas. Do
not create a legacy-combo adapter or write characterization tests that freeze
known accidental behavior. Remove the old counters, decay, kill-to-charge
assignment, distance bonuses, and projectile-miss penalties when their callers
move to the new system. A deliberate streak policy can be added later if useful.

Preserve the existing special attack patterns and primary/secondary type
combinations as the starting content. Their charging frequency is expected to
change. Preserve unrelated movement, normal firing, energy, scoring, healing,
and session behavior unless an integration change is explicitly documented.

Success means a new charging policy can be added without modifying collision
resolution, projectile movement, special attack patterns, or renderer logic.
Two players must be able to use different policies in the same session.

## Scope and design constraints

- C++14, existing logging, immutable gameplay definitions, and current build
  targets remain the foundation.
- Separate charging, activation, attack execution, and presentation. Do not
  replace the entire combat architecture or introduce a scripting framework.
- Initially support one stored activation. Express progress in activation units
  from zero to one; each successful special spends one activation. Do not retain
  the old arbitrary 100-point capacity and per-type two-point cost.
- Keep policy selection independent of primary and secondary tank types. A
  weapon pickup changes the attack, not the charging policy or stored progress.
- Provide per-player selection through configuration/session setup for testing.
  A customization menu, unlock system, persistence, and mid-run switching are
  follow-up work.
- Keep the charging core independent of SDL, graphics, audio, application
  singletons, entity pointers, and the global timer.

## Ownership and module boundaries

Proposed new files live in `src/special/`; exact file splits may be adjusted to
fit implementation size.

| Component | Responsibility | Must not own |
| --- | --- | --- |
| `SpecialController` | Progress, selected policy instance, resource invariants, lifecycle reset, status and resource spending | Tank/projectile simulation or renderer state |
| `IChargePolicy` | Convert elapsed time and eligible combat facts into earned activation progress; own any policy-specific transient state | Stored activations, application services, spending, UI strings |
| `DamageChargePolicy` | Convert eligible actual damage using a configured damage-per-activation threshold | Kill/distance/bounce formulas |
| `TimedChargePolicy` | Convert active simulation time using a configured seconds-per-activation interval | Wall-clock time or global frame state |
| `SpecialActivation` | Combine controller status and weapon eligibility, execute a valid request, return a typed outcome | Alternative copies of resource state |
| `SpecialAttackExecutor` | Prepare and emit the existing tank-specific projectile patterns | Charging policy or HUD decisions |
| Presentation adapter | Convert status and transition notifications into HUD data, sound, and animation | Gameplay eligibility calculations |

`Player` owns one `SpecialController`, whose lifetime spans replacement tanks.
`PlayerManager` routes per-player updates and resolved combat results. It does
not implement policy formulas. Policy definitions belong to the immutable
session definitions; each player gets a separate policy instance and state.

Use a small strategy interface and an explicit factory keyed by policy kind.
Adding a kind may extend the factory, configuration validation, and tests; it
must not introduce policy-kind switches in combat, firing, or rendering.
Avoid a generic event interpreter, arbitrary callback registry, or a deep
inheritance hierarchy.

## Core contracts

### Charging and time

The policy interface should provide the equivalent of `Update(dt)`,
`OnCombatResult(result)`, `Reset(reason)`, and read-only policy status. Update and
combat methods return an earned progress amount; only the controller applies
it. A future streak implementation can retain its own streak state without
adding combo fields back to `Player`.

The controller enforces finite progress in `[0, 1]`, rejects invalid inputs,
discards excess earned progress at capacity, and provides no unrestricted
setter. Invalid input must not corrupt state. Debug commands use an explicit
validated grant/reset operation on this same boundary.

Tick once per active simulation frame, before player input activation requests.
Pass simulation `dt` explicitly. Freeze during pause, menus, and game over.
Only living, controlled tanks accrue timed progress or receive damage rewards.
Document ordering relative to queued combat resolution; do not change the whole
game loop to make charging synchronous with projectile movement. Rendering
never advances time or consumes transition notifications.

### Combat facts and attribution

Introduce a value-only `CombatResult` containing the information currently
needed: attacker attribution, target identity, hostile/friendly relationship,
attack origin (normal or special), actual health removed, and whether the hit
caused a living-to-dead transition. Capture values at damage resolution, before
cleanup or later projectile mutation. Do not pass `Tank*` or `Bullet*` into a
policy or queue live pointers for reward calculations.

For reward purposes, actual damage is clamped to the target's positive health
before the hit; overkill and hits on already-dead targets earn nothing. Preserve
existing damage/healing behavior separately. Friendly healing and self-hits
never count as hostile damage. Both enemy-target and versus player-target
paths report hostile results through the same reward boundary.

Normal-attack damage earns charge; special attacks do not replenish themselves.
Projectile copies and split children must retain the originating attack kind
and player attribution. Do not infer this from current tank type, child visuals,
or the tank's later loadout. Audit the existing `isSpecial` propagation and
extend provenance only where needed.

Deliver rewards directly through an explicitly supplied recipient/manager
boundary after resolving damage. Reuse the existing event bus for unrelated
effects; charging does not require another global subscription. An ID is only
valid within its originating session: rely on and test queued-event clearing
at session teardown, and add a generation token if attribution can outlive that
boundary. Do not award an old player's shots to a newly created player slot.

Remove all charge/streak mutations from bullet timeout, out-of-bounds, and wall
collision handling. Actual ricochet metadata is unnecessary for the first two
policies. If a later policy needs it, report completed bounces explicitly rather
than using the existing accessor that returns the allowed bounce budget.

### Activation and attack execution

Provide one read-only eligibility operation shared by input execution and
presentation. It combines controller progress with an explicit weapon context:
living controlled tank, supported special pattern, and remaining shared firing
recovery. Return a typed reason such as `Charging`, `WeaponRecovering`,
`NoControlledTank`, or `UnsupportedAttack`, plus `Ready` when all conditions pass.

Keep the existing shared normal/special firing recovery initially. It is an
execution constraint distinct from the selected charging policy. Damage and
timed policies therefore use the same weapon gate. A future independent special
recovery can be introduced at this boundary without altering the policies.

Move pattern construction out of the resource check in `Tank::Special()` into
the executor. It should prepare a valid attack before committing an activation.
On an accepted request, emit the attack, spend exactly one activation, and reset
weapon recovery exactly once. An ordinary rejected request does none of these.
Handle unsupported/empty patterns explicitly; never spend for a no-op attack.
Do not introduce a general rollback system for allocation failures.

Input handlers may retain `Tank::Special()` as a thin integration entry point
temporarily. It must delegate to the single activation path and carry no second
eligibility calculation. Supply dependencies through the owning player/world
integration; do not add more `App` lookups inside the new modules. The existing
input hold/charge value remains attack input, separate from recharge progress.

### Lifecycle defaults

These are intentional starting rules, not compatibility promises. Keep them
centralized and testable rather than scattered through spawn code.

| Transition | Selection | Progress / policy state |
| --- | --- | --- |
| New session | Resolve selected definition for each player | Empty / reset |
| Pause, menu overlay, game over | Preserve | Freeze |
| Player death | Preserve | Clear immediately; no charging while dead |
| Respawn or new versus round | Preserve | Empty / reset |
| Successful level advance for a surviving player | Preserve | Preserve |
| Weapon pickup or difficulty retuning | Preserve | Preserve; no grant |
| Tank recreation solely for level transport | Preserve | Preserve |
| Session end / mode change | Rebuild selection for next session | Discard |
| Between-session policy selection change | Apply new definition | Empty / reset |

Use explicit transition reasons to distinguish transport from death and session
reset. In co-op, a surviving player retains progress if a teammate's death
recreates their tank within the same session; the dead player resets. Test the
actual reload path instead of relying on constructor behavior to implement this.

### Display and feedback

Expose an immutable status snapshot with normalized progress, stored activation
count, activation state/reason, policy identity, and optional recharge time or
policy detail. Let the presentation adapter choose labels and input hints.
Do not put localized strings, colors, sound IDs, or screen coordinates in the
controller. Do not force every future policy into a countdown representation.

Use this snapshot for HUD meters and tank readiness effects. Remove their
independent `charge >= cost` checks. Distinguish a full charge waiting for weapon
recovery from an attack that can actually fire.

Provide transition notifications for charge becoming full, activation, and
rejected user requests. The presentation layer delivers a bounded cue once per
transition and throttles rejection feedback while input is held. Simulation
readiness must not depend on whether a viewport was drawn. Split-screen players
receive their own status and appropriately attributed feedback.

## Configuration change

Add named charging definitions, initially damage and timed, plus per-player
session selections with an explicit default. Keep the resolved selection in
player/session setup rather than weapon color/type configuration.

Use positive finite `damagePerActivation` or `secondsPerActivation` parameters
for the relevant policy. Reject unknown policy kinds, missing IDs, duplicate
definitions, invalid player selections, and inappropriate parameters for a
kind. Choose and document provisional tuning values during implementation;
numbers are balance inputs, not architecture.

Delete legacy combo fields from `PlayerRules` and `CombatRules`, and remove
`specialChargeMax` and `specialChargeCost` from their old owners, including type
combination overrides. Keep attack-pattern tuning under the existing special
attack definitions, with names that distinguish it from recharge definitions.

Introduce external schema version 2. Update the JSON codec, loader diagnostics,
JSON Schema, checked-in `runtime/gameplay.json`, browser packaging/fixtures, and
configuration documentation together. Version 1 must fail with an actionable
unsupported-version message and follow the existing logged built-in fallback
behavior. Do not silently reinterpret its combo tuning or maintain an in-game
legacy compatibility model. This intentionally requires custom version-1 files
to be updated; document which unrelated fields can be carried over.

## Implementation stages and acceptance gates

### 1. Build the isolated controller and two policies

- Add value types, policy interface/factory, controller, validated definitions,
  and status model. Keep new types free of game/render dependencies.
- Add damage and timed implementations with independent per-player instances.
- Add focused tests for accrual, saturation, spending, invalid values, explicit
  time, reset, and two-player isolation. Verify timed accrual is independent of
  frame subdivision within floating-point tolerance.

Gate: the core is testable without `App`, SDL initialization, a tank, or a world.
Both policies satisfy the same controller contract. No legacy behavior adapter.

### 2. Integrate ownership, combat attribution, and lifecycle

- Construct controllers from session definitions in player creation. Add the
  per-player selection path and configuration version-2 changes.
- Route resolved hostile damage from both combat paths into the controller;
  preserve source attribution through every projectile copy/split path.
- Add one explicit simulation tick and lifecycle calls at real transition sites.
- Stop legacy combo mutation and remove projectile-to-streak callbacks. During
  staged work, disable obsolete HUD fields rather than running two reward models.

Gate: an integration test demonstrates different policies for two simultaneous
players. Damage charging excludes overkill, self/friendly effects, dead targets,
and special descendants; timed charging freezes correctly. Session teardown and
co-op/versus transitions satisfy the lifecycle table.

### 3. Centralize activation and extract attack execution

- Extract existing special patterns into an executor with explicit dependencies.
- Route input through one eligibility/activation operation. Convert debug grants
  to the controller API and remove public raw charge setters.
- Retain pattern tests while replacing old resource arithmetic assertions with
  activation-unit and typed-rejection assertions.

Gate: one valid activation emits the expected pattern and spends once; repeated
requests during recovery or without charge spend nothing. Unsupported patterns
and invalid tank context cause no attack or resource mutation. Test all supported
primary/secondary combinations and both player identities.

### 4. Replace combo presentation with special status

- Update HUD extraction, layout, text, scene/tank DTOs, and tank effects to consume
  the common snapshot. Remove combo bars/counters and redundant charge arithmetic.
- Display charging progress, usable readiness with bound-input hint, and temporary
  weapon recovery. Add a concise explanation of the selected charging rule.
- Drive readiness and use feedback from transitions, including held-input
  throttling. Keep simulation and presentation lifetimes separate.

Gate: layout/status tests cover both policies, charging, full-but-recovering,
ready, activation, dead player, and split-screen identity. Capture desktop and
browser screenshots/video showing cues and input hints at representative sizes.

### 5. Remove obsolete state and finish validation

- Delete combo APIs/arrays from `Player` and `PlayerManager`, old combat helpers,
  and old config fields. Remove combo-only `Tank` and render DTO fields such as
  `hitNum`, `hitAlpha`, and bonus markers after checking all uses.
- Replace tests that assert retired mechanics; keep unrelated coverage intact.
- Update configuration contracts and add a short new special-system contract
  documenting ownership, units, lifecycle, frame ordering, and extension steps.
- Search active source/tests for old combo/cost symbols and singleton dependencies
  in the new core. Historical documentation may remain, marked as superseded where
  it otherwise reads as the current contract.

Gate: a third policy would require only a policy implementation, its definition
and factory support, and tests. Combat, projectiles, attack patterns, and renderers
contain no damage-versus-timed policy branches. No old combo state remains active.

Stages are ordered implementation checkpoints. Do not merge a partially wired
gameplay cutover as a playable release; the activation and display work must
accompany the new resource model before playtesting.

## Validation and playtesting

Run focused tests during each stage, then configure/build and run the complete
native suite with `ctest --test-dir build --output-on-failure`. Build the browser
target using the repository's existing toolchain and smoke-test its packaged
version-2 configuration, input, and HUD. Record failures or unavailable tooling
explicitly. Keep commits scoped to architecture, integration, and presentation
where practical; record intended behavior changes in the final PR.

Cross-cutting regression scenarios:

- Enemy and versus damage follow the same eligibility rules; co-op healing does
  not charge either player.
- Piercing, spread, and split projectiles attribute actual damage correctly;
  special descendants never earn recharge.
- Input and HUD agree on readiness before and after normal firing, special use,
  weapon pickups, and recovery expiry.
- Changing a weapon type leaves in-flight projectile provenance intact and does
  not refill a special. Player recreation does not accidentally refill or erase
  progress against the lifecycle contract.
- Pausing, ending a session, and starting another cannot deliver stale rewards.
- Reading or rendering status repeatedly causes no mutation or repeated cues.
- Built-ins, external JSON, validation, serialization, and browser assets agree.

For gameplay evaluation, compare damage and timed charging using the same attack
patterns and presentation. Record time to first activation, uses per encounter,
time spent ready, and rejected-request reasons with lightweight development
instrumentation. Ask new testers to explain the earning rule and identify when
they can fire. Adjust tuning after observing weak and strong players; do not
restore hidden modifiers to match the old activation frequency.

## Deferred work

After the two-policy design is validated, consider a deliberately designed kill
streak policy, more stored activations, separate special recovery, or a player
customization menu. Mid-run policy switching needs an explicit progress-transfer
and in-flight attribution rule before implementation. Accuracy-based policies
would additionally require a definition of a missed player attack across spread,
split, and piercing projectiles; projectile expiry alone is not that definition.

None of these extensions is required to complete this refactor.
