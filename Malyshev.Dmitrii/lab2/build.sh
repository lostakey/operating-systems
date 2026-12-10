#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

cleanup() { rm -rf build; }
trap cleanup EXIT

make

echo "Build OK:"
ls host_* client_* 2>/dev/null || true
