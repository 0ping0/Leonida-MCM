-- LEONIDA MCM EXAMPLE | Annotated developer template (v0.1.7)
-- READ FIRST: GETTING_STARTED.md / GETTING_STARTED_RU.md in this archive.
-- This example intentionally changes no game state. A read-only HUD displays
-- the actual accepted preferences; input triggers a visible in-memory pulse.
--
-- To adapt your own mod manually:
--   1. For a flat script, keep a unique explicit ID and matching filename;
--      a package may instead use its vise.mod.json identity.
--   2. CUSTOMIZE: defaults, validation, UI schema in register(), and runtime
--      behavior. Keep the same setting IDs in all four places.
--   3. KEEP: discovery, target/request checks, canonical reply and unload.
--   4. OPTIONAL: keyboard migration/capability negotiation and pad profiles.
--      Delete those parts if your mod has no configurable hotkeys.
--
-- Ручная адаптация: свой ID, defaults, validated(), register() и поведение.
-- Обмен событиями и подтверждение изменений оставь по образцу.

-- 1. MOD IDENTITY AND DEFAULTS | Идентификатор и значения по умолчанию
-- A flat script has no vise.mod table. Its stable explicit ID is the
-- filename stem, so the existing Example storage identity is preserved.
local ID = if vise.mod then vise.mod.id else "leonida_mcm_example"
-- Keep this local version in sync with your mod; avoid reusing setting IDs.
local VERSION = "0.1.7"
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
            help="Assign a key (Ctrl/Shift optional); Delete clears. Apply and return to gameplay, then press the chord to flash the demo HUD. Input is not blocked.",
            help_ru="Назначьте клавишу (Ctrl/Shift), Delete очищает. После Apply выйдите из паузы и нажмите её: HUD мигнёт. Ввод не блокируется.",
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
        help="Choose a preset for older MCM versions. The chord flashes the demo HUD in gameplay.",
        help_ru="Пресет для старых MCM. Комбинация подсвечивает HUD в игре.",
    }
end

-- CUSTOMIZE: title/version and settings rows. MCM builds the screen for you.
-- id/section are canonical; *_ru fields are optional translations, never IDs.
-- value = current preference, default = value used on reset.
-- help appears in the right-hand panel; keep each field within protocol limits.
-- No click callbacks, rendering code or native game calls belong in this schema.
local function register()
    events.emit("mcm.v1.register", {
        mod_id = ID, title = "Leonida MCM Luau Example", title_ru = "Пример Luau Leonida MCM", version = VERSION, request_keybind = not free_mode,
        website = "https://github.com/0ping0/Leonida-MCM",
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
                help="Show the demo HUD and react to assigned keyboard/controller input. Off removes it and stops demo input polling.",
                help_ru="Показывает HUD и реакцию на ввод. Выкл. скрывает HUD и прекращает опрос демо-клавиш.",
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
                help="Number of filled HUD tiles: 0–10, step 2.",
                help_ru="Число подсвеченных плиток HUD: 0–10, шаг 2.",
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
                help="HUD meter fill: 0–100%, step 10%. Independent of the tile count.",
                help_ru="Заполнение шкалы HUD от 0 до 100%, шаг 10%. Не зависит от плиток.",
            },
            -- LIST + RESTART: saved preference differs from effective runtime value.
            -- requires_restart requests a notice on durable approval; the matching OK reply confirms the saved choice.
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
                help="Changes the HUD background and text colors after restarting GTA. The current theme stays active until then.",
                help_ru="Меняет фон и текст HUD после перезапуска GTA. До него действует текущая тема.",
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
                help="Select a controller chord independent of the keyboard. Release both buttons, then press both to flash the demo HUD. Game input is not blocked.",
                help_ru="Отдельная комбинация геймпада. Отпустите обе кнопки, затем нажмите вместе: HUD мигнёт. Ввод не блокируется.",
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
local pulse_left = 0
local last_source = "Ready"
local demo_hits = 0
local last_tick_at = nil
-- VISE's documented monotonic clock; the host removes the os global.
local function monotonic_seconds()
    if vise.perf and type(vise.perf.now_ms) == "function" then
        local ok, ms = pcall(vise.perf.now_ms)
        if ok and type(ms) == "number" and ms == ms and ms >= 0 and ms < math.huge then return ms / 1000 end
    end
    return nil -- no reliable clock: hide the optional HUD, keep MCM settings working
end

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
                if p.id == "enabled" and not candidate then
                    pulse_left = 0
                    last_source = "Ready"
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
-- CUSTOMIZE: replace these purely visual actions with your own safe feature.
-- MCM only carries preferences. The following actions do not alter gameplay.
-- Read selected documented input names; no global hooks or input suppression.
-- A full base-key release is required before another pulse. Modifier changes
-- alone while the base key is held never count as a fresh press.
local function signal_demo(source)
    last_source = source
    demo_hits = (demo_hits % 9999) + 1
    pulse_left = 1.5 -- seconds of gameplay ticks; never saved or sent as MCM state.
end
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
        signal_demo("Keyboard")
        vise.log(string.format("[Leonida MCM Example] Hotkey VK %d | integer=%d | factor=%.1f | theme=%s",
            key, values.count, values.factor, if active_theme == 0 then "Dark" else "Light"))
    end
    was_down = pressed
end

-- Profile inputs are independent of keyboard binding. Require a fully
-- released pair after reconnect, re-enable, profile changes and each pulse.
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
        signal_demo("Controller")
        vise.log(string.format("[Leonida MCM Example] Controller %s | integer=%d | factor=%.1f | theme=%s",
            profile.name, values.count, values.factor, if active_theme == 0 then "Dark" else "Light"))
    end
end

-- Keep feature ticks independent of whether the optional MCM is installed.
local function tick(dt)
    -- Avoid drawing a gameplay card indefinitely after ticks stop (e.g. Pause).
    -- os.clock is a Luau monotonic timing source, not a game/native call.
    last_tick_at = monotonic_seconds()
    local step = if type(dt) == "number" and dt == dt and dt > 0 then math.min(dt, 0.25) else 1 / 60
    pulse_left = math.max(0, pulse_left - step)
    if startup_theme_open then
        startup_ticks += 1
        if startup_ticks >= 120 then startup_theme_open = false end
    end
    keyboard_tick()
    gamepad_tick()
end

-- 7b. VISUAL DEMO | Наглядный результат
-- Documented VISE 1.2.2 HUD API only: the render callback reads local state
-- and draws a compact card, never calls natives, writes storage, or reads input.
-- No image, custom font, canvas, or captured game assets are required.
local palettes = {
    [0] = {bg={0.10,0.12,0.17,0.92}, text={0.95,0.95,0.99,1}, track={0.28,0.30,0.38,1}, accent={0.72,0.57,0.96,1}},
    [1] = {bg={0.93,0.94,0.97,0.94}, text={0.13,0.14,0.21,1}, track={0.72,0.75,0.82,1}, accent={0.43,0.26,0.70,1}},
}
local keyboard_pulse = {0.64,0.32,0.94,1}
local controller_pulse = {0.12,0.67,0.63,1}
local white_text = {1,1,1,1}
local short_profiles = {[1]="LB+RB", [2]="LS+RS", [3]="LB+Up"}
local named_keys = {[0x09]="Tab", [0x0d]="Enter", [0x20]="Space", [0x21]="PageUp", [0x22]="PageDown",
    [0x23]="End", [0x24]="Home", [0x25]="Left", [0x26]="Up", [0x27]="Right", [0x28]="Down", [0x2d]="Insert"}
local function keyboard_label()
    local binding = values.hotkey
    if binding == 0 then return "Unbound" end
    if not free_mode and legacy_index(binding) == 0 then return "Inactive (legacy host)" end
    local vk = binding % 256
    local label = named_keys[vk]
    if not label and ((vk >= 0x30 and vk <= 0x39) or (vk >= 0x41 and vk <= 0x5a)) then
        label = string.char(vk)
    elseif not label and vk >= 0x60 and vk <= 0x69 then
        label = "Num " .. tostring(vk - 0x60)
    elseif not label and vk >= 0x70 and vk <= 0x87 then
        label = "F" .. tostring(vk - 0x70 + 1)
    end
    label = label or string.format("VK %02X", vk)
    local prefix = if math.floor(binding / 256) % 2 == 1 then "Ctrl+" else ""
    if math.floor(binding / 512) % 2 == 1 then prefix ..= "Shift+" end
    return prefix .. label
end
local function draw_demo()
    if not values.enabled or last_tick_at == nil then return end
    local now = monotonic_seconds()
    if now == nil or now < last_tick_at or now - last_tick_at > 0.35 then return end
    local ui = vise.ui
    if not ui or type(ui.available) ~= "function" or not ui.available()
        or type(ui.viewport_size) ~= "function" or type(ui.draw_rect) ~= "function"
        or type(ui.draw_text) ~= "function" then return end
    local vw, vh = ui.viewport_size()
    -- Fixed pixel size keeps the default host font legible and never covers
    -- an entire screen. A missing, invalid or very small target simply draws nothing.
    if type(vw) ~= "number" or type(vh) ~= "number" or vw ~= vw or vh ~= vh
        or vw == math.huge or vh == math.huge or vw < 372 or vh < 204 then return end
    local x, y = vw - 352, 24
    local p = palettes[active_theme]
    local function rect(rx, ry, rw, rh, c)
        if rw > 0 and rh > 0 then ui.draw_rect(x+rx, y+ry, rw, rh, c[1], c[2], c[3], c[4], 0) end
    end
    local function label(rx, ry, str, color)
        ui.draw_text(x+rx, y+ry, str, color[1], color[2], color[3], color[4])
    end
    -- The HUD is a demonstration of all current values, not another settings menu.
    rect(0,0,332,150,p.bg)
    rect(0,0,4,150,p.accent)
    label(12,9,"LEONIDA MCM EXAMPLE",p.text)
    label(265,9,if active_theme == 0 then "DARK" else "LIGHT",p.text)
    label(12,33,string.format("COUNT %d/10",values.count),p.text)
    for i = 1,10 do
        rect(140+(i-1)*17,35,13,13,if i <= values.count then p.accent else p.track)
    end
    label(12,55,string.format("FACTOR %d%%",math.floor(values.factor*100+0.5)),p.text)
    rect(140,61,166,7,p.track)
    rect(140,61,166*values.factor,7,p.accent)
    label(12,78,"KEY: " .. keyboard_label(),p.text)
    label(12,98,"PAD: " .. (short_profiles[values.gamepad_profile] or "Disabled"),p.text)
    if pulse_left > 0 then
        local pulse = if last_source == "Keyboard" then keyboard_pulse else controller_pulse
        rect(8,117,316,26,pulse)
        label(12,123,last_source .. " pulse #" .. tostring(demo_hits),white_text)
    else
        label(12,123,last_source .. " | pulses: " .. tostring(demo_hits),p.text)
    end
end
-- Register once at script init. If the optional overlay surface is absent,
-- the adapter + input log still work; VISE owns cleanup on unload.
if vise.ui and type(vise.ui.on_hud) == "function" then
    vise.ui.on_hud(draw_demo)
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
