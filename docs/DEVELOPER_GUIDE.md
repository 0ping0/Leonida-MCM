# Leonida MCM 0.1.3 — developer documentation / Документация разработчика

Choose the simplest integration that fits your mod / Выберите самый простой подход для вашего мода:

| Task / Задача | English | Русский |
|---|---|---|
| Connect a mod / Подключить мод | [Quick start](../examples/Scripts/GETTING_STARTED.md) | [Быстрый старт](../examples/Scripts/GETTING_STARTED_RU.md) |
| Three examples / Три примера | [Packages, Plugins, Scripts](../examples/README.md) | [Packages, Plugins, Scripts](../examples/README_RU.md) |
| Automatic INI / Авто-INI | [Player opt-in](AUTOMATIC_INI.md) | [Разрешение игрока](AUTOMATIC_INI_RU.md) |
| Existing INI / Существующий INI | [Declarative adapter](DECLARATIVE_INI.md) | [Декларативный адаптер](DECLARATIVE_INI_RU.md) |
| Events, schema, types / События, схема, типы | [Protocol](PROTOCOL.md) | [Протокол](PROTOCOL_RU.md) |
| Native ASI/DLL | [Native adapter](NATIVE_ADAPTER.md) | [Нативный адаптер](NATIVE_ADAPTER_RU.md) |
| Shared series / Серия модов | [Mod series](SERIES.md) | [Серии модов](SERIES_RU.md) |
| MCM language / Языки MCM | [Languages](LANGUAGES.md) | [Языки](LANGUAGES.md) |
| Core and UI / Ядро и интерфейс | [Core API](CORE_API.md), [UI architecture](UI_REFERENCE_DEV.md) | English technical references |
| Test and persistence / Тестирование и сохранение | [Persistence checks](PERSISTENCE_CHECK.md) | English technical reference |
| Optional compatibility skin / Личное оформление совместимого экрана | [Local UI assets](LOCAL_UI_ASSETS.md) | English technical reference |
| Licenses / Лицензии | [Third-party notices](../THIRD_PARTY.md) | Original notices |

Three optional templates target VISE 1.3.0: Luau 0.1.7 (flat scripts), C++ 0.1.1 (flat plugins), JSON/INI 0.1.1 (packages). The protocol remains v1; older adapters do not need rewriting. Automatic INI discovery requires an active package and player opt-in. The 0.1.3 baseline was tested in GTA; the latest HUD-only revisions have portable and build validation, not live visual confirmation.

Три необязательных шаблона для VISE 1.3.0: Luau 0.1.7 (scripts), C++ 0.1.1 (plugins), JSON/INI 0.1.1 (packages). Протокол остаётся v1, старые адаптеры переписывать не нужно. Авто-INI требует активного пакета и разрешения игрока. База 0.1.3 проверена в GTA; последние правки HUD подтверждены автономно и сборкой, но не визуально в игре.
