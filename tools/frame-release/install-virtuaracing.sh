#!/usr/bin/env bash
# Installs Virtua Racing VR on a Valve Steam Frame as an ordinary Steam library entry.
#
#   ./install-virtuaracing.sh                        on the Frame itself (a terminal or SSH)
#   ./install-virtuaracing.sh --frame steamos@frame.local
#                                                    from a computer that can SSH to the Frame
#   ./install-virtuaracing.sh --uninstall            removes the library entry and the install folder
#                                                    (your ROM, saves and settings stay)
#
# Options (before or after --frame):
#   --dir PATH       install folder (default ~/Games/VirtuaRacingVR)
#   --title NAME     library title (default "Virtua Racing VR")
#   --rom FILE       copy your own ROM into the game's data folder right away
#
# The game needs your own raw US Virtua Racing Deluxe 32X ROM (SHA-1
# 18dfdeb50780c2623e60a6587d7ed701a1cf81f1). No ROM is in this download. Put it at
#   ~/.local/share/VirtuaRacingVR/Virtua Racing Deluxe (USA).32x
# The launcher checks it before starting. Saves and settings live in that folder too.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
name="Virtua Racing VR"
install_dir="$HOME/Games/VirtuaRacingVR"
steam_root="$HOME/.local/share/Steam"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}/VirtuaRacingVR"
rom=""
uninstall=0

say() { printf '%s\n' "$*"; }
die() { printf 'install-virtuaracing: %s\n' "$*" >&2; exit 1; }

# ---- from a computer: run it on the Frame --------------------------------------
if [[ "${1:-}" == "--frame" ]]; then
    target="${2:-}"
    [[ -n "$target" ]] || die "--frame needs the headset's SSH address, like steamos@frame.local"
    shift 2
    tmp="/tmp/virtuaracing-install-$$"
    say "Copying the package to $target ..."
    ssh -n "$target" "mkdir -p $tmp"
    scp -q -r "$here"/. "$target:$tmp/"
    args=""
    for a in "$@"; do args+=" $(printf '%q' "$a")"; done
    status=0
    ssh -t "$target" "bash $tmp/install-virtuaracing.sh$args" || status=$?
    ssh -n "$target" "rm -rf $tmp"
    exit $status
fi

while [[ $# -gt 0 ]]; do
    case "$1" in
        --dir) install_dir="${2:?--dir needs a path}"; shift 2 ;;
        --title) name="${2:?--title needs a name}"; shift 2 ;;
        --rom) rom="${2:?--rom needs a file}"; shift 2 ;;
        --uninstall) uninstall=1; shift ;;
        *) die "unknown option $1" ;;
    esac
done
# a --dir typed as ~/x or $HOME/x reaches here unexpanded when sent over --frame
install_dir="${install_dir/#\~/$HOME}"
install_dir="${install_dir/#\$HOME/$HOME}"

[[ "$(uname -m)" == "aarch64" && -d "$steam_root" ]] \
    || die "run this on the Steam Frame (or use --frame steamos@<headset> from a computer)"

game_running() { pgrep -f '[r]eaper SteamLaunch' >/dev/null 2>&1; }
helper="$install_dir/steam/steam_shortcut.py"
[[ -f "$helper" ]] || helper="$here/steam/steam_shortcut.py"

# ---- uninstall -----------------------------------------------------------------
if [[ $uninstall -eq 1 ]]; then
    game_running && die "a game is running; quit it first (Steam restarts to drop the entry)"
    appid="$(python3 "$helper" appid "$name" 2>/dev/null || true)"
    python3 "$helper" remove "$name"
    if [[ -n "$appid" ]]; then
        python3 - "$appid" <<'PY'
import glob, json, os, sys
app = sys.argv[1]
path = os.path.expanduser("~/.config/openvr/config/steamvr.vrsettings")
try:
    data = json.load(open(path))
    if data.pop("steam.app." + app, None) is not None:
        json.dump(data, open(path, "w"), indent=3)
except (OSError, ValueError):
    pass
for f in glob.glob(os.path.expanduser("~/.config/openvr/config/openxr/steam.app.%s_*_binding.json" % app)):
    os.remove(f)
PY
    fi
    rm -rf "$install_dir"
    rmdir "$(dirname "$install_dir")" 2>/dev/null || true
    say "$name is gone from the library. Your ROM, saves and settings are still in $data_dir."
    exit 0
fi

[[ -x "$here/app/vrde-vr" ]] || die "no app/vrde-vr next to this script"
game_running && die "a game is running; quit it first (Steam restarts once during the install)"
command -v python3 >/dev/null || die "python3 is needed"

# ---- files ---------------------------------------------------------------------
say "Installing to $install_dir ..."
mkdir -p "$install_dir"
# replace the game files in place; the ROM, saves and settings live in $data_dir
for item in vrde vrde-vr openxr-colour-probe launch-vr.sh launch-flat.sh launch-openxr-probe.sh rom_preflight.py \
            README.txt LICENSE licenses source.tar.gz BUILD-METADATA.json SHA256SUMS; do
    [[ -e "$here/app/$item" ]] || continue
    rm -rf "${install_dir:?}/$item"
    cp -r "$here/app/$item" "$install_dir/$item"
done
rm -rf "$install_dir/steam"
cp -r "$here/steam" "$install_dir/steam"
chmod +x "$install_dir/vrde" "$install_dir/vrde-vr" "$install_dir/openxr-colour-probe" "$install_dir"/launch-*.sh

# ---- your ROM ------------------------------------------------------------------
rom_file="$data_dir/Virtua Racing Deluxe (USA).32x"
if [[ -n "$rom" ]]; then
    [[ -f "$rom" ]] || die "no ROM at $rom"
    mkdir -p "$data_dir"
    cp -f "$rom" "$rom_file"
    python3 "$install_dir/rom_preflight.py" "$rom_file" \
        || { rm -f "$rom_file"; die "that file is not the raw US Virtua Racing Deluxe ROM"; }
elif [[ -f "$rom_file" ]]; then
    say "Using the ROM already in $data_dir."
else
    say "Next: put your own raw US Virtua Racing Deluxe ROM at"
    say "  $rom_file"
    say "(or run this again with --rom /path/to/your.32x)."
fi

# ---- the library entry ---------------------------------------------------------
say "Adding $name to the Steam library (Steam restarts for a moment) ..."
python3 "$install_dir/steam/steam_shortcut.py" add "$name" "$install_dir/launch-vr.sh" "$install_dir" \
    --vr --refresh 120 --eye 2160

cat <<EOF

Done. Start "$name" from your Steam library; it opens in VR.
ROM, saves and settings: $data_dir
If you use a Saturn Arcade Racer wheel, set the entry's Controller setting to Disable Steam Input.
EOF
