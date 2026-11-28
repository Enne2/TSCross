# Native (non-Windows) build — experimental

This document describes an **experimental** native build of OpenTS for Linux, added by this
fork. It is not part of the supported matrix: the supported targets are 32-bit and 64-bit
Windows with Visual Studio 2022, as [BUILDING.md](BUILDING.md) states. Nothing here changes
the Windows build, which is guarded by `if(WIN32)` in every place this work touches.

The reason is portability: reaching other architectures needs a native binary, without Wine
and without a CPU emulator.

## The layers the engine already had

The platform-specific parts of the engine had already been moved behind portable layers:

| Concern | Layer |
| --- | --- |
| Window, input, events | `code/sdl/` (SDL3) |
| Rendering | bgfx, with D3D11/D3D12/Vulkan/OpenGL backends selectable |
| Audio | `miniaudio` (`code/audio/audiodevice_ma.cpp`) |
| Files | `code/file_posix.cpp` next to `file_win.cpp` |
| Sockets | `code/netsocket_posix.cpp` next to `netsocket_win32.cpp` |
| Crash reporting | `code/except.cpp`, already split by `#if defined(_WIN32)` |
| Video | the in-tree VQA player in `code/vqalib/`, no external codec |

What remained was the Win32 surface. It is small and concentrated: `code/win.h` pulls in five
headers (`windows.h`, `mmsystem.h`, `windowsx.h`, `winnt.h`, `winuser.h`), and 67 translation
units reach it. A measurement before this work found 155 of 518 translation units compiling
with nothing but the engine's own headers; the rest stopped on that include chain.

## What this fork adds

### `code/compat/` — the Win32 headers, on POSIX

Thirty-two headers that shadow the Windows SDK names (`windows.h`, `mmsystem.h`, `winsock.h`,
`winnt.h`, `winuser.h`, `windowsx.h`, `windef.h`, `io.h`, `dos.h`, `commctrl.h`, `sal.h`,
`intrin.h`, `tchar.h`, and the finer-grained `*api.h` names) and all include one file:

- **`code/compat/win32_compat.h`** — the declarations: integral types, handles, the record
  layouts the engine shares with the original formats, the constants it names, the SAL
  annotation macros, the unsuffixed ANSI aliases (`GetFileAttributes` →
  `GetFileAttributesA`), and the PE image structures `syncrechook.cpp` walks.

  Layouts are checked with `static_assert` at 32 bits: `WIN32_FIND_DATAA` 320 bytes,
  `DIBSECTION` 84, `LARGE_INTEGER` 8, `BITMAP` 24, `ULARGE_INTEGER` 8,
  `WIN32_FILE_ATTRIBUTE_DATA` 36.

  One trap worth keeping written down: **`__in`, `__out` and `__inout` must not be defined**.
  They are Microsoft keywords, and clang's `-fms-extensions` treats them as such; spelling them
  as empty macros collides with libstdc++ and breaks every standard header with
  `expected expression`.

### `code/win32_compat.cpp` — the implementations

POSIX and SDL calls behind those declarations, plus `main()` calling the engine's `WinMain()`.
The parts that matter are real, not placeholders:

- files: `open`/`read`/`write`/`lseek`/`ftruncate`, and `FindFirstFileA`/`FindNextFileA` over
  `opendir` + `fnmatch(..., FNM_CASEFOLD)` so the case-insensitive matching the game expects
  still holds on a case-sensitive filesystem;
- threads: `pthread_create` with a trampoline, `CRITICAL_SECTION` as a recursive
  `pthread_mutex_t`, events as mutex + condition variable, named mutexes as `flock` locks under
  `/tmp` (a second instance gets `ERROR_ALREADY_EXISTS` and the lock dies with the process);
- time: `CLOCK_MONOTONIC` for the tick counters, `CLOCK_REALTIME` for the FILETIME epoch of 1601;
- system facts: `statvfs` for disk space, `sysinfo` for memory — the values `conquer.cpp` and
  `stats.cpp` put on screen and into network packets;
- command line: a `CommandLineToArgvW` that follows the Win32 quoting rules, with `LocalFree`.

Some entries are documented stubs because the native build has no counterpart, and each warns
once on stderr when called: the GDI drawing entry points (`BitBlt`, `StretchBlt`,
`StretchDIBits`, `SetDIBitsToDevice`, `TextOutA` — the picture is owned by SDL/bgfx, not by a GDI
surface), Win32 window subclassing (events arrive through SDL), `SDL_RegisterApp` (Windows-only
in SDL3), and PE version resources (an ELF file has none).

### Build changes

- `CMakeLists.txt` no longer aborts on a non-MSVC compiler; a native configuration sets
  `OPENTS_NATIVE_BUILD` and prints a warning that it is an experiment. `enable_language(RC)` and
  the test tree are Windows-only, and resource scripts are filtered out of the source glob.
- `code/CMakeLists.txt` swaps the MSVC flag set for clang equivalents (`-fno-strict-aliasing`,
  `-ffp-contract=off`, `-fms-extensions`, `-fdeclspec`, `-D_stricmp=strcasecmp`, …), adds
  `code/compat` **before** the engine include path, builds `win32_compat.cpp`, and links
  `Threads`, `dl` and `m` instead of the twelve Win32 import libraries.
- `thirdparty/CMakeLists.txt` applies `CMAKE_MSVC_RUNTIME_LIBRARY` only under MSVC, and disables
  the ASTC encoder's 64-bit popcount path on a 32-bit target (`ASTCENC_POPCNT=0 ASTCENC_SSE=20`),
  where `_mm_popcnt_u64` does not exist.

## Status

Measured on Fedora 44, x86-64, clang 22, `-m32`:

- **508 of 508** translation units of the `OpenTS` target compile; `VQALib` (10) and
  `language` (1) build with them;
- the result links into `build/<dir>/bin/Game`, an **ELF 32-bit i386** executable of 17.3 MB
  whose dynamic dependencies are libc, libm, libstdc++, libX11, libGLX, libOpenGL and
  wayland-egl — no Wine, no emulator;
- the binary starts and runs the startup path: with a `-DATADIR` that does not exist it reaches
  the data-directory dialog.

**Unverified:** gameplay with real assets (Tiberian Sun 2.03), sound, the VQA movies and
multiplayer. Compiling and linking is all that has been measured.

## Why 32-bit first

The engine assumes ILP32: `code/vqalib/loader.cpp` asserts
`sizeof(VQASN2J) == 12`, a record whose fields are `short, long, short, long`, and saves and
network packets carry pointer identities at the pointer width. A 64-bit native build therefore
needs those formats decided explicitly, not just a compiler flag. The supported 64-bit Windows
build already faces the same question, and `BUILDING.md` documents that Win32 and x64 saves do
not read each other.

## Building it

The 32-bit target needs a 32-bit C++ runtime and 32-bit graphics/audio libraries. Fedora ships
the i686 runtime libraries but not their `-devel` links, so a directory of `.so` symlinks is
enough to link against them:

```bash
mkdir -p ~/sys32 && cd ~/sys32
for f in /usr/lib/lib*.so.*; do
    ln -sf "$f" "$(basename "$f" | sed -E 's/\.so\..*$//').so"
done
# libc.so and libm.so must be the GNU ld scripts from /lib, not links to libc.so.6,
# or the link stops on ___tls_get_addr and atexit.
for n in libc libm libdl libpthread librt; do
    [ -f "/lib/$n.so" ] && head -c 20 "/lib/$n.so" | grep -q "GNU ld script" && cp "/lib/$n.so" .
done
```

Then configure and build:

```bash
cmake -S . -B build/native32 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 \
  -DCMAKE_EXE_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_SHARED_LINKER_FLAGS="-m32 -L$HOME/sys32" \
  -DCMAKE_LIBRARY_PATH="$HOME/sys32" \
  -DSDL_X11_XSCRNSAVER=OFF
cmake --build build/native32 -j"$(nproc)"
```

The first configure downloads the pinned bgfx, bx and bimg revisions and takes a few minutes.
`SDL_X11_XSCRNSAVER=OFF` is only needed when the XScreenSaver development package is absent.

Run it against a Tiberian Sun 2.03 installation (the freeware release from 2010 works):

```bash
cd build/native32/bin && ./Game -DATADIR=/path/to/TiberianSun
```

For a headless run, point the game at a virtual display. Two environment details decide whether
it starts at all on this kind of distribution:

- A 32-bit process needs a **32-bit Vulkan ICD**. A session that exports
  `VK_ICD_FILENAMES` with the x86-64 JSON makes `vkCreateInstance` return
  `VK_ERROR_INCOMPATIBLE_DRIVER`; bgfx then falls back to OpenGL, where Mesa 26.2.6 crashes in its
  GLSL front end while the shader cache recompiles the overlay program. Setting
  `VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.i686.json` keeps the renderer on Vulkan.
- An X server writes its lock file into `$TMPDIR`. Where the user quota on `/tmp` is exhausted,
  point `TMPDIR` at a directory on disk before starting `Xvfb`.

A rendered map without a window is a good check that the whole path works:

```bash
./Game -DATADIR=/path/to/TiberianSun -CAPTUREMAP=fsgdi01.map -CAPTUREOUT=/tmp/map.png
```

The run exits with a PNG of the map drawn by the engine's own renderer.

## Debug aids

Two switches in the code exist for these measurements; neither changes anything unless it is
asked for.

### Frame rate readout

`OPENTS_FPS` in the environment draws `FPS n.n  n.n ms` at the top left of every frame, averaged
over a sliding half second.

```bash
OPENTS_FPS=1 ./Game -DATADIR=/path/to/TiberianSun
```

Any value other than an empty string or `0` switches it on. The counter counts presents that
reach the renderer, so it reads what the screen is actually being shown at: on an unpaced menu it
reports around a thousand a second, and the number to compare against a mission is the one in
play. It is drawn into the surface the upload is about to read, so it adds one small blit and
never asks for an upload of its own.

### Warps

`-WARP=` jumps straight to the state a report is about, instead of a session of menus and
briefings.

| Switch | Effect |
| --- | --- |
| `-WARP=MISSION:<map>` | Starts that scenario, no menu, no briefing and no startup movies |
| `-WARP=LOADSAVE:<file>` | Loads that saved game and plays it; the bare file name, as the save dialog gives it |
| `-WARP=LIST` | Lists the scenarios and saved games this install offers, then exits |
| `-WARP=AUDIT` | Reports the trigger chains and the build strip's tooltips once a scenario runs |

A warp that starts a game is used once: the front end is entered again when a match ends, and
re-applying it there would reload the save and look like the game had restarted itself. Such a
warp also skips the startup movies, so a debugging run lands in play rather than behind a logo.

```bash
./Game -DATADIR=/path/to/TiberianSun -WARP=MISSION:fsgdi01.map
./Game -DATADIR=/path/to/TiberianSun -WARP=LOADSAVE:SAVE6B8B4567.SAV
```

`-WARP=MISSION:` gives the engine's own debug path (`Debug_ForceScenario`, `Debug_ScenarioName`) a
name; `-WARP=LOADSAVE:` loads the save through `Load_Game` and then enters play, so the start-up
path does not load a scenario of its own. Both write what they did to the debug log.

### Scroll pace

`ScrollPace` under `[Options]` in `sun.ini` sets how many scroll steps a second the tactical map
is paced at, `20` to `300`, default `60`. Sixty is the original game's speed on a machine drawing
sixty frames a second; `120` moves the map twice as fast. `ScrollRate` still divides that speed
and `ScrollMultiplier` in `rules.ini` still lengthens every step.

## Finding faults without playing

Some faults need a person at the keyboard: pacing, feedback, whether a menu reads correctly. Others
can be reached and reproduced from a command line, and those are worth reaching that way first,
because a reproduction is what turns a report into a fix.

- **The debug log records state, not just events.** `~/.local/state/OpenTS/DEBUG_<date>.LOG` carries
  the scenario load, the radar state machine, the trigger chains and the renderer's choice of
  backend. A report of "the minimap does not work" was answered by logging `RadarMode`,
  `RadarState`, the activation frame and the queue depth once a second: the pane sat in a movie
  state with an empty queue, which no amount of playing would have shown more clearly.
- **`-WARP=AUDIT` reads the running game's own structures.** It printed the trigger chains and the
  build strip's tooltips, and reading the same tooltip twice showed the price changing between the
  two reads. A value that changes without input is a pointer read as a number, which narrowed the
  fault to argument order rather than to formatting.
- **A core dump names the line.** `coredumpctl` keeps the crash of a native build, and
  `gdb <binary> <core>` gives the frame and the faulting instruction. The null chain head that
  ended a mission was found that way, with the register showing the offset of the member being read.
- **Sanitizers find the class, not the instance.** A build with `-fsanitize=address,undefined` and
  `-fno-omit-frame-pointer` reports undefined behaviour at the point it happens, which is what makes
  it worth running once against a warp: the null chain head was undefined behaviour that only
  crashed because the optimizer was entitled to assume it could not happen.
- **The engine's own harnesses and replays.** `tests/` holds the engine's test programs and
  `code/replay` plus the `-DESYNCTEST=` switch exist for recorded games. Both are switched off in a
  native build today, and turning them on is the cheapest way to get coverage that does not depend
  on a person playing.

## Remaining work for other architectures

In rough order of cost, measured on the tree as it stands:

1. **bgfx and bx**: `bx` sets SSE4.2 as its minimum and uses SSE4.1 without a run-time check, so
   an ARM build needs that floor removed and bgfx rebuilt for GLES. `bgfxbackend.cpp` already
   offers OpenGL as a renderer, so the engine side is ready.
2. **x86 intrinsics in the engine**: the drawing and math paths use SSE (`__m128`, `_mm_*`).
   These need scalar or NEON equivalents.
3. **Exception handling**: `except.cpp` uses `__try`/`__except` on Windows and already has a
   non-Windows branch; `RaiseException` is routed through it, so the crash path on a native build
   is a signal handler, not SEH.
4. **Endianness**: little-endian targets come first; the memory accessors assume host byte order.
5. **ILP32 assumptions** (above), which also decide whether a 64-bit native build is possible
   before serialization is generalized.
