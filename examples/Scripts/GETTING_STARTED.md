# Adapt your mod to Leonida MCM

Leonida MCM is a settings interface, not a configuration engine for other mods. Your mod exposes settings through the VISE event bus or an explicit package-local INI declaration. Event adapters process approved changes and own their storage and runtime behavior. MCM makes the page, controls and localized labels for you.

## 1. Choose an integration path

| Your mod | What to adapt |
| --- | --- |
| VISE package with an existing INI | Ship a small [mcm.json declaration](../../docs/DECLARATIVE_INI.md) (0.1.3). No extra integration code. |
| Luau script in a VISE package | Add the event adapter to the existing entry script. Start with [one switch](minimal_adapter.luau). |
| Native VISE plugin (`.asi` or `.dll`) | Subscribe and emit JSON via VISE's host event API. See [native integration](../../docs/NATIVE_ADAPTER.md). |
| Mixed Luau + native plugin | Choose one adapter/owner for the mod ID; forward approved values to the subsystem through your existing internal interface. Never register the same ID twice. |
| Legacy/standalone mod without the event API | It is displayed in Installed mods when detected. A compatible event adapter and a safe setting interface are needed to make it configurable. MCM does not edit arbitrary INI files or call unknown functions. |

An adapter can remain small: keep your existing file layout, settings and behavior. You do not need to rewrite the mod into a new package or add a mandatory MCM dependency.

## 2. First working setting (Luau)

1. Open [minimal_adapter.luau](minimal_adapter.luau). Copy its pattern into your own entry script; it is not separately installable.
2. Use the actual `vise.mod.id` for a package or a unique explicit ID for a flat script, plus your own version. Give standalone mods stable unique IDs. Avoid translating or reusing IDs for different meanings.
3. Load your existing preference before calling `register()`. Test its type; `false` is not a missing value.
4. Describe the setting in `mcm.v1.register`, subscribe to `mcm.v1.set` and `mcm.v1.discover`, and unregister on unload.
5. In `set`, validate the target, setting, request ID, type and permissible values. Save/apply safely, then reply with the **actual canonical value** and the same request ID. If rejected, report `ok=false` with the actual retained value.
6. Run GTA with MCM and look for the mod tab; run it without MCM too.

For a flat script copy this Example into scripts with your own unique filename and explicit ID. For a package, use a matching manifest and entry file according to VISE documentation. Do not copy the Example on top of existing mod files.

## 3. Choose control types

All rows use `id`, `label`, `kind`, `value` (current preference) and `default` (factory reset). Optional `section`, `help` and `_ru` fields separate and explain controls. These are row examples, to be inserted into `settings`:

| Control | `kind` | Example fields beyond id/label/kind |
| --- | --- | --- |
| On/off | `bool` | `value=true, default=false` |
| Integer slider | `int` | `min=0, max=10, step=2, value=4, default=4` |
| Decimal slider | `float` | `min=0, max=1, step=0.1, value=0.5, default=0.5` |
| Choice / preset | `list` | `options={"Low","High"}, value=0, default=0` |
| Free keyboard binding | `keybind` | `value=0, default=0` (after capability negotiation) |

Lists use zero-based indices: `0` is the first option. A controller profile is a normal list, not free button capture. Float values may arrive with binary32 rounding; use a tolerance or canonicalize your own increments. Do not change saved index meanings when editing choices. For English-only, provide base `title`, `label`, `options` in English; translations are optional. See the [complete protocol](../../docs/PROTOCOL.md) for all limits and examples.

## 4. Choose how an approved change takes effect

| Behavior | Fields | Adapter responsibility |
| --- | --- | --- |
| Normal persistent preference | No special field | Save and apply when safe; return actual value. |
| Temporary (current session) | `session_only=true` | Do not persist; reject SET without the session-only marker and reject recovered startup requests. |
| Requires game restart | `requires_restart=true` | Save selected value; activate it at the next safe startup rather than reinitializing live systems. |
| Safe startup recovery | `requires_restart=true, startup_recovery=true` | Only declare if early initialization can safely activate a recovered preference. Reply `applied_on_startup=true` only when actually active. |

Session-only is incompatible with restart/startup recovery. A persistent preference is idempotent and reversible, never a command, reward, money transfer or game-save edit.

While the game is paused, VISE script callbacks can stop. The displayed Apply action approves drafts; Back discards unapproved ones. Scoped resets in the native frontend stage defaults, and SET is sent only after Apply. Follow the active renderer's displayed controls. Restart notices appear immediately after durable approval, not after successful adapter execution. Return to gameplay before restarting unless the adapter genuinely supports early startup recovery. MCM's journal tracks approved interrupted intent; it is not the mod's settings storage.

## 5. Find the relevant part of the full Example

The runnable [leonida_mcm_example.luau](leonida_mcm_example.luau) is deliberately harmless. Version 0.1.7 renders a read-only demo HUD from the accepted preferences and shows a keyboard/controller pulse on a fresh chord. It changes no gameplay or game saves. The HUD uses the documented VISE UI API, with the current VISE 1.3.0 monotonic tick heartbeat, and drawing performs no native calls, persistence or input polling.

| Numbered section | Customize / keep |
| --- | --- |
| 1. Identity and defaults | Actual ID/version; stable defaults. |
| 2. Input compatibility | Optional: free keys, legacy presets and controller profiles. |
| 3. Validation | Validate each type, bound and increment. |
| 4. Load preferences | Use your own storage before registering. |
| 5. Publish UI schema | Describe rows, sections, labels, current/default values. |
| 6. Handle Apply/reset | Keep target checks, safe save/apply and canonical acknowledgments. |
| 7. Demo runtime / 7b. Visual demo | Connect your own runtime behavior; the sample HUD shows the applied preferences and input pulses. |
| 8. Lifecycle | Subscribe before registering; discover, capabilities, unload. |

If you only need switches and sliders, skip the optional input/theme-specific logic and demo drawing. The one-switch tutorial is the smallest usable pattern. [README.md](README.md) lists the visible outcomes of all six Example settings.

## 6. Verify before release

- MCM installed: the correct mod tab, labels, values and defaults appear. Without MCM: normal mod behavior.
- Apply, discard, row/tab reset and rejected requests behave correctly; other mods are unaffected.
- Restart: reopen GTA and check actual stored preferences; `vise.storage.set` acceptance is not proof of disk flush. Session-only rows return to their ordinary startup value.
- Optional bindings: test capability fallback, exact modifiers, release/press and conflicts.
- Run `python3 tests/test_minimal.py /path/to/luau`, `python3 tests/test_example.py /path/to/luau`, and `python3 tests/test_visual.py /path/to/luau` from the Example folder; these mock the VISE entrypoint, not the live game.

If a tab is missing, verify the unique mod ID, the required base fields, value types, numeric bounds, list indices and the VISE log. If a setting is pending, close Pause so the script can receive SET and reply STATE. See the [developer reference](../../docs/PROTOCOL.md) for precise events, keybind negotiation and recovery rules.

For related mods, opt into [series metadata](../../docs/SERIES.md) in each registration or mcm.json; settings remain independent. MCM translates its own interface, not mod content: use base strings and optional `_ru`. Free-keybind support is negotiated without changing the existing wire format. Follow the current MCM frontend's hints.
