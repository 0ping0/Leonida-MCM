# Leonida MCM portable core API v1

**Audience:** MCM maintainers or alternative frontends. Normal Luau and native plugin integration uses only the [event protocol](PROTOCOL.md), not this header.

The header-only C++20 library `source/include/leonida/core.hpp` depends only on the C++ standard library and the bundled nlohmann JSON header. It imports no VISE, operating-system, game, graphics or input API. `localization.hpp` holds portable strings; the VISE bridge retains platform-specific locale persistence, file inventory, native page lifecycle and input sampling. The existing `mcm.v1.*` event names, payloads, limits and settings ownership are unchanged (see PROTOCOL.md). The VISE-backed frontend uses the same Core logic; it is not a second implementation.

## Public source-level host interface
`mcm::Session::api_version == 1`. Recompile consumers for future core ABI changes; no stable binary C++ ABI is promised. A host owns the Session on a single serialized thread and provides a monotonic clock, I/O transport and UI. No external transport callbacks occur inside Session. Keep UI, network and persistence outside the core.

- `Session(seed)`: a host-selected positive request-ID seed, below 2^53. Use a fresh seed for a new session if old messages may arrive.
- `receive(topic, json)`: accept only register/unregister/state topic JSON objects. True means syntactically accepted for validation, not that every schema/state was applied. Inspect `registered()` and `state()` to learn the result.
- `tick(steady_clock::time_point)`: process discovery, ACK deadlines and queued edits. Drive regularly; timeouts use 180 callbacks, discovery expiry 120 callbacks, matching existing protocol. Call `take_commands()` after edits and ticks, deliver each topic and JSON payload to the adapter; call `delivery_failed(command)` if transport rejects. Never retry a failed set automatically.
- `registered()`: read-only snapshot view of all accepted adapters (including no-config mods). `pages()` lists every configurable mod by ID. `select_page(id)` / `move_page(delta)` selects and wraps. No 8-tab limit in this abstraction; 16 modules / 128 total configurable+informational rows, 16 settings per mod, 4 sections are safety bounds. References/pointers are borrowed until next mutating call. The inventory of arbitrary installed files remains host responsibility.
- `edit(setting_id,value)`, `reset_one(setting_id)`, `reset_page()` operate exclusively on the selected mod. A valid edit may be a no-op; reset_page returns accepted row count, not confirmed writes. Settings remain adapter-owned. `state(id)` supplies pending ID, shown value, rejection reason and queued latest edit; `registered()` supplies the last canonical adapter-confirmed value. The next tick reconciles displayed confirmed values after ACK.
- `set_language(Language)`: select English/Russian, 11 other manual locales or Auto; the host optionally persists the preference. `effective_language`, `loc` and `tr` handle resolved language and fallbacks. See [Languages](LANGUAGES.md).
- `discover()`: schedule fresh adapter discovery.

The primary Windows frontend uses VISE native settings registration plus scoped cooperative hooks to expose up to 18 logical pages through eight physical categories. Presentation-only series grouping does not change `Session::pages()` or adapter ownership. A native action row can open an ownership-scoped VISE modal for free keyboard capture. A compatibility renderer retains capture if native operation is unavailable. No game loader or on-disk VISE patch is shipped.

## Build
Portable checks on Linux or Windows:
```sh
cmake -S source -B build -DMCM_BUILD_PLUGIN=OFF -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
The Win64 plugin target is enabled on Windows x64 by default. See the root
README for the tested direct LLVM-MinGW build.

### Optional keyboard binding
The portable core recognizes `Kind::Keybind` and validates its numeric
encoding, but accepts it only when the frontend explicitly calls
`Session::enable_keybinds(true)` before discovery. This emits the additive
`keybind:true` capability; the primary Windows frontend uses a native ACTION row and VISE modal for interactive capture, with compatibility capture as fallback. Capture stages a draft, never commits implicitly. The native Example page with a displayed binding was verified in game; test individual combinations on the target setup. An alternative frontend may leave the capability disabled. `keybind_code` and `keybind_name` validate and format
the supported VK/modifier representation without OS dependencies.

Late opt-in registration with `request_keybind:true` queues one targeted
`mcm.v1.capabilities` command for the next tick. Treat this zero-request-id
command as an ordinary event (distinct from discovery); the frontend
forwards it to the adapter without an acknowledgment or game mutation.

### Optional restart notice

`Setting::requires_restart` is true only for registration rows with
`"requires_restart":true`. The core's `Session::restart_notice_pending()`
reports a coalesced, one-shot notice. The host can queue it immediately after
a changed restart-required preference is durably approved via
`Session::queue_restart_notice()`. It passes informed=true to Session::edit
for that approval so the later matching ACK does not repeat the notice.
Hosts present the notice in their safe UI and call
`Session::dismiss_restart_notice()` on user confirmation. A matching ACK
without a prior notice still raises one if needed. For a registered
startup_recovery setting, edit(startup=true) marks an interrupted startup
request; an exact matching successful applied_on_startup reply suppresses the
notice only for that recovery. No game restart is performed. The flag is
session-only; it is not a game restart operation or persistent state.

### Session-only rows
`Setting::session_only` opts a row out of the frontend durable intent journal. `Session` adds `session_only:true` to outgoing SET; the frontend must never journal or recover it. The adapter also owns non-persistence. This flag cannot be combined with restart/startup recovery. See [the protocol](PROTOCOL.md).

### Version notice (MCM frontend only)
The update check is not part of `Session` or the adapter protocol. The Windows frontend performs one HTTPS GitHub Releases request per game session on a worker; only a validated numeric published version reaches the HUD. A compact localized banner with the original title and status and a small gray 12-second countdown is drawn via the existing overlay; equal or unavailable versions show nothing. No automatic download, installation, or adapter network requests are involved.
