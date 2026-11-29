#!/bin/bash
# Packs a built engine and a game install into one AppImage.
#
#   build-appimage.sh <build-dir> <assets-dir|none> [output.AppImage]
#
# <build-dir> holds bin/Game and the ui/ folder beside it. <assets-dir> is the SUN directory
# that holds the .MIX files, the one a retail or freeware install keeps, not its parent; pass
# "none" to pack the engine alone, which then takes -DATADIR on the command line like any other
# build. UPDATE_INFO, when set, is embedded as the AppImage's update information string.
set -eu

BUILD_DIR=${1:?usage: build-appimage.sh <build-dir> <assets-dir> [output.AppImage]}
ASSETS_DIR=${2:?usage: build-appimage.sh <build-dir> <assets-dir|none> [output.AppImage]}
OUTPUT=${3:-$(pwd)/TSCross-$(sed -n 's/^project(TSCross VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt")-i686.AppImage}

WORK=${WORK:-$(pwd)/appimage-work}
APP="$WORK/TSCross.AppDir"
VERSION=$(sed -n 's/^project(TSCross VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt")

[ -x "$BUILD_DIR/bin/Game" ] || { echo "no Game in $BUILD_DIR/bin" >&2; exit 1; }
if [ "$ASSETS_DIR" != "none" ]; then
    [ -d "$ASSETS_DIR" ] || { echo "no assets in $ASSETS_DIR" >&2; exit 1; }
fi

# appimagetool unpacks itself into TMPDIR, and a truncated unpack fails with a message that
# names neither the cause nor TMPDIR. Give it a directory with room.
if [ -z "${TMPDIR:-}" ] || [ ! -w "${TMPDIR:-/nonexistent}" ]; then
    TMPDIR=${HOME:?}/tmp
    mkdir -p "$TMPDIR"
    export TMPDIR
fi

rm -rf "$APP"
mkdir -p "$APP/usr/bin" "$APP/usr/share/tscross/assets" "$APP/usr/share/icons/hicolor/256x256/apps"
cp "$BUILD_DIR/bin/Game" "$APP/usr/bin/"
cp -r "$BUILD_DIR/bin/ui" "$APP/usr/bin/"
for f in sun.ini hallfame.dat; do
    [ -f "$BUILD_DIR/bin/$f" ] && cp "$BUILD_DIR/bin/$f" "$APP/usr/bin/"
done

# The asset tree is linked rather than copied: it is larger than the image can compress away.
if [ "$ASSETS_DIR" != "none" ]; then
    cp -al "$ASSETS_DIR" "$APP/usr/share/tscross/assets/SUN" 2>/dev/null || \
        cp -r "$ASSETS_DIR" "$APP/usr/share/tscross/assets/SUN"
fi

cat > "$APP/AppRun" <<'APPRUN'
#!/bin/bash
set -u
HERE="$(dirname "$(readlink -f "$0")")"

# The bundle is mounted read-only, so the files the game writes go to a folder of its own.
USERDIR="${TSCROSS_USERDIR:-${XDG_DATA_HOME:-$HOME/.local/share}/TSCross}"
mkdir -p "$USERDIR"
for f in sun.ini hallfame.dat; do
    if [ -f "$HERE/usr/bin/$f" ] && [ ! -f "$USERDIR/$f" ]; then
        cp "$HERE/usr/bin/$f" "$USERDIR/" 2>/dev/null || true
    fi
done

# An X server writes its lock file into TMPDIR, which is often a small tmpfs.
if [ -z "${TMPDIR:-}" ] || [ ! -w "${TMPDIR:-/nonexistent}" ]; then
    TMPDIR="$USERDIR/tmp"
    mkdir -p "$TMPDIR"
    export TMPDIR
fi

# A 32-bit engine needs a 32-bit Vulkan driver. Without one bgfx falls back to OpenGL, and the
# Mesa GLSL front end crashes while the overlay's shader compiles.
if [ -z "${VK_ICD_FILENAMES:-}" ]; then
    for icd in /usr/share/vulkan/icd.d/radeon_icd.i686.json \
               /usr/share/vulkan/icd.d/intel_icd.i686.json \
               /usr/share/vulkan/icd.d/lvp_icd.i686.json \
               /usr/share/vulkan/icd.d/nouveau_icd.i686.json; do
        if [ -f "$icd" ]; then
            export VK_ICD_FILENAMES="$icd"
            break
        fi
    done
fi

# Installing is the one thing this image does besides playing: it writes a menu entry and an icon
# into the user's own data directories and touches no system path. The other two arguments undo it.
DESKTOP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICON_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor"
SELF="${APPIMAGE:-$(readlink -f "$0")}"

case "${1:-}" in
--install)
    mkdir -p "$DESKTOP_DIR"
    for size_dir in "$HERE"/usr/share/icons/hicolor/*/apps; do
        size=$(basename "$(dirname "$size_dir")")
        mkdir -p "$ICON_ROOT/$size/apps"
        cp "$size_dir/tscross.png" "$ICON_ROOT/$size/apps/tscross.png"
    done
    chmod +x "$SELF" 2>/dev/null || true
    cat > "$DESKTOP_DIR/tscross.desktop" <<DESKTOP
    # The desktop resolves an icon name through the theme, and a theme that has not seen this
    # name yet shows nothing. An absolute path is not looked up at all.
    ICON_FILE="${XDG_DATA_HOME:-$HOME/.local/share}/icons/tscross.png"
    mkdir -p "$(dirname "$ICON_FILE")"
    cp "$HERE/usr/share/icons/hicolor/256x256/apps/tscross.png" "$ICON_FILE"
    sed -i "s|^Icon=.*|Icon=$ICON_FILE|" "$DESKTOP_DIR/tscross.desktop"
[Desktop Entry]
Type=Application
Name=Tiberian Sun
GenericName=TSCross
Comment=Gioco di strategia in tempo reale: motore ricostruito, build nativa per Linux senza Wine né emulatori (TSCross 0.3.0)
Exec="$SELF" %F
Icon=tscross
Terminal=false
Categories=Game;StrategyGame;
Keywords=tiberian;sun;rts;strategy;
DESKTOP
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
    fi
    echo "TSCross is in the application menu: $DESKTOP_DIR/tscross.desktop"
    echo "The entry points at $SELF, so moving that file means running --install again."
    exit 0
    ;;
--uninstall)
    rm -f "$DESKTOP_DIR/tscross.desktop" "${XDG_DATA_HOME:-$HOME/.local/share}/icons/tscross.png"
    for size_dir in "$HERE"/usr/share/icons/hicolor/*/apps; do
        size=$(basename "$(dirname "$size_dir")")
        rm -f "$ICON_ROOT/$size/apps/tscross.png"
    done
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
    fi
    echo "TSCross is out of the application menu."
    exit 0
    ;;
esac

# An image built without the game data takes -DATADIR on the command line like any other build.
DATA=()
if [ -d "$HERE/usr/share/tscross/assets/SUN" ]; then
    DATA=(-DATADIR="$HERE/usr/share/tscross/assets/SUN")
fi

exec "$HERE/usr/bin/Game" "${DATA[@]}" -USERDIR="$USERDIR" "$@"
APPRUN
chmod +x "$APP/AppRun"

cat > "$APP/tscross.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Tiberian Sun
GenericName=TSCross
Comment=Gioco di strategia in tempo reale: motore ricostruito, build nativa per Linux senza Wine né emulatori (TSCross 0.3.0)
Exec=usr/bin/Game %F
Icon=tscross
Terminal=false
Categories=Game;StrategyGame;
Keywords=tiberian;sun;rts;strategy;
DESKTOP

# The icon is redrawn from the game's own 48-pixel emblem and kept beside this script, so the
# bundle needs nothing from an install to look right. ICON_SOURCE points at another image instead:
# the install's SUN.ICO takes the original artwork, which needs no redrawing.
ICON_SOURCE=${ICON_SOURCE:-$(dirname "$0")/icon/tscross.png}
[ -f "$ICON_SOURCE" ] || { echo "no icon at $ICON_SOURCE" >&2; exit 1; }

IM=
if command -v magick >/dev/null; then IM=magick; elif command -v convert >/dev/null; then IM=convert; fi
[ -n "$IM" ] || { echo "no ImageMagick to convert the icon" >&2; exit 1; }

# An .ICO carries several sizes, and for those the smallest layer that is still large enough beats
# a resample of the biggest: 16, 32 and 48 stay as they were drawn.
KIND=$("$IM" identify -format '%m' "$ICON_SOURCE[0]" 2>/dev/null)
LAYERS=1
LAYOUT=""
if [ "$KIND" = "ICO" ]; then
    LAYOUT=$("$IM" identify "$ICON_SOURCE" 2>/dev/null | sed -n 's/.* ICO \([0-9]*\)x.*/\1/p')
fi

pick_layer() {
    want=$1
    best=-1
    best_size=0
    largest=-1
    largest_size=0
    index=0
    for size in $LAYOUT; do
        if [ "$size" -gt "$largest_size" ]; then
            largest=$index
            largest_size=$size
        fi
        if [ "$size" -ge "$want" ] && { [ "$best" -lt 0 ] || [ "$size" -lt "$best_size" ]; }; then
            best=$index
            best_size=$size
        fi
        index=$((index + 1))
    done
    if [ "$best" -lt 0 ]; then
        echo "$largest"
    else
        echo "$best"
    fi
}

for size in 256 128 96 64 48 32 16; do
    dir="$APP/usr/share/icons/hicolor/${size}x${size}/apps"
    mkdir -p "$dir"
    if [ "$KIND" = "ICO" ]; then
        layer=$(pick_layer "$size")
        "$IM" "${ICON_SOURCE}[$layer]" -background none -resize "${size}x${size}" \
            -unsharp 0x0.75+0.75+0.008 "$dir/tscross.png"
    else
        "$IM" "$ICON_SOURCE" -background none -resize "${size}x${size}" "$dir/tscross.png"
    fi
done
cp "$APP/usr/share/icons/hicolor/256x256/apps/tscross.png" "$APP/tscross.png"

TOOL=${APPIMAGETOOL:-$WORK/appimagetool.AppImage}
if [ ! -x "$TOOL" ]; then
    curl -sL -o "$TOOL" \
        https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
    chmod +x "$TOOL"
fi

UPDATE_ARGS=()
if [ -n "${UPDATE_INFO:-}" ]; then
    UPDATE_ARGS=(-u "$UPDATE_INFO")
fi

ARCH=x86_64 "$TOOL" --appimage-extract-and-run --comp zstd "${UPDATE_ARGS[@]}" "$APP" "$OUTPUT"
echo "wrote $OUTPUT"
