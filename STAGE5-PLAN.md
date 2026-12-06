# Stage 5: Windows compatibility fixes for MPD

> **Context**: MPD v0.26, CMake build (Stage 3 core — `src/` only; `test/`,
> `systemd/`, `win32/` were never ported, see STAGE3-PLAN.md).
> Current build works on Linux.
> **Git start**: `a31238bf4` (Stage 3 completion)

## 5.1 Fix invalid UTF-8 in Windows console

### Problem
`printf`/`fprintf` with `%s` on Windows writes bytes directly to the console using the active code page (e.g. CP437, CP1252), producing mojibake for non-ASCII characters. Windows requires `WriteConsoleW` (UTF-16) for proper Unicode output.

### Files to fix

#### `src/CommandLine.cxx` — `PrintOption()`
- **Line 156**: `printf(" %s", i.c_str());` inside `version()` — prints decoder plugin suffixes
- **Lines 277, 282**: `printf("  -%c, --%-12s%s\n", ...)` and `printf("  --%-16s%s\n", ...)` — prints help text

**Fix**: Replace with `fmt::print()`, which already handles UTF-8→UTF-16 conversion on Windows via `WriteConsoleW`.

#### `src/util/PrintException.cxx`
- **Lines 12, 18, 20, 32, 34**: `fprintf(stderr, ...)` — prints exception info to stderr

**Fix**: Replace with `fmt::print(stderr, ...)` which handles Unicode properly. Alternative: wrap in `#ifdef _WIN32` using `WriteConsoleW(GetStdHandle(STD_ERROR_HANDLE), ...)`.

### Already handled
- `LogBackend.cxx` `FileLog()` uses `fmt::print(stderr, ...)` and has a Windows `fflush(stderr)` workaround — OK.
- `CommandLine.cxx` `version()` already uses `fmt::print()` for most output — only the one `printf` remains.

## 5.2 Unify path format in database

### Current state
- `PathTraitsFS` = `std::wstring` on Windows, `std::string` on Linux
- `PathTraitsUTF8` = always `std::string` with `/` separator — used for internal (DB) paths
- `PathToUTF8()` / `PathFromUTF8()` in `src/fs/Charset.cxx`:
  - Windows: `WideCharToMultiByte(CP_UTF8, ...)` + `FixSeparators()` (converts `\` to `/`)
  - Linux: ICU converter or direct pass-through
- DB stores paths in UTF-8 with `/` separator — correct
- `Directory.cxx` uses `PathTraitsUTF8::SEPARATOR` (`/`) — correct

### Items to verify/fix

#### `src/db/update/Archive.cxx` (line 34-37)
Already has `#ifdef _WIN32` check for backslash in archive entry paths — correct.

#### `src/db/plugins/simple/Directory.cxx`
Uses `PathTraitsUTF8::SEPARATOR`, `PathTraitsUTF8::Build()` — correct.

#### `src/db/update/Playlist.cxx`, `Walk.cxx`
Uses `PathTraitsUTF8::IsAbsolute()` / `IsAbsoluteOrHasScheme()` — correct for internal UTF-8 paths.

#### Path separator normalization
Verify that all filesystem-to-UTF-8 conversions go through `PathToUTF8()` → `FixSeparators()` which converts `\` to `/`. This is the case in `Charset.cxx`. OK.

### Findings
The path handling foundation is solid. **No changes needed** — the existing `Traits.hxx`, `Charset.cxx`, and `AllocatedPath.hxx` already handle Windows UTF-16 paths correctly.

## 5.3 Audit remaining Windows-specific problems

### 5.3.1 Missing `Clock.cxx` in `system/windows/CMakeLists.txt`

**Bug**: `src/system/windows/CMakeLists.txt` only builds `Event.cxx`, but `Clock.cxx` exists and is needed for `GetProcessUptimeS()` (used by `Stats.cxx` under `#ifdef _WIN32`).

**Fix**: Add `Clock.cxx` to `system/windows/CMakeLists.txt` source list.

### 5.3.2 Thread naming on Windows (`src/thread/Name.hxx`)

`SetThreadName()` has no Windows implementation. On Windows, thread naming can be done via:
- `SetThreadDescription()` (Win10 1607+ / Server 2016+) — modern approach
- `RaiseException(0x406D1388, ...)` — legacy approach (works on older Windows)

For now at minimum, add a `#ifdef _WIN32` fallback that does nothing (the function is already a no-op if `HAVE_THREAD_NAME` and `HAVE_PRCTL` are undefined).

Actually, the code already handles this:
```cpp
#else
    (void)name;
#endif
```
So it's already a no-op on Windows. `SetThreadDescription()` is a nice-to-have but not critical.

**Fix**: No urgent fix needed, but could add `SetThreadDescription()` support as an enhancement.

### 5.3.3 Signal handling (`src/unix/SignalHandlers.cxx`)

The POSIX signal handling (SIGINT, SIGTERM, SIGHUP, SIGPIPE) is behind `#ifndef _WIN32`. On Windows, `Win32Main.cxx` handles console events via `SetConsoleCtrlHandler()`.

Status: **OK** — Windows console handler is properly implemented.

### 5.3.4 Winsock initialization (`src/net/Init.hxx`)

`ScopeNetInit` already handles `WSAStartup`/`WSACleanup` under `#ifdef _WIN32`. Status: **OK**.

### 5.3.5 Socket descriptor (`src/net/SocketDescriptor.hxx`)

Already handles Winsock vs POSIX differences. Status: **OK**.

### 5.3.6 Missing `src/event/config.h` generation

The `src/event/config.h.cmake` → `config.h` generation is set up in `src/event/CMakeLists.txt`. Need to verify the cmake template has all needed defines.

### 5.3.7 Windows resource file

**Not done.** There is no `win32/CMakeLists.txt` (Stage 3 item 43), and the
`if(IS_WINDOWS)` block in the root `CMakeLists.txt:611-614` is an empty
placeholder:

```cmake
# ---- Windows-specific ----
if(IS_WINDOWS)
  # Generate Windows resource file
  # Will be done in win32/
endif()
```

The inputs are present in the tree — `win32/res/mpd.rc.in` and
`win32/res/mpd.ico`, left over from the Meson build together with
`win32/build.py` / `win32/configure.py` — but nothing configures the `.rc`
or adds it to the `mpd` target, so the Windows executable carries no icon or
version resource. Status: **OPEN**.
(The `src/win32/` *library* — `Win32Main.cxx`, `HRESULTToString` etc. — does
exist and is linked; only the resource file is missing.)

### 5.3.8 `src/fs/ReservedName.hxx` — Windows reserved filenames

Already used in `PlaylistFile.cxx` under `#ifdef _WIN32` for playlist name validation. Status: **OK**.

### 5.3.9 Log timestamp enabling on Windows

`LogBackend.cxx` line 161 already has `#ifdef _WIN32` with `fflush(stderr)`. Status: **OK**.

### 5.3.10 CMake regressions found during MSYS2/CLANG64 CI build

The Meson→CMake port (Stage 3) introduced several regressions on Windows.
The following were fixed during CI bringup:

| # | Файл | Проблема | Фикс |
|---|------|----------|------|
| 1 | `Features.hxx.cmake` + `net/CMakeLists.txt` | `HAVE_UN` не детектился → весь код UNIX-сокетов пытался компилироваться на Windows | `#cmakedefine HAVE_UN` + `set(HAVE_UN 1)` на не-Windows |
| 2 | `output/CMakeLists.txt` | `ENABLE_WINMM_OUTPUT`/`ENABLE_WASAPI_OUTPUT` не установлены | `set(ENABLE_WINMM_OUTPUT 1)` / `WASAPI` для Windows |
| 3 | `CMakeLists.txt` | `-Wl,-z,relro -Wl,-z,now` — ELF-флаги, LLD на Windows их не поддерживает | Обёрнуты в `if(NOT IS_WINDOWS)` |
| 4 | `output/plugins/CMakeLists.txt` | `win32` библиотека не линковалась к `output_plugins` (нужна для `HRESULTToString`) | Добавлен `win32` в `target_link_libraries` |
| 5 | `mixer/plugins/WinmmMixerPlugin.cxx` | `#include <windows.h>` после `#include <mmsystem.h>` (CLANG64 требует обратного порядка) | Инклюды переставлены |
| 6 | `system/windows/Clock.cxx` | `#include "Clock.hxx"` искал в `windows/`, а заголовок в `system/` | Исправлен на `"../Clock.hxx"` |
| 7 | `output/Features.h.cmake` | `HAVE_IPV6` — та же проблема, что и `HAVE_UN` | `#cmakedefine HAVE_IPV6` + `check_symbol_exists` |

## Summary of Changes

| # | File | Change | Reason |
|---|------|--------|--------|
| 1 | `src/CommandLine.cxx` | Replace 3× `printf` with `fmt::print` | Unicode on Windows console |
| 2 | `src/util/PrintException.cxx` | Replace 5× `fprintf(stderr, ...)` with `fmt::print(stderr, ...)` | Unicode on Windows console |
| 3 | `src/system/windows/CMakeLists.txt` | Add `Clock.cxx` to source list | Missing Windows clock implementation |
| 4 | `src/thread/Name.hxx` | Add `SetThreadDescription()` support on Windows (optional) | Thread naming on Windows |
