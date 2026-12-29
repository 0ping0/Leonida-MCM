# Connect a VISE mod to Leonida MCM by hand

MCM provides the interface and sends approved preferences over the VISE event
bus. Your mod owns validation, persistence and safe runtime effects. No AI or
UI rendering code is required.

## Start with one switch

1. Read `tutorial/minimal_adapter.luau`: one harmless boolean, no hotkeys or game effects.
2. In your existing VISE package use its actual manifest ID and entry script.
   Do not register two adapters with the same mod_id.
3. Customize the mod title/version, real preference and existing persistence.
   For a new package use the full Example layout, renaming its folder and manifest ID.
4. Keep target/request validation, event replies, discovery and unload behavior.
   The tab is generated automatically after registration.

## Guide to the full main.luau

| Section | Customize |
|---|---|
| 1. Identity and defaults | Manifest ID, version, defaults. |
| 2. Optional input compatibility | Only needed for negotiated free keys, legacy presets and controller profiles. |
| 3. Validation | Check every type, bound and increment. |
| 4. Load preferences | Read your own storage before publishing the settings. |
| 5. Publish UI schema | Rows, labels, groups, current values, defaults and descriptions. |
| 6. Handle Apply/reset | Validate, persist, safely apply, acknowledge the canonical preference. |
| 7. Demo runtime | Replace demo logging with your own behavior. |
| 8. Adapter lifecycle | Keep initial registration, discovery and unload. |

## Setting fields

| Field | Required | Meaning |
|---|---|---|
| id | yes | Stable unique setting ID within this mod. Do not translate it. |
| label | yes | Fallback display label. |
| kind | yes | bool, int, float, list or keybind. |
| value | yes | Currently selected/saved canonical preference. |
| default | yes | Factory reset value. |
| section | no | Group heading; default General. |
| help | no | Right-side help. |
| *_ru | no | Russian labels, section, help and list options. |
| requires_restart | no | true if the effect takes place on next game start. |

Integer and float sliders need min/max/step. A list needs options and a
**zero-based** integer value/default; options_ru must have the same ordering
and length. Free keybind requires capability negotiation (sections 2, 5, 8).
A controller profile is a normal list, not free button capture.

Do not load boolean values with an `or` fallback: false is a legitimate
stored preference. Test the value's type explicitly.

## Event flow

- `mcm.v1.discover`: send `mcm.v1.register` again.
- `mcm.v1.set`: check mod_id, id, request_id and value before applying.
- `mcm.v1.state`: reply with the same request ID, canonical actual selected
  preference, ok and a reason on rejection. Do not acknowledge rejected writes.
- `mcm.v1.unregister`: remove the settings on unload.

X approves drafts; B discards unapproved changes; resets are ordinary set
requests. VISE may suspend script ticks in Pause, so mods confirm after the
world resumes. With requires_restart=true, persist the next-start preference
but do not unsafely reinitialize the active subsystem. MCM displays a notice
after the matching successful acknowledgement. The theme illustrates this.

Settings must be idempotent reversible preferences, never commands, rewards,
transactions or game-save changes. MCM can recover explicitly approved but
interrupted assignments on the next launch. Your mod still owns actual
persistence; VISE storage acceptance is not proof of a disk flush. Test
real restart behavior.

## Checklist

- Mod works with and without MCM; its tab appears when installed.
- Defaults and values satisfy the schema and validator.
- Apply, discard, scoped resets, rejected requests and restart work.
- Run `python3 tests/test_example.py /path/to/luau` for the mock entrypoint
  regression, and `python3 tests/test_minimal.py /path/to/luau` for the one-switch tutorial. They are not a substitute for testing in GTA.

See `source/PROTOCOL.md` in the main MCM archive for exact protocol limits.

0.1.5: the restart prompt appears immediately on durable approval. Optional startup_recovery=true allows a matching recovered preference to initialize safely during the next launch; applied_on_startup=true acknowledges actual activation, not just saving. Otherwise resume gameplay before restarting.
