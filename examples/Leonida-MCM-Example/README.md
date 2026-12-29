# Leonida MCM Example 0.1.5
Optional developer template for VISE 1.2.0 / 1.2.1 and Leonida MCM. **Not required and not installed by default.** To try it, close the game and copy only this folder's `packages/leonida_mcm_example` to your VISE packages directory. Open Leonida MCM and look for the example. Remove that package to uninstall. Settings are stored in the example's own VISE storage; the example does not edit game saves, money, mechanics, game language or other mods.

Demonstrates every currently supported kind:
- Boolean: Demo enabled (true).
- Integer slider: 0–10, step 2 (default 4).
- Floating slider: 0–1, step 0.1 (default 0.5).
- List: Dark/Light (default Dark); this only records a preference.
- Keybind: unbound by default. Free keyboard capture is available in supported MCM versions; older MCM clients get the optional Ctrl+Shift+Num 1/2/3 presets. Choose a chord free in your setup. No game input is consumed or checked for conflicts.

- Controller profile: Disabled (default), LB + RB / L1 + R1, LS + RS / L3 + R3, or LB / L1 + D-pad Up. This is a separate zero-based list setting, not free button capture. Changing it does not change the keyboard binding.

All labels/help are EN/RU. The source template is the actual installable script, `packages/leonida_mcm_example/scripts/main.luau`. Rename the unique package ID and adjust manifest/name/defaults/schema/validation; adapt the apply function to your own mod. Keep actual state and persistence in that mod, validate each request and acknowledge canonical actual values. Registration repeats on discovery. List indices are zero-based. See core's PROTOCOL.md for constraints and API details. No dependency is required to load this package if MCM is absent.

Run mock entrypoint regression with `python3 tests/test_example.py /path/to/luau`.

0.1.1: on MCM exp12, select Demo hotkey, press A/Enter, release and press a
keyboard key with optional Ctrl/Shift. Delete clears; B/Esc cancels; tap X
to apply and return to gameplay. The example only logs on a fresh chord.
Older MCM builds get the original four preset choices. Existing preset
storage is migrated in memory; no game/save/other mod writes or key blocking.

0.1.2: explicitly requests keybind support on initial registration so late
script loading does not require waiting for a 30-second discovery interval.

0.1.3: separate controller profile, persisted in `example.gamepad_profile`.
Works through documented VISE pad_connected/pad_is_down input; logs once
after both buttons have been released and the selected pair is pressed.
No input masking and no game-state changes. Unsupported or disconnected
controllers are ignored; reconnect requires a full release. To upgrade,
replace only packages/leonida_mcm_example with the game closed; keep the
VISE storage files. For the restart notice install MCM 0.1.0; optional private local UI assets do not need to be replaced. Select the profile and tap X to apply, then return to
gameplay and press the pair. Look for "[Leonida MCM Example] Controller"
in the VISE log. Actual controller behavior in GTA still needs live testing.

0.1.4: theme illustrates requires_restart=true. The saved theme is shown in MCM, but the demo log uses the startup-loaded value until the next game launch. Public MCM 0.1.0 shows the restart prompt immediately on durable approval. Startup logs all six demo preferences to verify a new process.

**Start here for manual adaptation:** [GETTING_STARTED.md](GETTING_STARTED.md). A minimal, non-installed one-switch sample is in tutorial/minimal_adapter.luau; the full main.luau is annotated.

0.1.5: the restart prompt appears immediately on durable approval. Optional startup_recovery=true allows a matching recovered preference to initialize safely during the next launch; applied_on_startup=true acknowledges actual activation, not just saving. Otherwise resume gameplay before restarting.
