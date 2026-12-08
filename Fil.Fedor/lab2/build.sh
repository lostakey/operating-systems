#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT HUP INT TERM
testing=OFF
if [ "${1:-}" = test ]; then testing=ON; fi
cmake -S . -B "$build" -DBUILD_TESTING="$testing"
cmake --build "$build" --parallel
if [ "$testing" = ON ]; then
    ctest --test-dir "$build" --output-on-failure
fi
for program in "$build"/host_* "$build"/client_*; do
    cp "$program" .
done
