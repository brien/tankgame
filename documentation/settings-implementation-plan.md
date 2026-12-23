# Settings implementation plan

The settings work is split into phases with a test gate after each phase. Start the next phase only after its gate passes.

## Phase 1: Define settings and defaults

Create a settings type for fullscreen, width, height, difficulty, and sound. Keep defaults and validation rules in one place. Keep `VideoTask` as the startup consumer for display settings, and route difficulty and sound to their existing systems.

**Test gate:** Add focused tests for defaults and validation, including unsupported dimensions, out-of-range difficulty, and invalid boolean values. Confirm the game still starts with the current defaults.

## Phase 2: Replace the positional parser

Introduce a named-key configuration format and a loader that parses each setting independently. Preserve compatibility with the current `settings.txt` format during migration, or provide a clear conversion path. Invalid or missing entries fall back individually to defaults and produce useful log messages.

**Test gate:** Test loading a complete file, partial files, malformed values, unknown keys, and the legacy file. Verify each invalid value falls back without discarding valid settings.

## Phase 3: Resolve configuration paths and persistence

Load packaged `runtime/settings.txt` values as initial defaults, then load user settings from a writable per-user configuration directory. Save user changes there, not into packaged runtime assets. Keep a documented fallback for platforms without a user config directory.

**Test gate:** Use temporary directories to verify first-run defaults, user settings overriding defaults, save and reload, and recovery from an unreadable or malformed user file. Check desktop and Emscripten path behavior separately.

## Phase 4: Add settings access to the game menu

Extend the existing menu flow to expose a settings screen from the main menu and pause menu. Add navigation and selection for display, difficulty, and sound options, with visible current values. Keep input handling consistent with the existing menu.

**Test gate:** Add state and input tests for entering and leaving settings, changing each value, and returning to the correct menu. Manually check the screen at supported window sizes and with keyboard and joystick input.

## Phase 5: Apply changes and save them

Apply difficulty and sound changes immediately through their existing gameplay and audio paths. For display changes, use SDL window size/fullscreen APIs where supported. If an option requires restart on a platform, show that status in the UI. Save valid user changes after applying them.

**Test gate:** Verify each option's runtime effect, saved value, and behavior after restart. Check fullscreen and resizing on desktop and browser builds, including failed SDL operations and browser fullscreen restrictions.

## Phase 6: Remove transitional behavior and document the system

Once the new loader and UI work, remove legacy parsing if compatibility is no longer needed. Update runtime documentation with the format, defaults, storage location, and which options apply immediately or require restart.

**Test gate:** Run the full CTest suite, launch each supported build, and confirm first-run setup, settings changes, persistence, and fallback behavior.
