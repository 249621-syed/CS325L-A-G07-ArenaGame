#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

if ! command -v qmake >/dev/null 2>&1; then
    echo "Qt 5 qmake was not found."
    echo "Install the dependencies with:"
    echo "  sudo apt update"
    echo "  sudo apt install -y build-essential qtbase5-dev qt5-qmake"
    exit 1
fi

echo "[1/2] Building server, client, workers and experiment programs..."
make

echo "[2/2] Building the Qt application..."
make qt

if [[ ! -x ./bin/g7_arena ]]; then
    echo "Build finished, but ./bin/g7_arena was not created."
    exit 1
fi

export G7_BIN="$ROOT_DIR/bin"
echo "Starting Multiplayer Arena Game..."
exec ./bin/g7_arena "$@"
