# Automatic INI discovery (player opt-in)

MCM can discover simple settings without a mod-authored adapter. The
automatic route is deliberately narrower than the normal event protocol or
explicit `mcm.json` declarative adapter: a third-party INI does not expose a
schema, valid ranges, defaults, or safe reload semantics.

## Use it

1. Start the game once. In **Installed mods**, the selected package's
   description shows a detected INI filename and compatible switch count.
   This detection is informational; it does not create an editable page or
   change any file.
2. With the game closed, create `packages/mcm/auto-ini.txt` if it does not
   exist. One exact package ID and detected file name per line, separated by
   an equals sign. For example, if the installed package folder is
   `sample_hud` and the file is `Settings.ini`:

   ```ini
   ; Owner-side opt-in; modify only packages you trust.
   sample_hud=Settings.ini
   ```

   The package ID is the folder name and must match its
   `vise.mod.json`; file names and IDs are exact, including case.
   No mod author changes or generated `mcm.json` are needed. Do not copy
   somebody else's consent file. This file is not included in the release
   archive and should be preserved during MCM updates.
3. Restart the game. Supported switches get a normal MCM settings page.
   Modify a switch, use **Apply**, return to gameplay so MCM can write,
   then restart again. Reopening a menu alone does not write settings.
4. To revoke consent, remove the line with the game closed and restart.
   Existing configuration values are not restored automatically; a prior
   `mcm-*.bak` file may be used for manual rollback while the game is closed.

## Scope and safeguards

- Only an active VISE package under the verified default `packages/` root
  with a matching `vise.mod.v1` manifest and exactly one ordinary top-level
  INI file is eligible. Multiple candidate files, unsafe paths (including
  symlinks/junctions/hard links), unsupported encodings, technical filenames,
  oversized files, malformed/duplicate sections or keys are not inferred.
  Legacy flat ASI/DLL/Luau files remain visible in the read-only inventory;
  MCM does not assume which configuration file belongs to them.
- Discovery is an initial bounded snapshot (at most 64 top-level entries per
  package, 16 KiB per INI and at most 512 lines). It does not expose the raw
  configuration or sensitive value strings. Editing is limited to 4
  opt-in automatic mods, at most 16 settings and 4 sections per mod and the
  existing global MCM capacity. The limit does not override explicit adapters.
- Only a deliberately constrained set of common user-facing boolean keys
  in recognizable sections is supported (e.g. `Enabled`, `ShowHUD`,
  `ShowFPS`, `EnableMusic`). Values must be `true/false`, `True/False`,
  `TRUE/FALSE`, or `0/1` on those known boolean keys.
  Their existing representation is preserved. Unknown keys, ambiguous
  numbers, arbitrary strings, paths, credentials, technical/state fields,
  and numerical ranges are not exposed as editable controls. Full support
  for those settings requires a documented adapter or explicit declaration.
- A mod's own event adapter or any explicit `mcm.json` takes precedence.
  The automatic feature never creates or modifies a mod-authored declaration,
  and a real event adapter that registers later can reclaim an automatic
  slot. No duplicate pages are necessary.
- **Reset** on an automatic switch restores its value at MCM startup,
  not an unknown factory default. Every successful setting change requires
  a game restart; MCM does not invoke unknown reload functions.
- The existing local INI worker guards the initial bytes, manifest, owner
  consent and absence of an explicit declaration, preserves comments and
  formatting, and creates a backup before a replacement. A conflicting
  external edit or change in consent is rejected until restart. Interrupted
  automatic INI writes are not replayed. Editing still relies on the
  game's ordinary mod trust model, not an isolation sandbox.

The inventory uses actual manifest or PE resource versions where available;
INI values and filenames are never treated as proof of the installed mod
version.
