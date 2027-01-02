# Leonida MCM Example 0.1.7

The full Luau developer template for Leonida MCM. Original target VISE 1.2.2; included for testing with MCM 0.1.3 and VISE 1.3.0, whose prior example-layout integration was confirmed in GTA; the HUD-only revision is not visually verified. **Not required and not installed by default.** The example now draws a small, read-only demonstration card in the upper-right of gameplay, so accepted preferences produce visible results instead of just log messages. It changes no GTA gameplay, saves, money, language, or other mods, and consumes no game input.

## Install / update (flat scripts)

Close GTA. If the previous package edition is installed, back up and remove `packages/leonida_mcm_example` from the active packages directory (keep it outside VISE's watched folders). Copy the source file `leonida_mcm_example.luau` (or `scripts/leonida_mcm_example.luau` from the prebuilt archive) to `<VISE>/scripts/`. If replacing a prior flat edition, back up that file first. Do not install both editions simultaneously: they share MCM ID `leonida_mcm_example`. The unchanged filename stem matches the former package ID, keeping VISE's flat storage identity; keep a copy of existing storage before moving. No `vise.mod.json` is required. To uninstall, close GTA and remove only this script; keep your data if desired.

## See each setting work

Open Leonida MCM → Leonida MCM Luau Example, edit values, then **use the displayed Apply action and return to gameplay**. The card reflects accepted, active preferences, not menu drafts.

| Setting | Visible result |
|---|---|
| Demo enabled (default On) | Shows/hides the entire card. Off also stops demo input polling. |
| Example integer (0–10, step 2; default 4) | Fills exactly that many of ten tiles. |
| Example factor (0–1, step 0.1; default 0.5) | Fills an independent meter from 0% to 100%. |
| Example theme (Dark/Light; default Dark) | Changes the card background and text colors **after restarting GTA**. The MCM shows the saved choice immediately. |
| Demo hotkey (default Unbound) | Select the free-key binding if supported, clear/cancel with MCM's displayed controls, Apply and return to gameplay. Release, then press the chosen chord: purple pulse and an increased pulse counter. |
| Demo controller profile (default Disabled) | Select LB + RB / L1 + R1, LS + RS / L3 + R3, or LB/L1 + D-pad Up. Apply, return to gameplay, release both buttons and then press the pair together: teal pulse and increased counter. |

Keyboard and controller settings are independent. Holding either input does not repeat the pulse. Older MCM versions get the original Ctrl+Shift+Num 1/2/3 preset list. Choose inputs that do not conflict with your own bindings; the example does not suppress or remap game input. The pulse counter is transient, not saved. Zero tiles or a zero meter are deliberate visible states.

A supported VISE `vise.ui` overlay is needed to see the card. It uses simple documented draw primitives, no game-native calls or custom assets. If the overlay is disabled/unavailable, the adapter and diagnostic input logs still work normally. The card draws after script ticks resume; it stops after a short gap without ticks (such as Pause). Its short preview labels are language-neutral technical English; MCM's setting labels and help remain bilingual EN/RU.

**Restart test:** change the theme, Apply, leave Pause and restart the game; the card should use the new palette and all six accepted settings should be retained. The restart notice means a preference was saved, not that the current effect changed. Startup recovery may activate the saved theme during the next launch before normal input begins.

## Adapt your own mod

Start with [GETTING_STARTED.md](GETTING_STARTED.md), or the minimal, non-installed one-switch sample `minimal_adapter.luau`. The source `leonida_mcm_example.luau` is annotated and installs under VISE scripts. The registration includes optional `website` metadata, but MCM 0.1.3 does not attach it to a flat inventory file because a manifest-backed association is absent. In a packaged version, a supported author URL can be displayed. Keep your own unique stable event ID. Keep unique IDs, canonical values, validation, persistence and replies; change the visual demo to your own behavior. Ordinary settings and the optional free-keybind handshake are still the same `mcm.v1` protocol. MCM is not a hard dependency.

Mock tests (Luau command-line VM):

```sh
python3 tests/test_example.py /path/to/luau
python3 tests/test_visual.py /path/to/luau
python3 tests/test_minimal.py /path/to/luau
```

The tests run the actual script with mocked VISE storage/events/input/drawing. They verify the six visible behaviors plus the existing contract. Actual rendering and device behavior in GTA still require live testing.

HUD visibility is gated by a recent documented VISE script tick (350 ms); this is not a direct Pause-state API. The actual hiding behavior depends on ticks stopping in Pause.
