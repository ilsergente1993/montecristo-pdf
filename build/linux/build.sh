#!/bin/bash
set -e
cd "$(dirname "$0")/../.."
OUT=build/linux/out
TARGET="${1:-pdfviewer}"
echo "==> engine sources"
python3 scripts/fetch_pdfengine.py
echo "==> configure"
cmake -S . -B "$OUT" -G Ninja -DCMAKE_POLICY_VERSION_MINIMUM=3.5
echo "==> build ($TARGET)"
cmake --build "$OUT" --target "$TARGET"
echo
echo "done: $OUT/montecristo"
