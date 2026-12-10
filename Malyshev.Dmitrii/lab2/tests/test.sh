#!/usr/bin/env bash
set -u
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$DIR"
WORK="$(mktemp -d)"
PASS=0
FAIL=0
export QT_QPA_PLATFORM=offscreen

wait_for() { local t=$1; shift; for ((i = 0; i < t * 10; i++)); do "$@" && return 0; sleep 0.1; done; return 1; }
ok()  { echo "  [PASS] $1"; PASS=$((PASS + 1)); }
bad() { echo "  [FAIL] $1"; FAIL=$((FAIL + 1)); }
check() { local d="$1"; shift; if "$@"; then ok "$d"; else bad "$d"; fi; }

cleanup() {
    pkill -KILL -x "host_mmap|host_shm|host_pipe" 2>/dev/null
    rm -rf "$WORK"
}
trap cleanup EXIT

alive()             { [ -r "/proc/$1/stat" ] && ! grep -q ') Z' "/proc/$1/stat"; }
no_leftover_shm()   { ! ls /dev/shm 2>/dev/null | grep -q '^wolf_goats_'; }
no_processes()      { ! pgrep -x "host_mmap|host_shm|host_pipe" >/dev/null; }
file_has()          { grep -qF -- "$2" "$1"; }

echo "== Сборка"
build_quiet() { bash "$DIR/build.sh" >"$WORK/build.log" 2>&1; }
check "build.sh завершается успешно" build_quiet
TYPES=""
for f in src/conn_*.cpp; do t="${f#src/conn_}"; TYPES="$TYPES ${t%.cpp}"; done
for t in $TYPES; do
    check "для conn_$t собран исполняемый файл host_$t" test -x "$DIR/host_$t"
done
check "есть все три вида: mmap, shm, pipe" test "$(echo $TYPES | wc -w)" -eq 3
check "после сборки нет промежуточных файлов CMake" test ! -e "$DIR/build" -a ! -e "$DIR/CMakeCache.txt"
check "флаги -Wall и -Werror заданы в CMakeLists.txt" grep -q -- "-Wall -Werror" "$DIR/CMakeLists.txt"

echo "== Правила игры (юнит-тест)"
logic_test() { g++ -std=c++17 -Wall -Werror -o "$WORK/test_logic" tests/test_logic.cpp src/game_logic.cpp && "$WORK/test_logic" >"$WORK/logic.out"; }
check "правила игры: пороги 70/n и 20/n, воскрешение, диапазоны" logic_test
[ -s "$WORK/logic.out" ] && sed 's/^/    /' "$WORK/logic.out"

echo "== Полная игра по каждому виду взаимодействия"
for t in $TYPES; do
    out="$WORK/run_$t.log"
    timeout 90 "./host_$t" --timeout-ms 20 --quit-on-end >"$out" 2>&1
    code=$?
    check "$t: игра дошла до конца, код возврата 0 (получен $code)" test "$code" -eq 0
    check "$t: козлёнок подключился"                  file_has "$out" "goat joined"
    check "$t: козлёнок получил сигнал окончания и завершился" file_has "$out" "goat: game over, exiting"
    check "$t: нет процессов-сирот и зомби"            no_processes
    check "$t: объекты общей памяти удалены"           no_leftover_shm
done

echo "== Обрыв связи (козлёнок убит посреди игры): тайм-аут и остановка"
for t in $TYPES; do
    out="$WORK/kill_$t.log"
    "./host_$t" --timeout-ms 500 --quit-on-end >"$out" 2>&1 &
    HPID=$!
    # Ждём появления процесса-козлёнка и убиваем его через 0.6 с: игра не может закончиться
    # раньше двух ходов (1 с), поэтому обрыв связи гарантированно происходит посреди игры.
    CPID=""
    for ((i = 0; i < 50; i++)); do
        CPID=$(pgrep -P "$HPID" | head -n 1)
        [ -n "$CPID" ] && break
        sleep 0.1
    done
    if [ -z "$CPID" ]; then bad "$t: не найден процесс козлёнка"; wait "$HPID" 2>/dev/null; continue; fi
    sleep 0.6
    kill -KILL "$CPID"
    START=$(date +%s)
    wait "$HPID"; code=$?
    SPENT=$(( $(date +%s) - START ))
    check "$t: хост остановил игру с ошибкой (код $code)"        test "$code" -ne 0
    check "$t: обрыв обнаружен не позже чем за 8 с (прошло $SPENT с)" test "$SPENT" -le 8
    check "$t: ошибка записана в лог"                            file_has "$out" "Связь с козлёнком прервана"
    check "$t: нет процессов-сирот"                              no_processes
    check "$t: объекты общей памяти удалены"                     no_leftover_shm
done

echo "== Хост убит посреди игры: козлёнок сам останавливается (тайм-аут 5 с)"
for t in $TYPES; do
    out="$WORK/hostkill_$t.log"
    "./host_$t" --timeout-ms 500 --quit-on-end >"$out" 2>&1 &
    HPID=$!
    CPID=""
    for ((i = 0; i < 50; i++)); do
        CPID=$(pgrep -P "$HPID" | head -n 1)
        [ -n "$CPID" ] && break
        sleep 0.1
    done
    if [ -z "$CPID" ]; then bad "$t: не найден процесс козлёнка"; kill -KILL "$HPID" 2>/dev/null; wait "$HPID" 2>/dev/null; continue; fi
    sleep 0.6
    kill -KILL "$HPID"
    wait "$HPID" 2>/dev/null
    gone() { ! alive "$CPID"; }
    check "$t: козлёнок остановился сам после потери хоста" wait_for 8 gone
    check "$t: объекты общей памяти не остались"             no_leftover_shm
done

echo
echo "Итого: пройдено $PASS, провалено $FAIL"
[ "$FAIL" -eq 0 ]
