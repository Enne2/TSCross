# TSCross

A native, cross-platform port of the OpenTS engine for *Tiberian Sun* and *Firestorm*.

The name is an abbreviation for the crossing this project is: the reconstructed engine on one
side, the platforms it was never built for on the other.

TSCross takes the engine the OpenTS project rebuilt and makes it run as a native program on
operating systems and processors the original binary never reached. It is a modified fork: the
engine, its reverse engineering and most of its code are the work of the OpenTS contributors, and
[the original repository](https://github.com/OpenTS-Developers/OpenTS) is where that work happens.
What this project adds is the platform layer, the build for non-Windows targets, and the fixes found
while making it run there.

*Tiberian Sun* is a trademark of Electronic Arts. This project is not affiliated with, endorsed by,
or supported by Electronic Arts. It ships no game data: you need your own copy of the game.

## What runs today

A 32-bit Linux build of the engine that starts, plays the front end, loads a mission, and runs a
skirmish. Measured on x86-64 Linux with clang and `-m32`:

- the whole engine compiles and links, `508` translation units of the engine target plus the VQA
  player and the language resources;
- the renderer runs on Vulkan through bgfx, with OpenGL as the other usable backend;
- audio comes from `miniaudio`, the window and input from SDL3, the UI from RmlUi over the game's
  own TrueType face;
- a map capture draws a 3312×1116 frame of the battlefield from a scenario, headless;
- the first GDI campaign mission has been played to completion.

Where it does not yet reach: other processors (the engine assumes 32-bit `long` and pointer
identities, so a 64-bit build needs those formats decided first), macOS, the consoles, and the
engine's own test programs, which are still Windows-only in the build.

## What you need

Your own copy of *Tiberian Sun* 2.03, with *Firestorm*. Electronic Arts released the game as
freeware in February 2010 and that release works; the version from *The First Decade*, the Steam
*Ultimate Collection* or GOG all supply the same files. Nothing from the game is in this
repository, and the build produces no asset of its own.

The build needs a 32-bit toolchain: clang or GCC able to target i386, a 32-bit SDL3 and its
dependencies, CMake 3.23 or newer and Ninja. On Fedora the runtime libraries exist as i686 packages
but their `-devel` links do not, so a directory of `.so` links is enough to link against them; the
[Native build](docs/NATIVE-BUILD.md) page has the commands, the record layouts the build asserts at
32 bits, and the traps that cost time.

## Building

```bash
git clone --recurse-submodules https://github.com/Enne2/TSCross.git
cd TSCross
cmake -S . -B build/native32 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 \
  -DCMAKE_EXE_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_SHARED_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_LIBRARY_PATH="$HOME/sys32"
cmake --build build/native32 -j"$(nproc)"
```

The result is `build/native32/bin/Game`, an ELF executable, with the UI documents beside it.

To hand someone a single file instead, `tools/appimage/build-appimage.sh` packs the built engine and
an asset directory into an AppImage; see [the build page](docs/BUILDING.md#one-file-the-appimage).

## Running

```bash
cd build/native32/bin
./Game -DATADIR=/path/to/TiberianSun
```

`-DATADIR` names the folder that holds the `.MIX` files — the `SUN` directory of a retail or
freeware install, not its parent. Saved games, logs and screenshots go beside the executable unless
`-USERDIR` says otherwise; the debug log is written to `~/.local/state/OpenTS/` and records what
the engine did, including the scenario load, the renderer chosen and the radar's state.

### Debug aids

These exist for measuring and for reaching a state worth investigating. None of them changes
anything unless it is asked for.

| Switch | Effect |
| --- | --- |
| `OPENTS_FPS=1` | Frame rate readout at the top left of every frame |
| `-WARP=MISSION:<map>` | Start that scenario: no front end, no briefing, no startup movies |
| `-WARP=LOADSAVE:<file>` | Load that saved game and play it, bare file name as the save dialog gives it |
| `-WARP=LIST` | List the scenarios and saved games this install offers, then exit |
| `-WARP=AUDIT` | Report the trigger chains and the build strip's tooltips once a scenario runs |

A warp that starts a game is used once, so the front end that returns when a match ends does not
reload the save, and `[Options] ScrollPace` in `sun.ini` sets how many scroll steps a second the
tactical map is paced at (`20` to `300`, default `60`, which is the original game's speed on a
machine drawing sixty frames a second).

```bash
OPENTS_FPS=1 ./Game -DATADIR=/path/to/TiberianSun -WARP=LOADSAVE:SAVE1.SAV
```

## What this fork changed

The list is short and every entry has the reason it was needed in its commit message.

- **The platform layer.** `code/compat/` supplies the Win32 headers a POSIX build has no
  equivalents for, and `code/win32_compat.cpp` implements them with POSIX and SDL calls: files
  through `open`/`read`/`write` with a case-insensitive `FindFirstFileA`, threads through pthread
  with a recursive `CRITICAL_SECTION`, time from `CLOCK_MONOTONIC`, disk space from `statvfs`,
  memory from `sysinfo`, and a `CommandLineToArgvW` that follows the Win32 quoting rules. The
  language library is read as a resource file rather than loaded as code.
- **The window handle.** `Main_Window_Native` read only the Win32 HWND property, so bgfx was handed
  a null handle on X11 and Wayland. It now reads the surface and display those platforms supply.
- **The radar pane.** A mission queues its EVA transmissions as movies in the radar pane; when one
  finished, the pane stayed in a movie state with an empty queue and the map was never blitted
  again. It returns to the map when the queue is empty.
- **A null trigger chain.** A tag whose triggers have all detached keeps a null chain head, and
  walking it was undefined behaviour the compiler was entitled to assume could not happen, so a
  mission ended at the first local variable it set. The chain heads are checked.
- **The price line.** The retail language library writes its price line as `"$%d"`, one conversion
  for the price alone, while the engine's own file writes `"{}\r${}"`. Matching the conversions to
  the arguments they ask for makes the tooltip right with either library.
- **Scrolling** now follows the clock for its ramp as well as its steps, so a slow frame no longer
  loses distance and a pan reaches full speed in an eighth of a second rather than half a second.

## Licence and attribution

The engine is licensed under the GNU General Public License version 3 or later, with the additional
terms per Section 7 that Electronic Arts attached to the source it released, reproduced in
[LICENSE.md](LICENSE.md). Those terms do not grant any right in Electronic Arts' trademarks, require
this notice to travel with the program, and require a modified version to be marked as such — which
is what this fork is, and says so at the top.

The engine, its reconstruction and the bulk of this source are the work of the
[OpenTS contributors](https://github.com/OpenTS-Developers/OpenTS). The files carry their copyright
notices; where a file is unmodified, the notice names only them. Everything this fork added is
offered under the same licence.
