# Leonida MCM Example 0.1.6

An optional developer template for Leonida MCM and VISE 1.2.2. **Not required and not installed by default.** The example now draws a small, read-only demonstration card in the upper-right of gameplay, so accepted preferences produce visible results instead of just log messages. It changes no GTA gameplay, saves, money, language, or other mods, and consumes no game input.

## Install / update

Close GTA, back up your existing `packages/leonida_mcm_example` outside `packages`, and copy only this archive's `packages/leonida_mcm_example` to VISE's packages directory. The folder and storage keys have not changed. Do not copy the example over `packages/mcm`. To uninstall, close GTA and remove only the example package.

## See each setting work

Open Leonida MCM → Leonida MCM Example, edit values, then **use the displayed Apply action and return to gameplay**. The card reflects accepted, active preferences, not menu drafts.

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

Start with [GETTING_STARTED.md](GETTING_STARTED.md), or the minimal, non-installed one-switch sample `tutorial/minimal_adapter.luau`. The real installable `packages/leonida_mcm_example/scripts/main.luau` is annotated. Keep unique IDs, canonical values, validation, persistence and replies; change the visual demo to your own behavior. Ordinary settings and the optional free-keybind handshake are still the same `mcm.v1` protocol. MCM is not a hard dependency.

Mock tests (Luau command-line VM):

```sh
python3 tests/test_example.py /path/to/luau
python3 tests/test_visual.py /path/to/luau
python3 tests/test_minimal.py /path/to/luau
```

The tests run the actual script with mocked VISE storage/events/input/drawing. They verify the six visible behaviors plus the existing contract. Actual rendering and device behavior in GTA still require live testing.
