#!/usr/bin/env bash
# Wraps a finished ROM-free package (from tools/package_frame.py, run in the ARM64 builder)
# into the Steam Frame install zip.
#
#   tools/frame-release/make-release.sh PACKAGE_DIR_OR_TAR_GZ OUT_DIR [VERSION]
#
# Writes OUT_DIR/VirtuaRacingVR-v<VERSION>-SteamFrame-install.zip and OUT_DIR/SHA256SUMS.
# Refuses anything that looks like a ROM or save.
set -euo pipefail
src="${1:?package dir or .tar.gz}"; out="${2:?output dir}"; ver="${3:-0.1.0}"
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
top="VirtuaRacingVR-v$ver-SteamFrame"
mkdir -p "$work/$top/app" "$out"; out="$(cd "$out" && pwd)"; [[ -d "$src" ]] && src="$(cd "$src" && pwd)" || src="$(cd "$(dirname "$src")" && pwd)/$(basename "$src")"
if [[ -d "$src" ]]; then cp -R "$src/." "$work/$top/app/"
else tar -xzf "$src" -C "$work/$top/app"; fi
[[ -x "$work/$top/app/vrde-vr" ]] || { echo "no vrde-vr in the package" >&2; exit 1; }
mkdir -p "$work/$top/steam"
cp "$here/steam_shortcut.py" "$work/$top/steam/"
cp "$here/install-virtuaracing.sh" "$work/$top/"; chmod +x "$work/$top/install-virtuaracing.sh"
if find "$work/$top" -type f \( -iname '*.32x' -o -iname '*.gp0' -o -iname '*.mds' -o -iname '*.srm' -o -iname '*.md' -o -iname '*.bin' -o -iname '*.smd' \) | grep .; then
    echo "game or save data in the package" >&2; exit 1
fi
zip="$out/VirtuaRacingVR-v$ver-SteamFrame-install.zip"
rm -f "$zip"
(cd "$work" && zip -qr -X "$zip" "$top")
(cd "$out" && shasum -a 256 "$(basename "$zip")" > SHA256SUMS)
echo "$zip"
