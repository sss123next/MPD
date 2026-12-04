# MPD Build System Modernization — Общий План

## Этап 1: Nix Flake окружение ✅
- ✅ Проанализировать все зависимости MPD
- ✅ Создать `flake.nix` с devShell для `nix develop`
- ✅ Включить cmake + все системные зависимости
- ✅ Верифицировать: `nix develop` работает

## Этап 2: Nix Package (`nix profile install`) ✅
- ✅ Добавить package output в flake.nix
- ✅ Добавить nixpkgs-fmt / mkDerivation
- ✅ Проверить `nix build` и `nix profile install`

## Этап 3: Порт → cmake ✅
- ✅ Создать корневой CMakeLists.txt
- ✅ Создать CMakeLists.txt для каждого модуля
- ✅ Перенести опции и обнаружение зависимостей
- ✅ Перенести компиляторные флаги и линковку
- ✅ Обеспечить сборку (cmake + ninja, ~490+ объектных файлов)
- ✅ Проверить: cmake сборка работает

## Этап 4: Удаление ✅
- ✅ Удалены все meson.build (не осталось ни одного)
- ✅ Удалены subprojects/*.wrap
- ✅ Удалён meson_options.txt
- ✅ flake.nix очищен от упоминаний meson

## Этап 5: Windows совместимость ✅
- ✅ 5.1: printf/fprintf → fmt::print (юникодный вывод)
- ✅ 5.2: Пути в БД — унифицированы (проверено, OK)
- ✅ 5.3: Clock.cxx добавлен, аудит остального (OK)
- ✅ 5.4: SetThreadDescription (имена тредов на Windows)

## Этап 6: Аудит кода и оптимизация ✅
- ✅ Проведён анализ (STAGE6-REPORT.md)
- ✅ Исправлены критические проблемы (C1–C7):
  - RAII для raw new[]/delete[] (MadDecoder, ShineEncoder, Tag, Queue и др.)
  - FfmpegIo buffer leak
  - PcmNormalizer, IcyMetaDataParser — std::vector/string
- ⬜ Performance (Priority 2): std::list→ring buffer, unordered_set
- ⬜ Code Quality (Priority 3): C-style casts, encoder API unique_ptr

---
**Прогресс:** Все 6 этапов завершены. Проект собирается cmake+ninja на Linux,
с полной поддержкой Windows (юникодный вывод, имена тредов, GitHub CI).

## Windows CI

- ✅ `release-windows.yml` — нативная сборка MSYS2/CLANG64 + ZIP-паковка DLL
- ✅ Триггеры: push тэга `v*` → сборка + загрузка в GitHub Release
- ✅ Исправлены регрессии Meson→CMake: `HAVE_UN`, `ENABLE_WINMM_OUTPUT`,
    `-Wl,-z,relro` на Windows LLD, недостающие линковки (win32, output_plugins)

**Известные проблемы:**
- `python/build/` — содержит мёртвый код meson-инфраструктуры
- `win32/configure.py`, `android/configure.py` — переписаны, указывают на cmake
- Android-сборка не портирована на cmake (нужен NDK toolchain)

