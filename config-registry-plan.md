# План: перестройка реестра настроек

## Цель

Реестр — единственный источник правды о конфиге:
- загрузка валидируется по реестру
- ядро и модули читают настройки через реестр
- незарегистрированной настройки не существует

## Этапы и шаги

### A — Унификация схемы

**A1** Убрать `ExampleParams.hxx`, перенести его содержимое в `block_params` плагинов
- [ ] A1.1 — Создать файл со всеми `ConfigBlockParam` массивами из ExampleParams как отдельный .hxx, включить его оттуда, где регистрируются плагины
- [ ] A1.2 — Прописать `block_params` во все структуры плагинов (где null — заменить на соответствующий массив)
- [ ] A1.3 — Удалить `ExampleParams.hxx`

**A2** Реестр принимает регистрацию параметров блоков
- [ ] A2.1 — Добавить в `ConfigRegistry` методы `RegisterBlock()`, `RegisterBlockParam()`, `RegisterParam()`
- [ ] A2.2 — При старте регистрировать `config_param_templates[]` и `config_block_templates[]`
- [ ] A2.3 — При инициализации плагинов регистрировать их `block_params` в реестре

**A3** `--example-config` читает реестр вместо ExampleParams
- [ ] A3.1 — Переписать `DumpExampleConfig()` на обход зарегистрированных данных
- [ ] A3.2 — Удалить последние зависимости от `ExampleParams.hxx`

**A4** Удалить `ExampleParams.hxx`
- [ ] A4.1 — Файл физически удаляется

### B — Валидация при загрузке

**B1** Парсер проверяет параметры блоков по реестру
- [ ] B1.1 — В `ReadConfigBlock()` / `config_read_name_value()` добавить проверку: параметр должен быть зарегистрирован для данного блока
- [ ] B1.2 — Неизвестный параметр → `runtime_error` (с номером строки)

**B2** Удалить `config/Check.hxx`/`.cxx`
- [ ] B2.1 — Убрать `Check(config_data)` из Main.cxx
- [ ] B2.2 — Удалить файлы Check.hxx и Check.cxx

**B3** Опционально: валидация обязательных параметров
- [ ] B3.1 — В конце загрузки блока проверить, что все обязательные параметры (без default_value) присутствуют

### C — Доступ к настройкам через реестр

**C1** ConfigRegistry становится хранилищем + геттерами
- [ ] C1.1 — Добавить `Load(ConfigData &)` — импортирует и валидирует
- [ ] C1.2 — Типизированные геттеры: `GetString()`, `GetBool()`, `GetUnsigned()`, `GetPositive()`, `GetPath()`, `GetDuration()`
- [ ] C1.3 — `GetBlocks(name)` → `vector<BlockView>`, `GetFirstBlock(name)`

**C2** BlockView — валидированный доступ к параметрам блока
- [ ] C2.1 — Класс `BlockView` с `GetValue()`, `GetBool()`, `GetUnsigned()`, `GetPath()`, `GetDuration()`
- [ ] C2.2 — Все методы проверяют, что параметр зарегистрирован

**C3** Миграция core (замена `config.Get*(ConfigOption::X)` на `registry.Get*("x")`)
- [ ] C3.1 — `Main.cxx`
- [ ] C3.2 — `Listen.cxx`
- [ ] C3.3 — `PartitionConfig.cxx`
- [ ] C3.4 — `PlayerConfig.cxx`
- [ ] C3.5 — `client/Config.cxx`
- [ ] C3.6 — `StateFileConfig.cxx`
- [ ] C3.7 — `PlaylistFile.cxx`
- [ ] C3.8 — `ReplayGainConfig.cxx`

**C4** Миграция output-плагинов (замена `block.GetBlockValue()` на `view.GetValue()`)
- [ ] C4.1 — Изменить сигнатуру `audio_output_new()` / `output_plugin_init` на `BlockView`
- [ ] C4.2 — Поочерёдно мигрировать каждый output-плагин (~15 плагинов)

**C5** Миграция decoder-плагинов
- [ ] C5.1 — Изменить сигнатуру `decoder_plugin.init` на `BlockView`
- [ ] C5.2 — Мигрировать decoder-плагины с `GetBlockValue` (~9 плагинов)

**C6** Миграция input-плагинов
- [ ] C6.1 — Изменить сигнатуру `input_plugin.init` на `BlockView`
- [ ] C6.2 — Мигрировать input-плагины (~3 плагина)

**C7** Сократить публичный API ConfigData / ConfigBlock
- [ ] C7.1 — Убрать публичные геттеры из `ConfigData`
- [ ] C7.2 — Убрать публичные геттеры из `ConfigBlock` (кроме тех, что ещё нужны через BlockView)
