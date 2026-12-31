# MCM display language / Язык интерфейса MCM

## English

The 0.1.2 interface has 13 manual locales: English (`en`), Russian (`ru`), French (`fr`), German (`de`), Italian (`it`), Spanish (`es`), Latin American Spanish (`es-419`), Brazilian Portuguese (`pt-br`), Polish (`pl`), Korean (`ko`), Japanese (`ja`), Simplified Chinese (`zh-hans`), Traditional Chinese (`zh-hant`). Auto (`auto`) follows the game's detected language. The new translations are authored MCM text; not every language has been reviewed by native speakers or visually verified in GTA.

Select the language on Menu settings, use native Apply, leave Pause and reopen. A fixed Pause entry retains its initial caption until the next game launch; the internal screen's stock title and certain game-native prompts continue to use GTA's language. Existing `en`/`ru` preferences are compatible and stored independently of the game's language. The Auto preference is persisted, not the observed language.

Auto invokes the mapped `LOCALIZATION::GET_CURRENT_LANGUAGE` only after a working native page is prepared and on gameplay ticks, not during paused UI rendering. It matches locale hashes, retaining the last valid result (English initially) if unknown; an invocation failure disables further detection for the session. Manual language choices remain available. No game language setting is written. Auto detecting Russian was verified in game; other locale hashes and rendering need live confirmation.

Third-party adapters supply base strings and optional `_ru` translations. MCM shows `_ru` when Russian is effective and valid; otherwise it shows the author's base text. It never automatically translates mod descriptions or changes a mod's language preference. The MCM's own language selection is not part of the adapter protocol.

## Русский

13 вариантов ручного выбора перечислены выше; «Авто» определяет язык игры. Выберите язык в «Настройки меню», нажмите штатное Apply, выйдите из паузы и откройте MCM снова. У пункта паузы стабильная позиция, его название выбирается при запуске GTA. Верхний заголовок и некоторые игровые подсказки остаются на языке самой игры.

Сохраняется выбранный режим (в том числе `auto`), а не результат определения. При неизвестном хеше используется последний распознанный язык (сначала английский). При ошибке чтение отключается до следующего запуска; ручной выбор доступен. Язык GTA не меняется. Режим «Авто» для русского проверен в игре; остальные варианты требуют визуальной проверки.

Тексты сторонних модов: обязательный базовый текст и необязательные поля `_ru`. MCM не переводит их автоматически, не подменяет язык модов и не передаёт собственный выбор через протокол.
