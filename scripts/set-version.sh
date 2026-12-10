#!/usr/bin/env bash
# Escribe el archivo VERSION de Zephyr a partir de una versión semver.
#   scripts/set-version.sh 1.2.3          -> 1.2.3
#   scripts/set-version.sh 1.3.0-dev.4    -> 1.3.0-dev.4 (EXTRAVERSION = dev.4)
set -euo pipefail

VERSION="${1:?uso: set-version.sh <semver>}"
VERSION="${VERSION#v}"
VERSION="${VERSION%%+*}"            # descarta metadata de build (+...)
CORE="${VERSION%%-*}"
EXTRA=""
if [[ "$VERSION" == *-* ]]; then
  EXTRA="${VERSION#*-}"
fi

IFS=. read -r MAJOR MINOR PATCH <<< "$CORE"
for n in "$MAJOR" "$MINOR" "$PATCH"; do
  if ! [[ "$n" =~ ^[0-9]+$ ]] || (( n > 255 )); then
    echo "Versión inválida para Zephyr (cada número debe ser 0-255): $VERSION" >&2
    exit 1
  fi
done
if ! [[ "$EXTRA" =~ ^[a-z0-9.-]*$ ]]; then
  echo "Pre-release inválido para Zephyr (solo [a-z0-9.-]): $EXTRA" >&2
  exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cat > "$ROOT/VERSION" <<VER
VERSION_MAJOR = $MAJOR
VERSION_MINOR = $MINOR
PATCHLEVEL = $PATCH
VERSION_TWEAK = 0
EXTRAVERSION = $EXTRA
VER
echo "VERSION -> $VERSION"
