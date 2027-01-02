# Leonida MCM Native C++ Example — 0.1.1

[Русский](README_RU.md) · [Leonida MCM project](https://github.com/0ping0/Leonida-MCM)

An independent, small C++20 native ASI teaching mod for the documented VISE event/HUD API and Leonida MCM 0.1.3. It does not import MCM internals or invoke game natives. It is intentionally **session-only**: it changes only its own demonstration overlay; no settings, game files, or saves are written. It is separate from the Luau Example and may be installed alongside it.

## Install and try

1. Close GTA VI. Keep your existing VISE and MCM backups. The test target is Windows x64, VISE **1.3.0**, Leonida MCM **0.1.3**. The prior flat example successfully registered and acknowledged changes in GTA; the HUD heartbeat revision is not visually game-tested.
2. If the earlier package edition is installed, move `packages/leonida_mcm_native_example/` outside VISE as a backup. Copy the compiled or prebuilt `plugins/LeonidaMCMNativeExample.asi` into `<VISE>/plugins/`. Back up an existing flat ASI first. Do not install both editions simultaneously: they have the same event ID. No `vise.mod.json` is required.
3. Launch the game normally. The small purple panel labeled **Native C++ Example** is on the left side, separate from the Luau Example's upper-right HUD. The overlay is gated by a recent script tick and hides after 350 ms of inactivity; it never hides other HUDs. This is not a direct Pause-state API.
4. Open Leonida MCM → Leonida MCM Native C++ Example. Change a field and press Apply. Return to gameplay for VISE's deferred SET delivery.
5. Check the visible results:

| Setting | Default | Effect |
|---|---:|---|
| HUD enabled | On | Hides/shows only the C++ Example panel. |
| Filled tiles | 4 | Highlighted tiles, 0 to 10. |
| Indicator intensity | 60% | Fills the bar 0–100%, in 5% steps. |

Back without Apply does not change the HUD. Restarting the process restores the example defaults. Without MCM, the same HUD uses defaults, and no UI integration is needed. Older MCM versions which do not send `session_only:true` cannot change these settings; the example rejects those writes instead of pretending they persist. To remove the example, close the game and remove only `plugins/LeonidaMCMNativeExample.asi`.

## Source layout

- `main.cpp`: VISE entrypoint and shutdown exports, independent package identity.
- `example.hpp`: three settings, strict target/type/request/range checks, registration, deferred STATE ACK, and draw-only HUD.
- `tests/mock_host.cpp`: fake ABI host, all callback tests; no game runtime or browser needed.
- `version.rc`: standard Windows file/product version metadata read by MCM without loading the ASI.
- `include/vise.h`: bundled public MIT VISE C ABI header (host ABI 1.4 prefix used). `include/nlohmann/`: MIT JSON parser. Licenses are included under `licenses/`, plus the source license at the example root. No VISE or game binaries are bundled.

## Build yourself (Windows PowerShell, x64)

In a PowerShell Developer session with CMake and an x64 C++20 toolchain, from this example folder:

```powershell
cmake -S . -B .\build-native -A x64 -DEXAMPLE_BUILD_PLUGIN=ON
cmake --build .\build-native --config Release
ctest --test-dir .\build-native -C Release --output-on-failure
cmake --install .\build-native --config Release --prefix .\build-native\install
```

The installable files are now in `build-native/install/plugins/`. You can copy that package to VISE instead of the prebuilt one (only this unique ID, not MCM or the Luau Example). `-A x64` is for the Visual Studio generator. For LLVM-MinGW use its CMake toolchain or compile directly with its `x86_64-w64-mingw32-clang++` driver:

```powershell
New-Item -ItemType Directory -Force .\dist\plugins | Out-Null
x86_64-w64-mingw32-windres .\version.rc -O coff -o version.o
x86_64-w64-mingw32-clang++ -std=c++20 -O2 -shared -static -I.\include .\main.cpp version.o -o .\dist\plugins\LeonidaMCMNativeExample.asi
```

The prebuilt ASI was cross-compiled for Windows x64 with LLVM-MinGW and statically linked C++ runtime. The portable tests can run without Windows or GTA:

```sh
cmake -S . -B build-tests -DEXAMPLE_BUILD_PLUGIN=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

The optional `tests/mcm_core_compat.cpp` verifies the same registration and SET/ACK against an actual Leonida MCM 0.1.3 source checkout. It is not a dependency of the example or default tests. With that source tree two levels above, use a C++20 compiler, for example:

```sh
g++ -std=c++20 -Iinclude -I. -I../../source/include tests/mcm_core_compat.cpp -o mcm_core_compat
./mcm_core_compat
```

## Adapting your own native mod

Change `ModId`, title, version, version resource, defaults and registration schema to your own. For this flat ASI the explicit MCM event ID is independent of its filename. For a package, use a matching manifest. The registration includes optional `website`. MCM 0.1.3 does not associate a flat ASI inventory row with event metadata without a manifest-backed association, so a link action is unavailable for this layout. A packaged variant can declare its project URL. You need one canonical settings owner. Subscribe only to DISCOVER/SET, announce on startup and DISCOVER, validate exact target and positive integer request ID, validate incoming type/range, apply idempotently and return the actual canonical value in STATE. A rejected known row returns `ok:false` plus its unchanged actual value; malformed requests/other targets are ignored. Callbacks catch exceptions at the C ABI boundary. HUD reads one atomic snapshot without events, file I/O or gameplay calls. Unload sends UNREGISTER and removes callbacks.

For permanent settings, remove `session_only` only when your mod has its own verified safe storage/validation and can acknowledge real persistence; do not claim a queued write or pretend that RAM survives a restart. This teaching example deliberately does not implement disk storage. See the [event protocol](../../docs/PROTOCOL.md) and [native adapter guide](../../docs/NATIVE_ADAPTER.md). Mock checks and Win64 compilation are not a live GTA/VISE compatibility test.

HUD visibility is gated by a recent documented VISE script tick (350 ms); this is not a direct Pause-state API. The actual hiding behavior depends on ticks stopping in Pause.
