# Persistence and verification — 0.1.3

For maintainers: what is saved, how it is tested, and what still requires GTA. For adapter-facing behavior see [protocol](PROTOCOL.md).

## Ownership and lifetime

MCM owns its language preference and a bounded pending-intent journal in the local user profile. Explicit approval uses atomic replacement and verifies writes. Unapproved edits, capture results and resets remain drafts; Back discards them. Event adapters own actual side effects and persistence. VISE package storage acceptance may precede disk flush, so always verify a restart. Session-only rows are excluded from the journal and recovery. The journal replays only an eligible approved durable intent that matches adapter version, schema and expected previous state; an externally changed value is never overwritten. The explicit `startup_recovery` flag applies only to a validated early initialization procedure.

Declarative INI configuration is separate: the package opts in to a specific existing file and keys. A background worker validates the whole snapshot before backing up and atomically replacing the INI; no arbitrary file edits, no auto replay of interrupted INI writes, and no dynamic game code execution. A rejected write leaves the previous value. See [INI](DECLARATIVE_INI.md).

## Verified in real GTA — 0.1.3 baseline
Windows x64, VISE 1.3.0: project owner confirmed all three folder examples and other script mods registered after enabling Luau Watch. Logs show 11 logical tabs; native C++ and Luau SET/ACK; successful JSON INI Count and Level saves and a subsequent startup reading Count=7 and Level=0.2. This confirms guarded write and restart for that example; no claim that every file or mod is compatible. Repeated `0xC000001D` exceptions at `luau-watch` in the VISE/game module remained, with much reduced log flooding; cause not established. No MCM INI-save errors in the confirmed run. Author accepted automatic discovery limited to active packages. Website row was visible; actual external browser opening was not separately confirmed. The compact notification was subsequently confirmed by the author in GTA; example HUD gating revision has build/mock coverage only.

## Historical game verification — 0.1.2

Target: Windows x64, GTA VI build 1.0.2.1, VISE 1.2.2. The stable native-recovery baseline was tested by the project owner: the primary native screen opened repeatedly, the game-rendered Apply action worked on keyboard/controller, group/row reset was exercised, a GatorBull language change was acknowledged, settings survived a new game launch, and persisted Auto correctly detected Russian. Two final logs (approximately 30/38 KB) contained no ERROR lines. Prior independent-nine-tab prototype was tested after moving a slider; it had no row overlap. Test scope is not every mod/locale/runner. VISE 1.2.5 had an unrelated log-flood regression on that setup and is not certified.

The final 58,635-byte log (538 lines, no ERROR entries) confirmed nine logical tabs prepared, native key capture opened and staged, Native Apply: 6, acknowledgment of all six Example preferences and the restart-required notice. The game screenshot shows the selected L binding in the right-hand description. The capture uses an existing ACTION row and documented modal, then stages the chosen chord without committing until Apply. The owner reported overall stable behavior and confirmed the restart-required status note at the bottom of the native screen. All supported key combinations and individual Example HUD scenarios still need setup-specific verification. If the title denies the modal, compatibility capture remains available rather than forcing an unverified call. No additional title input hooks are required.

## Portable checks

Eleven C++ regression targets: automatic INI, core, pause overlay, declarative INI, UI feedback model, native apply/hold, native polish, layout, snapshot, registration and adapter. Native integration exercises the same model with a mock VISE API. Tests cover 18 logical tabs, independently scoped sections, series members with duplicate setting IDs, actual row ownership, stale generations, draft/commit/ACK, journal failure, restart/session-only, language tokens, Auto fault suppression, modal accept/neutral drain/clear/cancel/failure and keyboard bindings. These tests do not invoke the game. Win64 ASI build and expected plugin exports are verified. No simulated test is a live GTA test.

Optional isolated VISE storage verification (do not run against a real game directory):

```sh
ST=/path/to/VISE-1.2.1/plugins/luau/src
g++ -std=c++20 -O1 -pthread -DVISE_STORAGE_TEST -I "$ST" source/tests/vise_storage_async_probe.cpp "$ST/storage.cpp" -o /tmp/vise_async_probe
TMP=$(mktemp -d)
mkdir "$TMP/scripts"
/tmp/vise_async_probe "$TMP/scripts"
```

The GitHub release check performs one background HTTPS request per session and draws a compact HUD banner with a small gray localized countdown (12 seconds) only when a validated older/newer published version differs. It performs no preference write or automatic update. Observed approved journal writes took approximately 18–24 ms in final logs; this is a bounded registration/approval cost, not evidence of recurring gameplay lag. The first-start registration hitch is also measured separately.

## Live verification checklist for a new build

1. Back up `packages/mcm`, replace it with GTA fully closed and launch with VISE 1.3.0. Record any host exceptions without conflating them with MCM failures; verify `Native settings prepared/opened` appears, and normal Pause Settings still works.
2. Test keyboard and controller navigation, native Apply, Back/discard, short/held action and scoped group reset. Verify settings after a full restart and that a rejected save isn't marked successful.
3. Install the [three independent examples](../examples/README.md) separately, confirm native key action opens capture, release opening key, bind an ordinary key and Ctrl/Shift chord, clear/cancel, Apply and return to gameplay; observe the HUD. Repeat after restart. Test focus loss and timeout. If capture is unavailable, compatibility mode is intentional; record the log.
4. Test optional series package independently, same-named setting IDs in different mods, >8 tabs, and direct INI apply/backups on a disposable config. Test Auto on a second real game locale when available. Do not claim features beyond verified results.
