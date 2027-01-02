# Leonida MCM — three examples by VISE installation folder

| Example | Copy into VISE | Integration |
|---|---|---|
| [Packages](Packages/README.md) | `packages/leonida_mcm_json_example/` | Explicit JSON/INI declaration; settings displayed after restart |
| [Plugins](Plugins/README.md) | `plugins/LeonidaMCMNativeExample.asi` | Flat C++ ASI using the VISE event API; three session-only HUD settings |
| [Scripts](Scripts/README.md) | `scripts/leonida_mcm_example.luau` | Flat Luau using VISE events; six settings and owned storage |

Close the game. Back up the earlier package editions of Native and Luau outside VISE and remove them from the active packages directory before using the flat editions. They share the original MCM IDs, so never install both versions simultaneously. The JSON INI package ID and configuration format remain unchanged; keep your INI when replacing it. The Luau filename stem matches the earlier package ID; keep existing VISE storage backed up. No manifest is required for the flat editions.

The current MCM 0.1.3 declarative INI path requires a VISE package. Event integration does not. The native ASI contains standard VERSIONINFO (inventory reports 0.1.1.0). Flat Luau registration contains its version, but the file inventory remains unknown without authoritative metadata. Website metadata is not inferred for a flat inventory file; a package manifest can provide the association. No web-based version checks for other mods.

Source files are directly inside each example folder. The prebuilt examples archive uses the installation paths in the table; alternatively build/copy from these sources. No ASI is included in this repository-style source tree.

Three independent original example projects with source, EN/RU docs and checksums. No game state, saves or other mods are changed. The prior folder layout was game-tested; the HUD-only revision passed portable tests and Win64 builds. HUD drawing is gated by a recent gameplay script tick (350 ms); this is not a direct menu-state API and the new hiding behavior has not been tested in GTA. This source-layout change does not change MCM behavior; repository source layout is separate from Release assets.
