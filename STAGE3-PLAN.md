# Этап 3: Порт → cmake — Детальный план (ВЫПОЛНЕН ✅)

> **Статус:** Реализовано в коммите `a31238bf4`.
> Все meson.build удалены, проект собирается cmake + ninja.

## Файлы для создания

### Корневой CMakeLists.txt
- project(mpd C CXX), C++23/C11
- Все опции из meson_options.txt (→ cmake option())
- Компиляторные флаги (warning_level=3, -ffast-math, hardening, etc.)
- Детекшен платформы (linux/android/darwin/windows)
- Все find_package() / pkg_check_modules()
- check_function_exists() / check_symbol_exists()
- Генерация Version.h, config.h
- add_subdirectory() для всех модулей

### cmake/ модули
- CompilerFlags.cmake — общие флаги
- FindLib*.cmake — для библиотек без .pc файлов
- FeatureConfig.cmake — configure_file() для config headers

### src/*/CMakeLists.txt (для каждого модуля)
Каждый meson.build → CMakeLists.txt:
- static_library → add_library(NAME STATIC)
- declare_dependency → target_link_libraries
- inc → target_include_directories
- conf.set → target_compile_definitions / configure_file
- subdir('plugins') → add_subdirectory(plugins)

## Порядок создания

1. Корневой CMakeLists.txt (самый большой файл)
2. cmake/Modules/FindXXX.cmake для нестандартных зависимостей
3. src/util/CMakeLists.txt (первый модуль без подзависимостей)
4. src/uri/CMakeLists.txt
5. src/protocol/CMakeLists.txt
6. src/time/CMakeLists.txt
7. src/cmdline/CMakeLists.txt
8. src/io/CMakeLists.txt
9. src/io/linux/CMakeLists.txt
10. src/io/fs/CMakeLists.txt
11. src/io/uring/CMakeLists.txt
12. src/system/CMakeLists.txt
13. src/system/linux/CMakeLists.txt
14. src/system/windows/CMakeLists.txt
15. src/thread/CMakeLists.txt
16. src/net/CMakeLists.txt
17. src/memory/CMakeLists.txt
18. src/event/CMakeLists.txt
19. src/fs/CMakeLists.txt
20. src/fs/glue/CMakeLists.txt
21. src/config/CMakeLists.txt
22. src/pcm/CMakeLists.txt
23. src/lib/*/CMakeLists.txt (каждый lib модуль)
24. src/zeroconf/CMakeLists.txt
25. src/tag/CMakeLists.txt
26. src/neighbor/CMakeLists.txt + plugins
27. src/input/CMakeLists.txt + plugins
28. src/archive/CMakeLists.txt + plugins
29. src/filter/CMakeLists.txt + plugins
30. src/mixer/CMakeLists.txt + plugins
31. src/output/CMakeLists.txt + plugins
32. src/lib/xiph/CMakeLists.txt
33. src/decoder/CMakeLists.txt + plugins
34. src/encoder/CMakeLists.txt + plugins
35. src/song/CMakeLists.txt
36. src/playlist/CMakeLists.txt + plugins
37. src/storage/CMakeLists.txt + plugins
38. src/db/CMakeLists.txt + plugins
39. Корневой target (mpd executable)
40. test/CMakeLists.txt
41. doc/CMakeLists.txt
42. android/CMakeLists.txt
43. win32/CMakeLists.txt
44. systemd/CMakeLists.txt

## После создания
- Удалить все meson.build
- Обновить CI/CD документацию

## Верификация
- cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
- ninja -C build
- ninja -C build test
