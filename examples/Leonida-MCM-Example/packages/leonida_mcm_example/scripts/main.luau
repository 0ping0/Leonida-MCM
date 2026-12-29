-- LEONIDA MCM EXAMPLE | Annotated developer template (v0.1.5)
-- READ FIRST: GETTING_STARTED.md / GETTING_STARTED_RU.md in this archive.
-- This example intentionally changes no game state. Its demo action only logs.
--
-- To adapt your own mod manually:
--   1. Give vise.mod.json a unique ID, name and version.
--   2. CUSTOMIZE: defaults, validation, UI schema in register(), and runtime
--      behavior. Keep the same setting IDs in all four places.
--   3. KEEP: discovery, target/request checks, canonical reply and unload.
--   4. OPTIONAL: keyboard migration/capability negotiation and pad profiles.
--      Delete those parts if your mod has no configurable hotkeys.
--
-- Ручная адаптация: свой ID, defaults, validated(), register() и поведение.
-- Обмен событиями и подтверждение изменений оставь по образцу.

-- 1. MOD IDENTITY AND DEFAULTS | Идентификатор и значения по умолчанию
-- The manifest is the identity for package inventory and all MCM events.
local ID = if vise.mod then vise.mod.id else "leonida_mcm_example"
-- Keep this in sync with vise.mod.json; do not reuse setting IDs for new meanings.
local VERSION = "0.1.5"
local events = vise.events
-- CUSTOMIZE: each key below is a stable setting ID. The UI reset uses the
-- same defaults declared in register(). Lists use ZERO-based option indexes.
local defaults = {
    enabled = true,       -- bool: on/off
    count = 4,            -- int: 0..10, step 2
    factor = 0.5,         -- float: 0..1, step 0.1
    theme = 0,            -- list: 0 = Dark, 1 = Light (restart-required)
    hotkey = 0,           -- keybind: 0 = unbound
    gamepad_profile = 0,  -- list: 0 = Disabled, 1..3 = presets
}
-- 2. OPTIONAL INPUT COMPATIBILITY | Привязка клавиш и профили
-- Start with a preset list. Promote to keybind only if the MCM host explicitly
-- advertises support (see section 8). Other settings use ordinary list/bool/etc.
local free_mode = false
-- Profiles are stable zero-based list indices; never repurpose saved indices.
-- Xbox / PlayStation aliases refer to the same physical button positions.
local pad_profiles = {
    [1] = {first="LB", second="RB", name="LB + RB / L1 + R1"},
    [2] = {first="LS", second="RS", name="LS + RS / L3 + R3"},
    [3] = {first="LB", second="DPAD_UP", name="LB / L1 + D-pad Up"},
}
-- KEEP if using free keybind: whitelist supported Windows virtual keys.
local function base_ok(k)
    return (k >= 0x30 and k <= 0x39) or (k >= 0x41 and k <= 0x5a)
        or (k >= 0x60 and k <= 0x6b) or (k >= 0x6d and k <= 0x6f)
        or (k >= 0x70 and k <= 0x87) or (k >= 0x20 and k <= 0x28)
        or k == 0x2d or k == 0x09 or k == 0x0d
        or (k >= 0xba and k <= 0xc0) or (k >= 0xdb and k <= 0xdf) or k == 0xe2
end
-- MCM keybind wire value: low byte VK; bit 0x100 Ctrl; bit 0x200 Shift.
-- 0 is unbound. Never use option indexes as keyboard VKs.
local function binding_ok(v)
    return type(v) == "number" and v == v and v % 1 == 0 and v >= 0 and v <= 0x3ff
        and (v == 0 or base_ok(v % 256))
end
-- Compatibility migration: convert old list option 1..3 into a real chord.
local function legacy_to_binding(v)
    if type(v) == "number" and v % 1 == 0 and v >= 0 and v <= 3 then
        return if v == 0 then 0 else 0x300 + 0x60 + v
    end
    return nil
end
-- Convert a supported chord back to an old preset; other chords look disabled.
local function legacy_index(v)
    if v >= 0x361 and v <= 0x363 then return v - 0x360 end
    return 0
end
-- Runtime preferences start from defaults and are overwritten by valid stored
-- values below. Do not edit the defaults table when a player changes settings.
local values = table.clone(defaults)

-- 3. VALIDATION | Проверка значений
-- CUSTOMIZE: mirror each UI type/range in this function. Do not trust a
-- request just because it came from MCM. False is VALID; nil means reject.

-- Return canonical valid value, or nil. False is a valid boolean.
local function validated(id, v)
    if id == "enabled" then
        if type(v) == "boolean" then return v end
        return nil
    end
    -- Scalar numeric setting types must be finite.
    if type(v) ~= "number" or v ~= v or math.abs(v) == math.huge then return nil end
    if id == "count" and v >= 0 and v <= 10 and v % 2 == 0 then return v end
    if id == "factor" and v >= 0 and v <= 1 then
        -- Native slider transports float32; canonicalize a 0.1 grid with tolerance.
        local rounded = math.floor(v * 10 + 0.5) / 10
        if math.abs(v - rounded) <= 0.000001 then return rounded end
    end
    if id == "theme" and (v == 0 or v == 1) then return v end
    if id == "gamepad_profile" and (v == 0 or pad_profiles[v] ~= nil) then return v end
    if id == "hotkey" then
        if free_mode then return if binding_ok(v) then v else nil end
        return legacy_to_binding(v)
    end
    return nil
end

-- 4. LOAD PREFERENCES | Загрузка настроек
-- VISE storage is isolated per package, not the story save. Keep existing
-- configuration mechanisms in real mods; never read/write another mod's file.
-- pcall handles unexpected host errors. Missing or invalid values keep defaults.
for id in pairs(defaults) do
    if id ~= "hotkey" then
        local ok, raw = pcall(vise.storage.get, "example." .. id)
        if ok then
            local v = validated(id, raw)
            if v ~= nil then values[id] = v end
        end
    end
end
-- Migrate the old index in memory, preserving the original Ctrl+Shift chord.
-- A separate storage key avoids interpreting old 1..3 indices as VK codes.
local ok, raw = pcall(vise.storage.get, "example.keybind.v1")
if ok and binding_ok(raw) then values.hotkey = raw
else
    local old_ok, old = pcall(vise.storage.get, "example.hotkey")
    if old_ok then values.hotkey = legacy_to_binding(old) or 0 end
end
-- Restart-required demo: capture the effective theme once at script startup.
-- MCM can save a new selected theme, but this variable stays unchanged until
-- the next load. For real mods, initialize the affected subsystem here.
local active_theme = values.theme
-- OPTIONAL startup recovery: this demo is safe to initialize from a recovered
-- preference before the first input action, within the initial script ticks.
-- Real mods must only opt in if they can defer initialization safely.
local startup_ticks = 0
local startup_theme_open = true
vise.log(string.format("[Leonida MCM Example] Loaded preferences: enabled=%s count=%d factor=%.1f theme=%d hotkey=%d controller=%d",
    tostring(values.enabled), values.count, values.factor, values.theme, values.hotkey, values.gamepad_profile))
-- 5. PUBLISH THE UI SCHEMA | Описание вкладки и элементов
-- public_value returns the canonical value in the wire format of this host.
-- In legacy mode, hotkey is a list index even though our internal value is VK.
local function public_value(id)
    return if id == "hotkey" and not free_mode then legacy_index(values.hotkey) else values[id]
end
-- OPTIONAL: two shapes for the same setting, negotiated at runtime.
local function hotkey_schema()
    if free_mode then
        return {
            id="hotkey",
            label="Demo hotkey",
            label_ru="Тестовая клавиша",
            kind="keybind",
            value=values.hotkey,
            default=0,
            section="Input",
            section_ru="Управление",
            help="Press A/Enter to assign a keyboard key, optionally Ctrl/Shift. Delete clears. Logs only; other game/mod bindings are not blocked.",
            help_ru="A/Enter — назначить клавишу, можно Ctrl/Shift. Delete — очистить. Только запись в журнал; чужие привязки не блокируются.",
        }
    end
    return {
        id="hotkey",
        label="Demo hotkey preset",
        label_ru="Тестовая комбинация",
        kind="list",
        value=legacy_index(values.hotkey),
        default=0,
        options={"Disabled","Ctrl+Shift+Num 1","Ctrl+Shift+Num 2","Ctrl+Shift+Num 3"},
        options_ru={"Отключено","Ctrl+Shift+Num 1","Ctrl+Shift+Num 2","Ctrl+Shift+Num 3"},
        section="Input",
        section_ru="Управление",
        help="Compatibility preset for MCM versions without free key capture.",
        help_ru="Готовая комбинация для версий MCM без свободной привязки.",
    }
end

-- CUSTOMIZE: title/version and settings rows. MCM builds the screen for you.
-- id/section are canonical; *_ru fields are optional translations, never IDs.
-- value = current preference, default = value used on reset.
-- help appears in the right-hand panel; keep each field within protocol limits.
-- No click callbacks, rendering code or native game calls belong in this schema.
local function register()
    events.emit("mcm.v1.register", {
        mod_id = ID, title = "Leonida MCM Example", title_ru = "Пример Leonida MCM", version = VERSION, request_keybind = not free_mode,
        settings = {
            -- BOOL: true/false switch. A / Enter toggles the draft.
            {
                id="enabled",
                label="Demo enabled",
                label_ru="Демонстрация включена",
                kind="bool",
                value=values.enabled,
                default=true,
                section="General",
                section_ru="Основное",
                help="Enables keyboard and controller demo logging; no game effect.",
                help_ru="Включает тестовую запись с клавиатуры и геймпада; на игру не влияет.",
            },
            -- INT: integer slider; value and default must be on the step grid.
            {
                id="count",
                label="Example integer",
                label_ru="Целое число",
                kind="int",
                value=values.count,
                default=4,
                min=0,
                max=10,
                step=2,
                section="General",
                section_ru="Основное",
                help="Integer slider 0–10, step 2.",
                help_ru="Целочисленный ползунок 0–10, шаг 2.",
            },
            -- FLOAT: decimal slider; validator handles float32 roundoff.
            {
                id="factor",
                label="Example factor",
                label_ru="Множитель",
                kind="float",
                value=values.factor,
                default=0.5,
                min=0,
                max=1,
                step=0.1,
                section="General",
                section_ru="Основное",
                help="Decimal slider 0–1, step 0.1.",
                help_ru="Дробный ползунок 0–1, шаг 0,1.",
            },
            -- LIST + RESTART: saved preference differs from effective runtime value.
            -- requires_restart asks MCM to display a notice after a matching OK reply.
            {
                id="theme",
                label="Example theme",
                label_ru="Пример темы",
                kind="list",
                requires_restart=true,
                startup_recovery=true, -- accepts a recovered startup preference
                value=values.theme,
                default=0,
                options={"Dark","Light"},
                options_ru={"Тёмная","Светлая"},
                section="Appearance",
                section_ru="Оформление",
                help="Saved immediately; the demo log uses this theme on next game start.",
                help_ru="Выбор сохраняется, в тестовом журнале действует после перезапуска игры.",
            },
            -- KEYBIND (or fallback list on older hosts).
            hotkey_schema(),
            -- CONTROLLER PROFILE: ordinary list, not free button capture.
            -- Options and options_ru must have the same ordering and length.
            {
                id="gamepad_profile",
                label="Demo controller profile",
                label_ru="Профиль геймпада",
                kind="list",
                value=values.gamepad_profile,
                default=0,
                section="Input",
                section_ru="Управление",
                options={"Disabled","LB + RB / L1 + R1","LS + RS / L3 + R3","LB / L1 + D-pad Up"},
                options_ru={"Отключено","LB + RB / L1 + R1","LS + RS / L3 + R3","LB / L1 + крестовина вверх"},
                help="Choose a preset chord separately from the keyboard. Release both buttons, then press the pair to log once. Game input is not blocked; choose a profile that suits your controls.",
                help_ru="Выберите готовую комбинацию независимо от клавиатуры. Отпустите обе кнопки, затем нажмите их вместе: одна запись в журнал. Управление игры не блокируется.",
            },
        },
    })
end

-- 6. HANDLE APPLY/RESET | Применение и подтверждение
-- The host sends mcm.v1.set only for an explicitly approved preference,
-- not while the player edits a draft. In Pause, delivery waits for gameplay.
-- ALWAYS validate target, request_id and value before changing anything.
--
-- Input arming state is optional demo behavior, not part of the protocol.
-- Wait until a selected key is released after loading/changing a setting.
local armed = false
local was_down = false
local pad_armed = false

local function set(p)
    -- Ignore unrelated, unknown or malformed requests; never touch other mods.
    if type(p) ~= "table" or p.mod_id ~= ID or type(p.id) ~= "string" or defaults[p.id] == nil then return end
    local req = p.request_id
    if type(req) ~= "number" or req < 1 or req > 9007199254740991 or req % 1 ~= 0 then return end
    -- Normalize first. Valid false must not be mistaken for failure.
    local candidate = validated(p.id, p.value)
    local ok = false
    local why = "Invalid value"
    local why_ru = "Неверное значение"
    if candidate ~= nil then
        -- Idempotent: the same accepted preference does not trigger an action.
        if candidate == values[p.id] then
            ok = true
        else
            -- CUSTOMIZE: persist in your own existing storage. VISE's set()
            -- acknowledges acceptance by its storage service (disk write may
            -- be asynchronous); verify real restart behavior when testing.
            -- Do not apply a real effect or ACK success if your write rejects.
            local success, saved = pcall(vise.storage.set, if p.id == "hotkey" then "example.keybind.v1" else "example." .. p.id, candidate)
            ok = success and saved == true
            if ok then
                -- Update the selected preference only after successful acceptance.
                -- For ordinary runtime settings, apply safe incremental changes
                -- here. For restart-required ones, keep the old active subsystem.
                values[p.id] = candidate
                if p.id == "enabled" or p.id == "hotkey" then
                    armed = false
                    was_down = false
                end
                if p.id == "enabled" or p.id == "gamepad_profile" then
                    pad_armed = false
                end
            else
                why = "Storage write failed"
                why_ru = "Не удалось сохранить настройку"
            end
        end
    end
    -- A recovered startup request is distinct from an ordinary Apply.
    -- Only acknowledge startup activation if it actually happened safely.
    local applied_on_startup = false
    if ok and p.id == "theme" and p.startup_recovery == true and startup_theme_open then
        active_theme = values.theme
        startup_theme_open = false
        applied_on_startup = true
        vise.log("[Leonida MCM Example] Startup theme applied: " .. tostring(active_theme))
    end
    -- KEEP: reply with the exact request_id and canonical actual preference.
    -- On failure retain the previous value, not the rejected requested value.
    -- Never publish a successful ACK for an irreversible action or transaction.
    events.emit("mcm.v1.state", {
        mod_id=ID,id=p.id,value=public_value(p.id),request_id=req,ok=ok,
        applied_on_startup=applied_on_startup,
        reason=if ok then "" else why,reason_ru=if ok then "" else why_ru
    })
end

-- 7. DEMO RUNTIME | Собственное поведение мода
-- CUSTOMIZE: replace this logging-only behavior with your own reversible
-- gameplay feature. MCM does not implement gameplay logic for you.
-- Only read selected documented input names; no global hooks or suppression.
-- A full base-key release is required before another log. Modifier changes alone
-- while the base key is held never count as a fresh press.
local function keyboard_tick()
    if not values.enabled or values.hotkey == 0 then return end
    local input = vise.input
    if not input or type(input.is_down) ~= "function" then return end
    local binding = values.hotkey
    if not free_mode and legacy_index(binding) == 0 then return end
    local key = binding % 256
    local want_ctrl = math.floor(binding / 256) % 2 == 1
    local want_shift = math.floor(binding / 512) % 2 == 1
    local pressed = input.is_down(key)
    if not armed then
        if not pressed then armed = true end
        was_down = pressed
        return
    end
    if pressed and not was_down and input.is_down("CTRL") == want_ctrl and input.is_down("SHIFT") == want_shift and not input.is_down("ALT") then
        startup_theme_open = false
        vise.log(string.format("[Leonida MCM Example] Hotkey VK %d | integer=%d | factor=%.1f | theme=%s",
            key, values.count, values.factor, if active_theme == 0 then "Dark" else "Light"))
    end
    was_down = pressed
end

-- Profile inputs are independent of keyboard binding. Require a fully
-- released pair after reconnect, re-enable, profile changes and each log.
local function gamepad_tick()
    local profile = pad_profiles[values.gamepad_profile]
    local input = vise.input
    if not values.enabled or not profile or not input
        or type(input.pad_connected) ~= "function" or type(input.pad_is_down) ~= "function"
        or not input.pad_connected() then
        pad_armed = false
        return
    end
    local first = input.pad_is_down(profile.first)
    local second = input.pad_is_down(profile.second)
    if not first and not second then
        pad_armed = true
    elseif first and second and pad_armed then
        pad_armed = false
        startup_theme_open = false
        vise.log(string.format("[Leonida MCM Example] Controller %s | integer=%d | factor=%.1f | theme=%s",
            profile.name, values.count, values.factor, if active_theme == 0 then "Dark" else "Light"))
    end
end

-- Keep feature ticks independent of whether the optional MCM is installed.
local function tick()
    if startup_theme_open then
        startup_ticks += 1
        if startup_ticks >= 120 then startup_theme_open = false end
    end
    keyboard_tick()
    gamepad_tick()
end

-- 8. ADAPTER LIFECYCLE | Регистрация и отключение
-- KEEP: no hard MCM dependency. The mod works when MCM is absent.
-- Subscribe BEFORE initial register so late-loaded mods receive discovery and
-- optional capability responses. Re-register on every discover.
if events and type(events.on) == "function" and type(events.emit) == "function" then
    -- OPTIONAL: publish keybind schema only after host capability negotiation.
    local function promote()
        if free_mode then return false end
        free_mode = true; armed = false; was_down = false
        vise.log("[Leonida MCM Example] Free keyboard binding negotiated")
        return true
    end
    events.on("mcm.v1.discover", function(p)
        if type(p) == "table" and p.keybind == true then promote() end
        register()
    end)
    events.on("mcm.v1.capabilities", function(p)
        if type(p) == "table" and p.mod_id == ID and p.keybind == true and promote() then
            register()
        end
    end)
    -- Required: receive Apply/reset requests and reply using state.
    events.on("mcm.v1.set", set)
    register()
    -- Required: unregister when the package unloads so its settings disappear.
    vise.on_unload(function()
        events.emit("mcm.v1.unregister", {mod_id=ID})
    end)
end
vise.on_tick(tick)
