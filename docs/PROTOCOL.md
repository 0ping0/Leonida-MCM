# MCM event protocol v1

[Русский](PROTOCOL_RU.md) · [Quick start](../examples/Scripts/GETTING_STARTED.md) · [Native adapter](NATIVE_ADAPTER.md) · [Core API](CORE_API.md)

## Contract

Use VISE's local event bus: Luau `vise.events.on/emit` or native host `subscribe_event/emit_event`. An adapter describes its settings; MCM creates the controls and sends only approved assignments. The adapter owns storage, validation, defaults, input and runtime effects. Keep the mod functional if MCM is absent. Never use the bus as authentication or execute commands received through it.

## Events and order

| Topic | Sender → recipient | JSON payload (required fields unless stated) |
| --- | --- | --- |
| `mcm.v1.discover` | MCM → adapters | `{}` or `{"keybind":true}` |
| `mcm.v1.register` | Adapter → MCM | `{"mod_id":"my_mod","title":"My Mod","version":"1.0","settings":[...]}` |
| `mcm.v1.capabilities` | MCM → specific adapter | `{"mod_id":"my_mod","keybind":true}` (optional negotiation) |
| `mcm.v1.set` | MCM → adapter | `{"mod_id":"my_mod","id":"enabled","value":true,"request_id":123}` |
| `mcm.v1.state` | Adapter → MCM | `{"mod_id":"my_mod","id":"enabled","value":true,"request_id":123,"ok":true}` |
| `mcm.v1.unregister` | Adapter → MCM | `{"mod_id":"my_mod"}` |

1. Load your settings, subscribe to SET/DISCOVER (and CAPABILITIES if using free keys), then register. Register again every DISCOVER; unregister on unload. Discovery runs on the first script tick and every 30 seconds; adapters have 120 script callbacks to respond before stale registrations are removed.
2. The user edits a draft in Pause. The game-displayed Apply action approves it; holding the supported mapped action stages a single-row default. Group reset stages only the selected mod, even in a series. Back discards unapproved drafts. Resets become SET assignments only after Apply. In the compatibility renderer follow its displayed controls. VISE script ticks can stop while Pause is open.
3. Validate every SET: correct mod ID, setting ID, positive integer request ID ≤ 2^53−1, exact type, bounds, lifecycle/availability. Apply or persist safely, then return STATE with matching request ID and **canonical actual value**. `ok=false` with the actual retained value and optional `reason`/`reason_ru` when rejected. Never ACK a rejected write as success.
4. MCM tracks one outstanding request per row, retaining only the latest queued additional edit. Nonmatching or late ACKs are ignored. After 180 callbacks with no reply it reverts to last confirmed value and schedules discovery; it does not automatically retry SET. To report an external change, send STATE without `request_id` (when no request is pending) or re-register the same schema with updated values.

SET is an idempotent assignment, not an action, reward, money transfer or game-save edit. Resets across rows may partially succeed if one adapter rejects; they are not transactions. Never infer settings from arbitrary files.

## Registration schema

```json
{
  "mod_id": "my_mod",
  "title": "My Mod",
  "title_ru": "Мой мод",
  "version": "1.0",
  "settings": [
    {"id":"enabled","label":"Enabled","label_ru":"Включено","kind":"bool","value":true,"default":false,"section":"General","section_ru":"Основное","help":"Enable the feature."},
    {"id":"amount","label":"Amount","kind":"int","min":0,"max":10,"step":2,"value":4,"default":4},
    {"id":"intensity","label":"Intensity","kind":"float","min":0,"max":1,"step":0.1,"value":0.5,"default":0.5},
    {"id":"profile","label":"Profile","kind":"list","options":["Low","High"],"options_ru":["Низкий","Высокий"],"value":0,"default":0}
  ]
}
```

| Field | Required? | Rule |
| --- | --- | --- |
| `mod_id`, `title`, `settings` | yes | Unique stable mod ID, base title, array of rows. Use actual manifest ID if packaged. |
| `version` | recommended | Actual adapter version; empty is accepted, but keep a real version for schema/pending recovery. |
| `website` | no | Official project page; validated display-only metadata, not a command or setting. |
| `id`, `label`, `kind`, `value`, `default` | yes, per row | Stable setting ID, base label, type, canonical current and factory value. |
| `section`, `help` | no | Group (default `General`), right-side description. |
| `title_ru`, `label_ru`, `section_ru`, `help_ru`, `options_ru` | no | Optional translations. |
| `requires_restart`, `startup_recovery`, `session_only` | no | Boolean behavior flags; see below. |
| `series` | no | Optional shared-tab metadata: stable namespaced ID and title. See [series](SERIES.md). |

`settings: []` or an empty object `{}` is accepted for an adapter without configurable rows; it does not create a mod settings tab. Installed mods can be shown separately by read-only package/file inventory. Registration is not necessary for ordinary detected installed mods.

**Optional official website (0.1.3):** add `"website": "https://github.com/OWNER/REPOSITORY"` to `vise.mod.json`, the top-level registration, or `mcm.json`. Permitted literal HTTPS URL shapes: `https://github.com/OWNER/REPOSITORY` (optionally `/releases`) and `https://vise.website/mod/slug`. No queries, fragments, percent escapes, alternate hosts, ports, credentials or other schemes. A valid manifest URL takes precedence; a registration URL is used only for the exact active manifest package ID (a flat native/script filename is not an authoritative ID). Invalid/absent metadata leaves the inventory row informational and does not invalidate settings. A linked row displays the destination domain, description/version and browser-action help. The user must activate the native ACTION row (or explicit Accept in the compatibility screen); navigation, Apply and startup never open it. No network checks or downloads are performed by MCM. The OS opens the URL using the default browser. URL shape validation does not establish author identity, content or availability; authors should declare their own project page only. The optional field is safe to omit for older adapters.

### Types

| `kind` | Value/default | Extra fields / constraints |
| --- | --- | --- |
| `bool` | JSON `true`/`false` only | None. |
| `int` | Whole number, ±1e9 | `min`, `max`, `step`: whole numbers; grid from min, max endpoint allowed. |
| `float` | Finite number, ±1e6 | Finite `min`, `max`, `step`; values in range (not forced onto a grid by core). Use tolerance or canonicalize your own increments; native slider can use binary32. |
| `list` | Zero-based whole-number index | Nonempty `options` array (max 12); index 0 is first. Controller profiles are lists. |
| `keybind` | Whole-number VK encoding | Only after capability negotiation; no extra type fields. |

For both sliders `max > min`, `0 < step ≤ max−min`, and values/default in range. Float bounds must remain distinct and step positive when represented as binary32. Rejected schemas do not replace the last valid registration.

### Localization

Required `title`, `label`, and for lists `options` are plain strings/array of strings in the adapter's primary language, even for one-language mods. Do not provide only `_ru` keys or nested language objects. Optional invalid/missing translations fall back to base text; mismatched or invalid `options_ru` falls back as an entire array. Keep indices, IDs, canonical sections and semantics stable. MCM groups by canonical section, then localizes. On rejection `reason_ru` is optional; Russian UI otherwise shows a generic message, with the original reason logged. MCM 0.1.3 localizes its own interface in 13 languages plus Auto. For mod content, effective Russian uses valid `_ru` fields and other locales use the base text. MCM's internal language setting is not an adapter row and no language is transmitted to adapter code.

### Limits (UTF-8 bytes unless stated)

| Item | Maximum / requirement |
| --- | --- |
| Registered modules | 16; 128 total configurable + informational rows (empty registration counts as one). |
| Rows and sections per mod | 16 rows, 4 distinct canonical sections. |
| IDs | 1–64; ASCII A–Z, a–z, 0–9, `.`, `_`, `-`. |
| Title, label, section | 96; nonempty. |
| Help / version / option / rejection reason | 240 / 64 / 64 / 120, respectively. |
| List options | 1–12; nonempty. |
| Event payload | ≤32 KiB JSON object; max container depth 8; stay below VISE Luau 512 data-node cap. |

No control characters. Keep payloads compact. All values are primitive JSON and adapter-owned. Duplicate IDs from different adapters conflict by design.

## Behavior of approved changes

| Flag | When to use |
| --- | --- |
| none | Normal preference. Validate, persist using your storage, apply when safe. |
| `session_only:true` | Temporary assignment, never written to/replayed from MCM's durable journal. Adapter also must not persist it. |
| `requires_restart:true` | Persist the selected next-start value; leave unsafe existing systems untouched. |
| `startup_recovery:true` | Only together with `requires_restart:true`, and only if activation during safe initialization is implemented. |

All flags must be JSON booleans. `session_only` cannot coexist with either restart flag. A session-only SET carries `"session_only":true`: reject missing marker (older hosts) and any startup-recovery request. Mixed Apply is atomic only with respect to the MCM journal: a failed durable journal write leaves all drafts unapproved. Legacy journal entries matching a now-session-only row are retired. This does not guarantee restoration after a freeze.

For `requires_restart`, STATE must report the canonical selected/saved preference, not the older active runtime value. Report failure if storage rejects; do not claim a queued write has flushed. MCM reports restart required immediately after an explicitly changed restart-required preference is durably journaled, not after adapter execution. The native frontend displays a status note; the compatibility screen has a confirmation alert. No notice for a draft, no-op or journal-write failure. Later success ACK does not repeat it. Return to gameplay before restarting so VISE can deliver SET. MCM never restarts the game.

### Interrupted Apply and startup recovery

MCM may retain only explicitly approved durable intents across an interrupted game exit. A replay is eligible only when the same adapter version and setting schema register and the actual value equals the expected previous value. If already equal to requested value, no request is needed; if changed externally, do not overwrite it. Matching ACK or terminal error retires the intent. The journal is not a permanent mod settings store.

For a recovered `startup_recovery` row, SET adds `"startup_recovery":true`; ordinary same-session Apply does not. Reply `"applied_on_startup":true` only after genuine safe startup activation. MCM suppresses a redundant restart notice only for the matching eligible recovery. If initialization already ended, save the next-start preference and omit/false `applied_on_startup`; another restart is required. Do not reinitialize an active subsystem just because this flag arrived. The harmless Example theme allows a bounded early window (120 initial script ticks before demo input); real mods need their own validated policy.

## Free keyboard binding (optional)

1. Start with a preset `list` (or omit the row). Publish `kind:"keybind"` only after MCM sends `discover {"keybind":true}`. Older hosts send `{}`.
2. For adapters loading after the first DISCOVER: add top-level `"request_keybind":true` to the fallback registration and subscribe to CAPABILITIES before registering. A supporting host responds next script tick with `{"mod_id":"my_mod","keybind":true}`. Verify target/boolean, re-register free-key schema with request_keybind=false. Older hosts ignore this field. Requests are deduplicated by mod ID.
3. `value`/`default` encode `0` = unbound, otherwise Windows VK low byte OR `0x100` Ctrl OR `0x200` Shift. Example Ctrl+Shift+Num1 = `0x361` (865). Allowed base keys: `0x09,0x0D,0x20–0x28,0x2D,0x30–0x39,0x41–0x5A,0x60–0x6B,0x6D–0x6F,0x70–0x87,0xBA–0xC0,0xDB–0xDF,0xE2`. Escape/Backspace cancel, Delete clears. Alt/Win, mouse and free gamepad capture are unsupported.
4. Decode the low-byte VK for `vise.input.is_down(vk)` and check exact modifier state plus a fresh release/press; don't use the rendered label. Adapter owns binding, conflict checks and persistence. Legacy list index is not a VK; migrate separately as in Example. SET/STATE are unchanged.

The native capture (0.1.2 and later) uses an ACTION row and VISE alert: choosing a key only stages a draft, and explicit Apply emits the usual SET. A fallback renderer is available if the modal cannot open. No adapter changes are required.

For a minimal runnable pattern see [one switch](../examples/Scripts/minimal_adapter.luau); the full annotated Example demonstrates the five control types, profile selection, restart and capability negotiation. No game hooks or global input suppression are necessary.

## Optional series metadata (introduced in 0.1.2)
See [Mod series](SERIES.md). The optional series object affects only tab presentation; commands continue to target individual mod and setting IDs.
