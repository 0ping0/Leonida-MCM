"""Check the exact shipped example schema without launching a game."""
import configparser
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
package = root
manifest = json.loads((package / "vise.mod.json").read_text())
decl = json.loads((package / "mcm.json").read_text())
config = configparser.ConfigParser(inline_comment_prefixes=(";", "#"))
assert config.read(package / "settings.ini")
assert manifest["schema"] == "vise.mod.v1" and manifest["id"] == "leonida_mcm_json_example"
assert manifest["plugins"] == ["plugins/LeonidaMCMJsonIniExample.asi"]
assert "entry" not in manifest
assert decl["schema"] == "leonida.ini.v1" and decl["ini"] == "settings.ini"
assert len(decl["settings"]) == 3
assert {field["key"] for field in decl["settings"]} == {"Enabled", "Count", "Level"}
for field in decl["settings"]:
    value = field["default"]
    section, key = field["section"], field["key"]
    assert field["requires_restart"] is True
    assert field["label"] and field["label_ru"] and field["help"] and field["help_ru"]
    if isinstance(value, bool):
        assert config.getboolean(section, key) is value
    elif isinstance(value, int):
        assert config.getint(section, key) == value
        assert field["min"] <= value <= field["max"] and field["step"] > 0
    else:
        assert config.getfloat(section, key) == value
        assert field["min"] <= value <= field["max"] and field["step"] > 0
print("JSON INI Example manifest/declaration/defaults: all checks passed")
