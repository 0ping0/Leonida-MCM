# Mod series (0.1.3 native UI)
A mod author can opt in to a shared MCM tab. Use the same namespaced series ID and title in each member's `mcm.v1.register` payload or declarative `mcm.json`:
```json
"series": {
  "id": "my-author.native-series",
  "title": "Native Series",
  "title_ru": "Серия Native"
}
```
The namespace precedes the dot. `title_ru` is optional. Mods without series metadata retain standalone tabs. Invalid metadata is ignored; conflicting titles for the same ID fall back to standalone tabs. Directory names and author display names do not automatically group mods.
Each member retains its own `mod_id`, setting IDs, events, configuration and saved values. MCM shows each member under its own heading (member title + subdivision if needed). Presentation grouping does not grant cross-mod permissions, merge settings, or change the event protocol. Resets must target the actual member identity; explicit Apply, validation and discard remain required. Older adapters need no modifications; older MCM versions ignore this optional v1 metadata. Grouping is supported by the native renderer; the compatibility renderer may retain individual tabs. Portable tests verify isolation and up to 18 logical pages; each actual series combination still needs in-game validation. See [the optional four-package test](../source/tests/fixtures/series-test/README_RU.md).
