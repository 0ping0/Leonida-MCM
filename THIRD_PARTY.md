# Third-party notices

Leonida MCM source code is provided under the MIT license at the repository root.
## Components and licenses

Other components retain their own licenses:

- **VISE SDK** from [VISE v1.2.0](https://github.com/letilav0/VISE/tree/v1.2.0),
  with the official [VISE v1.3.0 Game UI header](https://github.com/letilav0/VISE/blob/v1.3.0/core/include/vise/game_ui.hpp), MIT © 2026 letilav0. Original SDK header notices are in source/include/vise/LICENSE
  and licenses/VISE-MIT.txt. The package requires VISE, but does not distribute
  VISE or ViceHook binaries.
- **nlohmann/json 3.11.3**, MIT © Niels Lohmann. See source/include/nlohmann/LICENSE
  and licenses/nlohmann-json-MIT.txt.
- **Oswald Bold**, © 2016 The Oswald Project Authors, SIL OFL 1.1. The
  modified and renamed Leonida Condensed Bold font is distributed with
  Oswald-OFL.txt; see source/tools/make_condensed_font.py. All font assets remain
  under the OFL.
- **LLVM-MinGW 20261215, UCRT, x86-64**, the build toolchain. The Windows plugin
  statically links runtime components; the accompanying licenses/LLVM-LICENSE.txt,
  licenses/MinGW-w64-runtime.txt and licenses/winpthreads.txt contain the
  corresponding redistributed runtime notices. No compiler or Windows system
  DLL is bundled. XInput is loaded from the system at runtime. The release check uses Windows WinHTTP; no Windows DLL is redistributed.

## Distribution boundaries

The UI uses VISE's documented pause, settings-page, drawing, events and cooperative hook facilities. The MCM binary contains its own narrowly scoped, signature-checked native UI integrations; no modified VISE binary, game assets/executables, extracted fonts, private local skin, save data or launcher files are included. Optional local conversion
tools process resources the player supplies locally; their outputs are not
part of this distribution. GTA and associated marks belong to their owners.
