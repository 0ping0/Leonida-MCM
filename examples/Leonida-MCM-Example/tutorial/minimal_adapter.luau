-- Tutorial: one harmless switch. NOT an installed VISE package.
-- For an existing VISE Luau mod, copy the pattern into its entry script.
-- Use that mod's real ID, settings/validation and storage. Do not copy
-- this alongside a second adapter using the same mod_id.
local ID = if vise.mod then vise.mod.id else "my_example_mod"
local VERSION = "0.1.0"
local events = vise.events
local DEFAULT_ENABLED = true
local enabled = DEFAULT_ENABLED

-- Load the mod's own preference. Explicit false is a valid saved value.
local loaded, stored = pcall(vise.storage.get, "enabled")
if loaded and type(stored) == "boolean" then enabled = stored end

-- 1. Describe the existing preference to MCM.
local function register()
    events.emit("mcm.v1.register", {
        mod_id = ID,
        title = "My Example Mod",
        title_ru = "Мой пример",
        version = VERSION,
        settings = {{
            id = "enabled",
            label = "Enabled",
            label_ru = "Включено",
            kind = "bool",
            value = enabled,
            default = DEFAULT_ENABLED,
            section = "General",
            section_ru = "Основное",
            help = "Enables this example.",
            help_ru = "Включает этот пример.",
        }},
    })
end

-- 2. Accept only your mod's requested setting, on Apply or reset.
local function set(p)
    if type(p) ~= "table" or p.mod_id ~= ID or p.id ~= "enabled" then return end
    local req = p.request_id
    if type(req) ~= "number" or req < 1 or req > 9007199254740991 or req % 1 ~= 0 then return end
    local ok = false
    local why = "Expected a boolean"
    local why_ru = "Требуется логическое значение"
    if type(p.value) == "boolean" then
        if p.value == enabled then
            ok = true -- idempotent, nothing to change
        else
            local called, accepted = pcall(vise.storage.set, "enabled", p.value)
            ok = called and accepted == true
            if ok then
                enabled = p.value
                -- Your own runtime code should read enabled. This tutorial
                -- performs no gameplay effect. Do not edit other mods/saves.
            else
                why = "Storage write rejected"
                why_ru = "Хранилище отклонило запись"
            end
        end
    end
    -- 3. Reply with canonical current value and the SAME request ID.
    events.emit("mcm.v1.state", {
        mod_id = ID, id = "enabled", request_id = req,
        value = enabled, ok = ok,
        reason = if ok then "" else why,
        reason_ru = if ok then "" else why_ru,
    })
end

-- 4. Optional MCM integration. The mod must still run without MCM.
if events and type(events.on) == "function" and type(events.emit) == "function" then
    events.on("mcm.v1.discover", register)
    events.on("mcm.v1.set", set)
    register()
    vise.on_unload(function()
        events.emit("mcm.v1.unregister", {mod_id = ID})
    end)
end
