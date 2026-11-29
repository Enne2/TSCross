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
ICON_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/256x256/apps"
SELF="${APPIMAGE:-$(readlink -f "$0")}"

case "${1:-}" in
--install)
    mkdir -p "$DESKTOP_DIR" "$ICON_DIR"
    cp "$HERE/usr/share/icons/hicolor/256x256/apps/tscross.png" "$ICON_DIR/tscross.png"
    chmod +x "$SELF" 2>/dev/null || true
    cat > "$DESKTOP_DIR/tscross.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=TSCross
GenericName=Tiberian Sun engine
Comment=Native cross-platform build of the reconstructed Tiberian Sun engine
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
    rm -f "$DESKTOP_DIR/tscross.desktop" "$ICON_DIR/tscross.png"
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
Name=TSCross
GenericName=Tiberian Sun engine
Comment=Native cross-platform build of the reconstructed Tiberian Sun engine
Exec=usr/bin/Game %F
Icon=tscross
Terminal=false
Categories=Game;StrategyGame;
Keywords=tiberian;sun;rts;strategy;
DESKTOP

ICON="$APP/usr/share/icons/hicolor/256x256/apps/tscross.png"
if command -v magick >/dev/null; then
    magick -size 256x256 xc:'#0b1a24' -fill '#7fc8f8' -stroke '#7fc8f8' -strokewidth 6 \
        -draw "line 28,228 228,28" -stroke none -fill '#e8f4ff' -pointsize 96 \
        -gravity center -annotate +0+8 'TS' "$ICON"
elif command -v convert >/dev/null; then
    convert -size 256x256 xc:'#0b1a24' -fill '#7fc8f8' -stroke '#7fc8f8' -strokewidth 6 \
        -draw "line 28,228 228,28" -stroke none -fill '#e8f4ff' -pointsize 96 \
        -gravity center -annotate +0+8 'TS' "$ICON" 2>/dev/null
fi
[ -f "$ICON" ] || { echo "no ImageMagick to draw the icon" >&2; exit 1; }
cp "$ICON" "$APP/tscross.png"

TOOL=${APPIMAGETOOL:-$WORK/appimagetool.AppImage}
if [ ! -x "$TOOL" ]; then
    curl -sL -o "$TOOL" \
        https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
    chmod +x "$TOOL"
fi

ARCH=x86_64 "$TOOL" --appimage-extract-and-run --comp zstd "$APP" "$OUTPUT"
echo "wrote $OUTPUT"
