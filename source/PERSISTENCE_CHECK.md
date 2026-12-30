# Persistence and test scope

The MCM owns its language setting and bounded pending intent journal under
the user's local profile, independently of mod-owned configuration. Both use
atomic replacement; language and pending intent writes are read back before
approval. Unapproved drafts never save. Each mod owns its actual side effects
and persistence. VISE's package-scoped storage generally writes to the
configured scripts directory's .data folder; its set() acknowledges storage
acceptance, which may be asynchronous. Do not treat this as proof of a disk
flush. Verify actual restart behavior when writing an adapter.

Portable core checks validate schema, edits, queued ACKs and timeouts;
the mock overlay test exercises menu input, scope, real file-backed language
and pending intent recovery, immediate restart notice and startup recovery
acknowledgment. The mock Luau example tests verify preference behavior on
a new script instance, invalid values, rejected writes and input bindings.

Optional isolated source probes against VISE v1.2.1:

    ST=/path/to/VISE-1.2.1/plugins/luau/src
    g++ -std=c++20 -O1 -pthread -DVISE_STORAGE_TEST -I "$ST" tests/vise_storage_async_probe.cpp "$ST/storage.cpp" -o /tmp/vise_async_probe
    TMP=$(mktemp -d)
    mkdir "$TMP/scripts"
    /tmp/vise_async_probe "$TMP/scripts"

This confirms acceptance can precede physical storage, then verifies a new
storage instance after flush. Do not run probes against an actual game
directory. Native GTA/Windows testing is required for every new host or
adapter version; individual alternative runner/controller setups are not
guaranteed.

## 0.1.1 session-only check
The actual adapter approval/flush/STATE/reset regression verifies a temporary
request has no on-disk intent, even on abrupt exit before the game tick.
A legacy mixed journal recovers only the registered durable row and retires
the session-only row. A failed mixed durable save leaves both drafts pending.
The ordinary interrupted Apply, restart, language and force-stop tests remain.
