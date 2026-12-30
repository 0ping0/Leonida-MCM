# Leonida MCM event protocol v1

The transport is VISE's documented event bus (vise.events.on/emit in Luau; subscribe_event/emit_event for native plugins), **not** shared files, game memory or global variables. Core and adapters are independent packages. Use stable IDs (ideally vise.mod.id), opt in by publishing a schema, and remain functional if MCM is absent. Native plugins should use the existing host event API. Each adapter owns its settings, persistence, runtime safety checks, and defaults. The core never applies a game effect itself.

## Events (exact names and payload)

| Topic | Sender | JSON payload |
| --- | --- | --- |
| mcm.v1.discover | MCM | {} |
| mcm.v1.register | Adapter | {"mod_id":"my_mod","title":"My Mod","version":"1.0","settings":[...]} |
| mcm.v1.unregister | Adapter | {"mod_id":"my_mod"} |
| mcm.v1.set | MCM | {"mod_id":"my_mod","id":"enabled","value":true,"request_id":123} |
| mcm.v1.state | Adapter | {"mod_id":"my_mod","id":"enabled","value":true,"request_id":123,"ok":true,"reason":""} |

Register on initialization **and every discover**. Send unregister on unload; stale modules are also removed if they fail to answer discovery. Discovery starts on the first script tick and repeats every 30 seconds; responses have 120 script callbacks to arrive. The custom screen refreshes its validated schema without changing the game's native settings page.

A setting has id, label, kind, current value, explicit default, optional help and section (defaults to General).

### Optional localization (v1 transport)

The registration may add title_ru at module level and label_ru, help_ru, section_ru on each setting row. List rows may add options_ru with the exact same length/order as options. The original fields are the English/fallback schema. One language is sufficient: put the supplied language into the required plain-string base fields (title, label, and options for lists), not only into _ru fields. Missing mandatory base fields reject the registration; MCM does not auto-translate. The protocol expects plain strings, not nested localization objects. Do not change IDs, ordering, values or setting semantics when translating. Missing/invalid translations fall back individually to the original field; invalid/mismatched options_ru falls back to the entire original list. Sections are grouped by canonical section, then translated. Old clients and adapters remain compatible, and no language is transmitted to adapter code. On rejection optional reason_ru can be added to mcm.v1.state; otherwise Russian UI shows a generic localized reason while the original adapter diagnostic is logged. Keep translated fields under the same byte limits and the full event under the host's data/size cap. MCM's internal language list is not an adapter row and cannot emit mcm.v1.set.

- kind="bool" requires true/false.
- kind="int" requires signed integer min,max,step and integer value,default within the range and on the grid (the max endpoint is permitted). Range ±1e9.
- kind="float" requires finite numeric min,max,step and value,default within the range. Range ±1e6. Native rows hold binary32; adapter should use tolerances or canonicalization where needed.
- kind="list" requires options (array of text labels), with **zero-based integer** value and default. Example 0 is first option. No actions, filenames, commands or raw callback code may enter the schema.
- Empty settings=[] or {} is accepted for a connected mod with no configurable settings. In the public release these mods appear in the dedicated, vertical, read-only Installed mods tab instead of a separate mod tab. Leonida MCM uses its own scrollable tabs in a VISE-backed pause screen; it supports the portable core limits below, not the native eight-tab limit. Use the exact vise.mod.id to match package inventory. No settings values are inferred from disk.

Validate every requested value, including exact target mod ID, setting ID/type and bounds, lifecycle/availability, and request ID (positive exactly representable integer ≤ 2^53−1). Apply/persist through the adapter's own mechanism only as permitted. Return a state event with the same request ID, **canonical actual current value**, boolean ok, optional concise reason on rejection. Do not assume the UI's requested value is saved. An unsuccessful write keeps the known actual value. To inform MCM of changes from elsewhere, send state without request_id (while no request is pending) or re-register the same schema with updated values. Don't respond to your own state.

The hub retains at most one outstanding request per row, queues only the user's latest additional edit, ignores late/nonmatching acknowledgments, reverts to last confirmed value after 180 callbacks with no response, and never retries a failed request automatically. MCM sends ordinary set requests for approved edits and scoped resets. Each adapter validates its own independent preference, and a failure can leave a partly restored configuration. X tap applies drafts across tabs, X hold resets the selected setting, Y hold resets only the current mod tab, and B discards unapproved drafts. Use adapters only for safe, independent preferences, not irreversible operations or interdependent transactions. Adapter defaults must be sensible. Historical native-page builds scoped native reset callbacks separately.

Limits: total 16 modules / 128 configurable+informational rows; max 16 settings and 4 sections per module. IDs ASCII letters/digits/period/underscore/hyphen, 1–64 bytes. Labels, title, section ≤96 UTF-8 bytes; help ≤240; version ≤64; options ≤12 each ≤64 bytes. No control characters. Keep one registration well below VISE's 32 KiB event length and 512 data-node Luau cap; no deeply nested structures. More than one mod using the same ID conflicts by design; adapters must choose unique IDs. All values are primitive JSON and adapter-owned. The event bus is local to trusted installed mods and is not an authentication/security boundary. Never treat it as a grant of privilege or execute arbitrary requests. MCM does not fetch files or publish anything.

Minimal source template: examples/Leonida-MCM-Example/tutorial/minimal_adapter.luau. Complete opt-in runnable example: examples/Leonida-MCM-Example/packages/leonida_mcm_example (not installed by default). The example supports list presets on older hosts and negotiated keybind on supported hosts.

## Optional free-key binding (additive v1)

A supporting host emits `mcm.v1.discover` with `{"keybind":true}`.
Only after observing this capability should an adapter expose `kind="keybind"`
for a row. Older/native hosts emit an empty object, so retain a list/preset or
omit the unsupported setting in that mode. The full optional example
demonstrates both. The adapter owns storage, binding behavior and conflict
checks; MCM only assigns a data value. No global input hook or new game input
suppression is added.

Value/default are integers: 0 = unbound; otherwise base Windows virtual key
(VK 1..255) OR 0x100 for Ctrl, OR 0x200 for Shift. Only supported base codes
are valid: 0x09,0x0D,0x20–0x28,0x2D,0x30–0x39,0x41–0x5A,0x60–0x6B,
0x6D–0x6F,0x70–0x87,0xBA–0xC0,0xDB–0xDF,0xE2. Esc/Backspace cancel,
Delete clears; Alt/Win and mouse/gamepad binding are not supported.
Use the numeric base VK with VISE `vise.input.is_down(vk)`, require exact
modifier state and a fresh release/press; do not infer input from menu labels.
Use the same set/state acknowledgments as other rows. Existing list setting
values stay zero-based and are never interpreted as a VK. The example
migrates the former Ctrl+Shift+Num preset in memory and writes new bindings
under a distinct storage key.

### Late-loading adapters 
Adapters may include top-level `"request_keybind":true` in their initial
fallback `mcm.v1.register` payload. A host supporting free bindings responds
on its next script tick with topic `mcm.v1.capabilities` and payload
`{"mod_id":"requesting_mod","keybind":true}`. Subscribe to that topic before
the initial registration, check the exact mod_id and boolean, then re-register
with the keybind schema and request_keybind=false. Existing discovery remains
supported; this targeted reply solves registration after the first discovery.
The host deduplicates pending replies by mod ID; no new epoch, unrelated
adapter settings, or retries are affected. Older hosts ignore the extra field.

## Optional session-only setting (additive v1; MCM 0.1.1)

Declare `"session_only": true` on a temporary assignment that must never
be recovered after exit; absent or false preserves existing durable behavior.
It is incompatible with `requires_restart` or `startup_recovery`. MCM still
requires explicit Apply, delivers the ordinary SET after pause and expects
the usual matching STATE acknowledgement. Session-only SET payloads carry
`"session_only": true`; consumers should reject missing markers and any
startup-recovery request, to fail closed on pre-0.1.1 hosts. The mod must not
persist such settings itself. No durable intent is written or recovered,
including legacy journal entries matching a now-session-only registered row.
Mixed Apply is atomic with respect to the ordinary durable journal: if
persistence fails, both kinds of drafts remain unapplied. This is not a
general-purpose action event or a guarantee of restoration after game freeze.

## Optional restart-required setting (additive v1)

A setting may declare `"requires_restart": true` in its registration row.
The optional field must be a JSON boolean; absent or false preserves existing
behavior. Example:

```json
{"id":"renderer_mode","label":"Renderer mode","kind":"list","options":["A","B"],"value":0,"default":0,"requires_restart":true}
```

For such a row the adapter **persists the selected preference** on an accepted
set request; it must not reinitialize unsafe runtime systems. It should read
the saved preference on the next game startup and use that value at runtime.
The state ACK must contain the saved canonical preference, not the older
runtime-effective value, and must report `ok=false` if saving failed.
For durable persistence, do not acknowledge a merely queued write as saved.
Storage and safe runtime effect remain the adapter's responsibility.

MCM marks a restart-required row in the description. Immediately after an
explicit Apply/reset **has been durably journaled**, it displays one localized
notice. This is a confirmation of the approved intent, not a claim that the
paused adapter has executed. No notice for a draft, no-op, or failed journal
write. A later successful ACK of the same approval does not repeat the notice;
a rejected write retains the old value and reports its error.

VISE suspends script ticks in Pause. By default the prompt tells the player to
return to gameplay so the mod can persist the preference before restarting.
A mod may additionally declare `"startup_recovery": true` on a
`requires_restart` row **only** when it can safely initialize the selected
preference during its startup phase, before activating the relevant subsystem.
For an interrupted approved request replayed on the next launch, MCM includes
`"startup_recovery": true` in the matching set payload. That flag is never
included in a normal same-session Apply. The adapter may reply
`"applied_on_startup": true` only if it actually activated the recovered
preference during safe startup initialization. The hub checks this against its
matching pending recovery and supported schema before suppressing a redundant
restart notice. If initialization already finished, persist the next-start
preference and omit or set false on applied_on_startup; another restart is
then genuinely required. Do not shut down or reinitialize active game systems
merely because a request includes the flag.

For Example 0.1.5 the harmless demo theme can safely be recovered before the
first demo input action, within 120 initial script ticks. Real mods should
use their own explicitly bounded startup-initialization policy. The notice
does not quit, launch, or restart the game automatically.

### Interrupted approved requests 
A preference `set` is an idempotent assignment, never an action, grant or
transaction. Adapters must validate on every request and acknowledge their
canonical value. Explicit approved edits may be kept in the user's MCM
pending intent journal across a game exit that occurs before script ticks
resume. On a subsequent launch, MCM sends the pending assignment only when
the same adapter version and setting schema register with the expected
previous value. A different current value is not overwritten; a value already
equal to the requested value needs no request. The journal is not a second
permanent settings store: matching ACK or terminal error retires the entry;
adapters own storage and should not ACK rejected values. This does not certify
asynchronous host file writes. Restart-required behavior remains per-setting. Immediate journal approval
triggers a notice, and startup recovery suppresses a duplicate only if the
adapter confirms actual startup activation.
