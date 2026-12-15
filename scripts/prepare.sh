#!/usr/bin/env bash
# Собирает исходники Inkogram: берёт AyuGram Desktop на зафиксированном
# коммите, накладывает патчи из patches/ и копирует файлы из overlay/.
# Использование: scripts/prepare.sh [папка]   (по умолчанию ./build-src)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="${1:-$ROOT/build-src}"
source "$ROOT/UPSTREAM"

if [ ! -d "$DEST/.git" ]; then
  git init -q "$DEST"
  git -C "$DEST" remote add origin "$repo"
fi
git -C "$DEST" fetch -q --depth 1 origin "$commit"
git -C "$DEST" checkout -q --force FETCH_HEAD
git -C "$DEST" submodule update --init --recursive --depth 1

for p in "$ROOT"/patches/*.patch; do
  echo "patch: $(basename "$p")"
  git -C "$DEST" apply --whitespace=nowarn "$p"
done

cp -R "$ROOT/overlay/." "$DEST/"
echo "Готово: исходники Inkogram в $DEST"
