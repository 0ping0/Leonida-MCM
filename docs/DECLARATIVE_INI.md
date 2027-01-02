# Simple configuration integration (0.1.3)

If your VISE package already reads an INI, no event adapter is required for basic file-backed preferences. Place an opt-in `mcm.json` beside your existing `vise.mod.json` and INI in `packages/<mod-id>/`. The package manifest ID must exactly match the folder name. Only active packages in the default VISE package root are supported. Copy the example declaration (not the example configuration) and change the INI name and explicitly allowed section/key pairs.

```json
{
  "schema": "leonida.ini.v1",
  "ini": "settings.ini",
  "settings": [
    { "section": "General", "key": "Enabled", "default": true },
    { "section": "General", "key": "Intensity", "default": 50, "min": 0, "max": 100, "step": 5 }
  ]
}
```

- The INI must already contain every declared key. Omit section for keys before the first section. One package-local INI filename, no directories, links, or other packages; maximum 16 KiB per manifest/file and 16 declared settings.
- Type is inferred from default: JSON boolean, integer, or decimal (e.g. 1.0). Numeric fields require explicit min, max and step. Existing values and defaults must fit the declared type/range; booleans accept true/false or 1/0. Keys and optional IDs use letters, digits, dot, underscore and hyphen. IDs default to keys and must be unique. For repeated keys across sections use distinct IDs.
- Optional top-level `website` follows the [same allowlist and explicit browser action](PROTOCOL.md#registration-schema); a valid manifest URL takes precedence. It is not a setting and never opens automatically.
- Optional label, label_ru, help, help_ru, section_ru and top-level title_ru provide friendly UI text. Labels default to key names.
- Apply saves only approved values after leaving Pause; Reset stages factory values until Apply. Discard never writes. Restart is required by default; set requires_restart:false only when your mod already observes external INI changes. MCM does not reload your mod or execute your settings.
- The worker compares the original manifest, declaration, and full INI before each edit, preserves other lines, whitespace and inline comments, creates a new mcm-*.bak backup of pre-edit bytes, and atomically replaces the config. Ambiguous duplicate sections/target keys, unsafe paths, malformed/oversize files and external edits are refused. Restart to rescan after editing your file outside MCM. Backups can be removed manually.
- File-backed requests are not replayed after interruption; wait for gameplay to resume and the change to complete before exiting. Ordinary event adapters keep their existing journal/recovery behavior. A package using the event protocol should omit mcm.json; native event registrations take precedence if both are provided.

The existing event API remains the right choice for live reactions, dynamic values, non-INI storage and advanced controls.

The optional series object can also be added to mcm.json. It does not merge or grant access to any other INI. [SERIES.md](SERIES.md).

Test the declaration and actual restart behavior of your specific package before distributing it. The adapter does not invoke game or mod code.

In 0.1.2, one live Living Leonida direct INI write was rejected after Apply. 0.1.3 changes guarded Windows replacement. In the actual VISE 1.3.0 game test, JSON Example Count and Level were written and reloaded after restarting GTA (7 tiles, 20%). This confirms that scenario, not arbitrary INI files. Use the [standalone package template](../examples/Packages/README.md) and verify your own mod. Owner-opted automatic simple switches are documented in the main README; `mcm.json` takes priority over automatic discovery.
