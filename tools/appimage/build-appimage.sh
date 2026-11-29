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
    rm -f "$DESKTOP_DIR/tscross.desktop"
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

# The mark is drawn here rather than shipped as a binary: a dark plate, the four corner brackets
# of a targeting display, the project's initials and a marker line.
IM=
if command -v magick >/dev/null; then IM=magick; elif command -v convert >/dev/null; then IM=convert; fi
[ -n "$IM" ] || { echo "no ImageMagick to draw the icon" >&2; exit 1; }

WORK_ICON="$WORK/icon"
mkdir -p "$WORK_ICON"
FONT=$(fc-match -f '%{file}' 'Cantarell:style=Extra Bold' 2>/dev/null || true)
[ -n "$FONT" ] || FONT=$(fc-match -f '%{file}' 'sans:style=Bold')

"$IM" -size 512x512 -define gradient:angle=100 gradient:'#1a2f3d-#060b10' "$WORK_ICON/base.png"
"$IM" "$WORK_ICON/base.png" \
    -stroke '#5f97b6' -strokewidth 10 -fill none \
    -draw "line 60,128 60,60 line 60,60 128,60 line 384,60 452,60 line 452,60 452,128 line 60,384 60,452 line 60,452 128,452 line 384,452 452,452 line 452,452 452,384" \
    -font "$FONT" -pointsize 250 -gravity center -fill '#0d1a22' -annotate -76+6 'T' -annotate +76+6 'S' \
    -font "$FONT" -pointsize 250 -gravity center -fill '#e4f2fd' -annotate -74+2 'T' -fill '#86c4ea' -annotate +74+2 'S' \
    -stroke '#7fc8f8' -strokewidth 3 -draw "line 116,406 236,406 line 276,406 396,406" \
    -stroke none -fill '#7fc8f8' -draw "polygon 256,394 268,406 256,418 244,406" \
    "$WORK_ICON/flat.png"
"$IM" "$WORK_ICON/flat.png" \( -size 512x512 xc:none -fill white -draw "roundrectangle 4,4,507,507,74,74" \) \
    -alpha off -compose CopyOpacity -composite "$WORK_ICON/rounded.png"

for size in 256 128 64 48 32; do
    dir="$APP/usr/share/icons/hicolor/${size}x${size}/apps"
    mkdir -p "$dir"
    "$IM" "$WORK_ICON/rounded.png" -resize "${size}x${size}" "$dir/tscross.png"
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
