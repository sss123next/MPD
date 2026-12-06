#!/usr/bin/env bash
# Поднимает ОДНОРАЗОВЫЙ mpd, исполняет внутри него команду и гасит сервер.
#
#   nix develop --command bash -c 'cmake --build /tmp/mpdt && \
#     bash test/live/with-mpd.sh -- ctest --test-dir /tmp/mpdt --output-on-failure'
#
# Переменные:
#   MPD_BIN  путь к собранному mpd (по умолчанию тот, что в PATH)
#
# Скрипт выставляет два переменных окружения, на которые смотрит
# test/protocol/TestProtocolLive.cxx (контракт — в test/CMakeLists.txt):
#   MPD_TEST_MPD         сокет запущенного экземпляра
#   MPD_TEST_MPD_MUTATE  разрешает кейсам менять состояние сервера
#
# Экземпляр именно одноразовый: каталог из mktemp -d, отдельная база, null
# выход, никакой сетевой адресации.  Поэтому MPD_TEST_MPD_MUTATE ставится
# здесь и только здесь — на живой пользовательский mpd этот флаг надевать
# нельзя.

set -euo pipefail

if [[ $# -lt 1 ]]; then
	echo "usage: $(basename "$0") [--] команда [аргументы...]" >&2
	exit 2
fi

if [[ "$1" == "--" ]]; then
	shift
fi

MPD_BIN="${MPD_BIN:-mpd}"
if ! command -v "$MPD_BIN" >/dev/null 2>&1 && [[ ! -x "$MPD_BIN" ]]; then
	# Отдельно от «не найдено»: каталог сборки может лежать на файловой
	# системе, примонтированной noexec, и тогда файл существует, бит x
	# стоит, а исполнить его нельзя — это не опечатка в пути.
	echo "$0: mpd not found or not executable (set MPD_BIN), tried: $MPD_BIN" >&2
	exit 2
fi

dir=$(mktemp -d)
mkdir "$dir/music" "$dir/playlists"

# Только параметры, которые этот mpd действительно знает: pidfile и
# restarter он отвергает как "unrecognized parameter", так что процесс
# гасится по pid нашей же фоновой задачи, а не по pidfile.
cat >"$dir/mpd.conf" <<CONF
music_directory "$dir/music"
playlist_directory "$dir/playlists"
state_file "$dir/state"
database {
  plugin "simple"
  path "$dir/state.db"
}
audio_output {
  type "null"
  name "null"
}
bind_to_address "$dir/socket"
zeroconf_enabled "no"
auto_update "no"
log_level "default"
CONF

cleanup() {
	if [[ -n "${mpd_pid:-}" ]] && kill -0 "$mpd_pid" 2>/dev/null; then
		kill "$mpd_pid" 2>/dev/null || true
		wait "$mpd_pid" 2>/dev/null || true
	fi
	rm -rf "$dir"
}
trap cleanup EXIT

"$MPD_BIN" "$dir/mpd.conf" --stderr >"$dir/mpd.log" 2>&1 &
mpd_pid=$!

for _ in $(seq 1 100); do
	[[ -S "$dir/socket" ]] && break
	sleep 0.1
done

if [[ ! -S "$dir/socket" ]]; then
	echo "$0: mpd did not create $dir/socket; its log:" >&2
	cat "$dir/mpd.log" >&2
	exit 1
fi

rc=0
MPD_TEST_MPD="$dir/socket" MPD_TEST_MPD_MUTATE=1 "$@" || rc=$?

exit "$rc"
