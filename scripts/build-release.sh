#!/usr/bin/env bash
# Compila el firmware con la versión indicada y deja los binarios en dist/.
# Lo llama semantic-release (paso "prepare") con ${nextRelease.version}.
set -euo pipefail

VERSION="${1:?uso: build-release.sh <semver>}"
BOARD="frdm_mcxn947/mcxn947/cpu0"
NAME="TestMCXN947_Zephyr_LED"

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT/../build-release"

bash "$ROOT/scripts/set-version.sh" "$VERSION"
west build -p always -b "$BOARD" -d "$BUILD_DIR" "$ROOT"

rm -rf "$ROOT/dist"
mkdir -p "$ROOT/dist"
for ext in elf bin hex; do
  cp "$BUILD_DIR/zephyr/zephyr.$ext" "$ROOT/dist/${NAME}-v${VERSION}.${ext}"
done
ls -l "$ROOT/dist"
