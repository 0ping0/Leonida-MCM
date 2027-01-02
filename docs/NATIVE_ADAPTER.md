# Integrating a native VISE plugin

[Русский](NATIVE_ADAPTER_RU.md) · [Protocol](PROTOCOL.md) · [Luau quick start](../examples/Scripts/GETTING_STARTED.md)

A native ASI/DLL with access to the VISE host API uses the same protocol as Luau. MCM does not load a second copy of the binary, infer its INI settings, or expose a C++ ABI for third-party adapters. Simple package-local INI integration is a separate explicit opt-in; see [declarative adapter](DECLARATIVE_INI.md). No dependency on `core.hpp` is needed.

## Steps

1. Use the existing plugin entrypoint and a unique stable MCM mod ID (a matching manifest ID for packages; flat plugins need no manifest); keep your original settings loader. Read the stored preferences before registration.
2. Verify host ABI ≥1.3, the host table has the `emit_event` field and the three event function pointers exist. If not, leave MCM integration disabled and run the mod normally. Include the documented `vise.h` from your SDK.
3. Subscribe to `mcm.v1.discover` and `mcm.v1.set` (also `mcm.v1.capabilities` for optional free keys). Keep the returned handles; check each result. Roll back subscriptions if any fails. Register once initialization completes, and again on every DISCOVER.
4. Parse the borrowed JSON payload inside the callback, checking type, mod ID, setting ID, request ID, bounds, and runtime availability. Callbacks arrive on the script tick thread; do not retain borrowed string pointers. Never throw across the callback boundary.
5. Save/apply safe settings and emit `mcm.v1.state` with the matching request ID and actual value. If your runtime requires another thread, queue your own bounded work and reply only when the canonical result is known. Do not block a game tick on network or long I/O.
6. On shutdown emit unregister and remove all subscriptions before freeing callback state. VISE may stop script ticks in Pause or during teardown: discovery eventually removes stale registrations.

## Minimal native transport pattern (C++)

The following is a transport excerpt, not a second complete mod. `host`, callback user state, JSON parsing, configuration persistence and the callbacks are provided by your existing plugin. Do not hard-code an ABI address or native game function to integrate with MCM.

```cpp
#include <vise.h>
#include <cstddef>
#include <string_view>

vise_str_view_t view(std::string_view s) { return {s.data(), s.size()}; }

bool supports_events(const vise_host_api_v1* h) {
    return h && h->abi_major == 1 && h->abi_minor >= 3 &&
        h->size >= offsetof(vise_host_api_v1, emit_event) + sizeof(h->emit_event) &&
        h->subscribe_event && h->unsubscribe_event && h->emit_event;
}

// on_discover/on_set use: void VISE_CALL callback(void* user,
//   vise_str_view_t topic, vise_str_view_t payload_json);
// Subscribe before registration; store and check both handles.
// h->subscribe_event(h->ctx, view("mcm.v1.discover"), on_discover, user, &discover);
// h->subscribe_event(h->ctx, view("mcm.v1.set"), on_set, user, &set);

vise_status_t emit_json(const vise_host_api_v1* h, std::string_view topic,
                        std::string_view payload) {
    return h->emit_event(h->ctx, view(topic), view(payload),
        VISE_EVENT_EMIT_DEFERRED | VISE_EVENT_EMIT_EXCLUDE_SELF);
}
```

Use a JSON library or serializer, not string concatenation of untrusted labels. The exact JSON schema, ACK and failure cases are in [PROTOCOL.md](PROTOCOL.md). `VISE_EVENT_EMIT_DEFERRED` queues delivery for the script tick; its success means transport accepted, not that MCM received/applied it yet. `EXCLUDE_SELF` avoids your own event handler receiving emitted messages. Free keys, localization, restart and session-only flags behave exactly as in Luau.

For mixed native/Luau architecture, register one adapter with one canonical settings owner. Reuse an existing safe interop boundary between script and plugin; avoid duplicated persistent values and parallel SET responses. Plain standalone ASI plugins without a VISE event API require a compatible adapter, not memory patching or guessed exports.

The 0.1.3 frontend and flat C++ example event path were game-tested with VISE 1.3.0. See the [complete C++ example](../examples/Plugins/README.md). The standalone ASI version comes from standard PE VERSIONINFO if present. A website row requires manifest-backed identity; no automatic flat-file association is inferred. Native UI hooks are internal to MCM; adapters need only the event API. For optional shared tabs see [series](SERIES.md). Check the native SDK version in your target VISE build and verify actual GTA behavior. This guide describes the documented ABI; it is not a claim that every standalone ASI automatically supports MCM.
