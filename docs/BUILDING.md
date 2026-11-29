# Building TSCross

This project builds a native executable for the machine it is compiled on. The one target that is
known to work is 32-bit x86 on Linux, built with clang or GCC and `-m32`.

The 32-bit requirement is not a preference. The engine's save files and network packets carry
pointer identities at a fixed width, `code/vqalib/loader.cpp` asserts that its ADPCM stream-state
record is twelve bytes on disk, and much of the reconstructed code assumes `long` is four bytes. A
64-bit build needs those formats decided deliberately rather than by a compiler flag.

## Requirements

| Component | Requirement |
| --- | --- |
| Host | Linux on x86-64 |
| Target | 32-bit x86 (`-m32`) |
| Processor | SSE4.2, which bgfx's `bx` sets as its minimum and uses without a run-time check |
| Compiler | clang or GCC with 32-bit support, C++20 |
| Libraries | 32-bit SDL3 sources (built with the project), Mesa's 32-bit drivers, and the 32-bit runtime libraries the submodules want |
| CMake | 3.23 or newer, Ninja recommended |

`thirdparty/` holds the sources as submodules, so a clone needs `--recurse-submodules`, and a first
configure downloads the pinned bgfx, bx and bimg revisions.

## The 32-bit link

Fedora and its relatives ship the i686 runtime libraries but not their `-devel` links, so the linker
has nothing to resolve `-lX11` and friends against. A directory of `.so` links is enough:

```bash
mkdir -p ~/sys32 && cd ~/sys32
for f in /usr/lib/lib*.so.*; do
    ln -sf "$f" "$(basename "$f" | sed -E 's/\.so\..*$//').so"
done
# libc.so and libm.so must be the GNU ld scripts from /lib, not links to the .so.6 files:
# the scripts pull in libc_nonshared.a and ld-linux.so.2, which the link needs.
for n in libc libm libdl libpthread librt; do
    [ -f "/lib/$n.so" ] && head -c 20 "/lib/$n.so" | grep -q "GNU ld script" && cp "/lib/$n.so" .
done
```

## Configure and build

```bash
cmake -S . -B build/native32 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 \
  -DCMAKE_EXE_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_SHARED_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_LIBRARY_PATH="$HOME/sys32"
cmake --build build/native32 -j"$(nproc)"
```

`-DSDL_X11_XSCRNSAVER=OFF` is only needed when the XScreenSaver development package is absent.
The build writes `build/native32/bin/Game` and copies the UI documents beside it.

## Running

```bash
cd build/native32/bin
./Game -DATADIR=/path/to/TiberianSun
```

`-DATADIR` names the directory that holds the `.MIX` files, which is the `SUN` directory of an
install rather than its parent. Two environment details decide whether a run starts at all:

- a 32-bit process needs a **32-bit Vulkan ICD**. A session that exports `VK_ICD_FILENAMES` with the
  x86-64 JSON makes `vkCreateInstance` return `VK_ERROR_INCOMPATIBLE_DRIVER`, bgfx falls back to
  OpenGL, and Mesa 26.2.6 crashes in its GLSL front end while the shader cache recompiles the
  overlay program. `VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.i686.json` keeps it on Vulkan;
- an X server writes its lock file into `$TMPDIR`, so point `TMPDIR` at a directory on disk where
  the user's quota on `/tmp` is exhausted.

[The native build page](NATIVE-BUILD.md) documents the platform layer, the debug aids, the record
layouts the build asserts and the work an ARM target needs.

## One file: the AppImage

`tools/appimage/build-appimage.sh` packs the built engine and a game install into a single
executable:

```bash
tools/appimage/build-appimage.sh build/native32 "/path/to/SUN" ~/TSCross-0.3.0-i686.AppImage
```

Pass `none` instead of an asset directory to pack the engine alone: `AppRun` then leaves the data
directory to the command line, and the image is eleven megabytes rather than fourteen hundred.

The result is a type-2 AppImage whose `AppRun` names the bundled data directory, creates a writable
user folder under `$XDG_DATA_HOME/TSCross` because the image mounts read-only, points `TMPDIR` at
that folder when the inherited one is not writable, and selects a 32-bit Vulkan ICD when the session
has not chosen one. It carries the engine, the UI documents and the asset tree; it does not carry
the 32-bit system libraries, so the host still needs an i686 glibc and the Mesa drivers, and the
AppImage runtime itself is x86-64.

The image registers itself in the application menu when asked, which is the one thing it does
besides playing:

```bash
~/TSCross-0.3.0-i686.AppImage --install     # menu entry and icon in ~/.local/share, nothing system-wide
~/TSCross-0.3.0-i686.AppImage --uninstall   # removes both
```

The entry appears in the menu as *Tiberian Sun*, with `GenericName=TSCross` and a comment naming
the build, so the modification is identified as such while the game stays findable by the name
players know. The icon is `tools/appimage/icon/tscross.png`: the game's 48-pixel emblem, redrawn at 1024 by
Meshy's `nano-banana-2` with that emblem as the reference, then keyed off a flat magenta background
so it stands on any panel colour. It is cut to seven sizes (256 to 16). Nothing Electronic Arts drew
is redistributed: the redraw is this project's image, and the original stays where it belongs, in
the install. `ICON_SOURCE=$ASSETS_DIR/SUN.ICO` packs the original artwork instead, at which point
each size comes from the icon layer that fits it and only the large ones are resampled.

The menu entry points at the image's own path, because the runtime hands it to `AppRun` in
`$APPIMAGE`; move the file and `--install` has to run again. Nothing else is written, so removing
the file removes every trace.

`UPDATE_INFO` is embedded as the image's update information when set, which is the string
`appimageupdatetool` follows; the URL it names must never change, because it is written into every
image already distributed.

The payload includes a commercial game's data, released as freeware. Keep such an image for your
own use: the project distributes no game data, and the licence it uses does not change that.

## Windows

This fork does not build for Windows and its documentation no longer describes how. The code keeps
the guards that made the Windows build possible — every change this fork made sits behind
`if(WIN32)` — so the upstream project can still be built from this tree if a Windows toolchain is
put back in front of it. That is a property preserved for the sake of merges, not a supported
target here.
