#!/bin/bash
# Packs a built engine and a game install into one AppImage.
#
#   build-appimage.sh <build-dir> <assets-dir> [output.AppImage]
#
# <build-dir> holds bin/Game and the ui/ folder beside it. <assets-dir> is the SUN directory
# that holds the .MIX files, the one a retail or freeware install keeps, not its parent.
set -eu

BUILD_DIR=${1:?usage: build-appimage.sh <build-dir> <assets-dir> [output.AppImage]}
ASSETS_DIR=${2:?usage: build-appimage.sh <build-dir> <assets-dir> [output.AppImage]}
OUTPUT=${3:-$(pwd)/TSCross-$(sed -n 's/^project(TSCross VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt")-i686.AppImage}

WORK=${WORK:-$(pwd)/appimage-work}
APP="$WORK/TSCross.AppDir"
VERSION=$(sed -n 's/^project(TSCross VERSION \([0-9.]*\).*/\1/p' "$(dirname "$0")/../../CMakeLists.txt")

[ -x "$BUILD_DIR/bin/Game" ] || { echo "no Game in $BUILD_DIR/bin" >&2; exit 1; }
[ -d "$ASSETS_DIR" ] || { echo "no assets in $ASSETS_DIR" >&2; exit 1; }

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
cp -al "$ASSETS_DIR" "$APP/usr/share/tscross/assets/SUN" 2>/dev/null || \
    cp -r "$ASSETS_DIR" "$APP/usr/share/tscross/assets/SUN"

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

exec "$HERE/usr/bin/Game" -DATADIR="$HERE/usr/share/tscross/assets/SUN" -USERDIR="$USERDIR" "$@"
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

# The icon is the game's own, taken from the install rather than shipped: the repository holds no
# Electronic Arts artwork. An .ICO named SUN.ICO sits in the SUN directory; failing that, the
# executable's resource carries the same mark.
ICON_ICO=${ICON_SOURCE:-$ASSETS_DIR/SUN.ICO}
if [ ! -f "$ICON_ICO" ] && [ -f "$ASSETS_DIR/Game.exe" ] && command -v wrestool >/dev/null 2>&1; then
    ICON_ICO="$WORK/game-icon.ico"
    wrestool -x -t 14 "$ASSETS_DIR/Game.exe" > "$ICON_ICO"
fi
[ -f "$ICON_ICO" ] || {
    echo "no icon: pass ICON_SOURCE=/path/to/SUN.ICO, or a SUN directory that has one" >&2
    exit 1
}

IM=
if command -v magick >/dev/null; then IM=magick; elif command -v convert >/dev/null; then IM=convert; fi
[ -n "$IM" ] || { echo "no ImageMagick to convert the icon" >&2; exit 1; }

# An icon file carries several sizes. For each size the bundle needs, take the smallest layer that
# is still large enough, so 32 and 16 stay as the artist drew them instead of being resampled.
LAYOUT=$("$IM" identify "$ICON_ICO" 2>/dev/null | sed -n 's/.* ICO \([0-9]*\)x.*/\1/p')
[ -n "$LAYOUT" ] || { echo "cannot read the sizes in $ICON_ICO" >&2; exit 1; }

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
    layer=$(pick_layer "$size")
    "$IM" "${ICON_ICO}[$layer]" -background none -resize "${size}x${size}" \
        -unsharp 0x0.75+0.75+0.008 "$dir/tscross.png"
done
cp "$APP/usr/share/icons/hicolor/256x256/apps/tscross.png" "$APP/tscross.png"

TOOL=${APPIMAGETOOL:-$WORK/appimagetool.AppImage}
if [ ! -x "$TOOL" ]; then
    curl -sL -o "$TOOL" \
        https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
    chmod +x "$TOOL"
fi

ARCH=x86_64 "$TOOL" --appimage-extract-and-run --comp zstd "$APP" "$OUTPUT"
echo "wrote $OUTPUT"
