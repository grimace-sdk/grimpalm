# grimpalm

A CMake toolchain for Palm OS programs. It builds ARM-native Palm OS 5 applications with clang and lld, and 68k applications for Palm OS 3.5 and 4 with clang and GNU ld, then `tools/mkarm.py` turns the linked ELF into a code image and `tools/mkprc.py` packages it as a `.prc`: behind a small 68k launcher for ARM, or as the application's own `code` resources for 68k.

## Targets

| Target | `GRIMPALM_ARCH` | `GRIMPALM_CPU` | `GRIMPALM_DEVICE` |
| --- | --- | --- | --- |
| Palm OS 5 on ARM: Tungsten T, T2, T3, T5, C, TX, Zire 72, Treo 600 and 650, LifeDrive | `arm` | `armv4t` (default), `armv5te` | `t3`, `tt`, `tt2`, `t5`, `tc`, `tx`, `zire72`, `treo600`, `treo650`, `lifedrive` |
| Palm OS 3.5 and 4 on 68k: m500, m505, m515 and others, see [68k](#68k) | `m68k` | `68000` | `m500`, `m505`, `m515` |

- `armv4t` code runs on every Palm OS 5 device, and is the default for all of them. `armv5te` (XScale and later: T3, TC, T5, TX, Zire 72, Treo 650, LifeDrive) lets clang use `ldrd` and `strd`, which need 8-byte alignment. The data and the stack are 8-byte aligned, but read-only data runs where Palm OS put the resource, which is only known to be 4-byte aligned, so an 8-byte aligned constant (a `double` or `int64_t` table) may fault there.
- `GRIMPALM_DEVICE` defines `GRIMPALM_DEVICE_<NAME>` (`GRIMPALM_DEVICE_T3`) for code that wants it. Nothing else depends on it yet.

## LLVM

Any LLVM with the ARM backend and lld: Homebrew's (`brew install llvm lld cmake`), Ubuntu's, or Grimace's llvm-builds. The target is plain `armv4t-none-eabi` or `armv5te-none-eabi`, so no patches are needed. Homebrew's LLVM 23 and llvm-builds' LLVM 24 both build the examples.

- The toolchain uses, in order: `GRIMPALM_LLVM_ROOT` (a CMake setting or environment variable), `llvm` in this folder (a link to an LLVM install), Homebrew's LLVM, then the `clang` on `PATH`.
- For `m68k`, `GRIMPALM_LLVM_ROOT` must be an LLVM built with `-DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=M68k` and the fixes in the `m68k-palm` branch of llvm-wince-arm (stores to globals at an offset, `clr` with PC-relative destinations, variable indexes into stack objects, and `-mcmodel` for m68k; and for speed, `mulu.w` for multiplies that fit, `addq` and `subq`, and copies into address registers without saving the condition codes). Linking and assembly use GNU binutils (`brew install m68k-elf-binutils`), since lld has no m68k support and LLVM's m68k assembler is missing common forms.
- C is compiled with `-fropi -frwpi` (below). Assembly isn't: an assertions-enabled clang asserts in its integrated assembler (`cc1as_main.cpp`, "Invalid PIC model") when given `-fropi` for a `.S` file, and the flags don't change hand-written assembly anyway.

## Usage

```cmake
cmake_minimum_required(VERSION 3.20)
project(myapp C)
include(Grimpalm)

grimpalm_add_executable(myapp main.c NAME "My App" CREATOR MyAp VERSION 1.0 ICON icon.png)
```

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=/path/to/grimpalm/cmake/toolchain.cmake -DGRIMPALM_DEVICE=t3
cmake --build build
```

This gives `build/myapp.prc`, with the linked `myapp.elf` and the code image `myapp.arm` beside it. Install the `.prc` with a HotSync, a beam, or a card.

The program's entry point is `PilotMain`, as in a 68k application:

```c
#include <PalmOS.h>

UInt32 PilotMain(UInt16 command, MemPtr commandParameters, UInt16 launchFlags) {
    if (command != sysAppLaunchCmdNormalLaunch) {
        return 0;
    }
    ...
}
```

### Functions

`grimpalm_add_executable(target [EXCLUDE_FROM_ALL] NAME name CREATOR code [TYPE type] [VERSION text] [DATABASE_NAME name] [OUTPUT file.prc] [ICON png] [SMALL_ICON png] [CHUNK_SIZE bytes] [STACK_SIZE bytes] [RESOURCES type id file ...] sources...)`

| Option | |
| --- | --- |
| `NAME` | the name the launcher shows (`tAIN`), and the database name unless `DATABASE_NAME` is given |
| `CREATOR` | the four character creator code. Register real ones with the creator ID database; all lower case ones are Palm's |
| `ICON`, `SMALL_ICON` | PNGs (8-bit, any colour type) for the launcher's icon and list icon. Each becomes a bitmap family: 1-bit and 16-bit at low density and 16-bit at double density, 32x22 and 64x44, 15x9 and 30x18. Without them the icon is a plain gradient |
| `CHUNK_SIZE` | the largest `ARMC` resource, 64000 bytes by default. HotSync won't install resources over 64 KB |
| `STACK_SIZE` | the stack Palm OS gives the application, 4096 bytes by default. On 68k it comes from the dynamic heap |
| `STARTUP_ALERTS` | show an alert at each step of starting up, to find where a launch fails |
| `RESET_LAUNCH` | also run `PilotMain` for `sysAppLaunchCmdSystemReset`, with `runtime/m68k/launcher_reset.s`. `PilotMain` must then check the launch code, as it runs at every reset without a form |
| `TYPE panl` | a preference panel. It gets `runtime/m68k/launcher_panel.s`, which runs `PilotMain` for a normal launch, `sysAppLaunchCmdPanelCalledFromApp` (how Preferences opens panels on Palm OS 5) and `sysAppLaunchCmdSystemReset` |
| `RESOURCES` | more resources, as type, ID and file triples |

### Settings

| Setting | |
| --- | --- |
| `GRIMPALM_ARCH` | `arm` |
| `GRIMPALM_CPU` | `armv4t` or `armv5te` |
| `GRIMPALM_DEVICE` | a device from the table above, or empty |
| `CMAKE_BUILD_TYPE` | `MinSizeRel` by default (`-Os`). `Release` gives `-O2`, `Debug` `-g` |

## Examples

`examples/fullscreen` closes the dynamic input area, hides the status bar where the Pen Input Manager can (version 1.1), and draws straight into the screen's 16-bit bitmap: a moving pattern, a cursor the 5-way navigator moves, a mark where the pen is, and a panel with the screen's size and format, the ROM and Pen Input Manager versions, the input area flags and extent, the input area and trigger states with the last `PINSetInputAreaState` and `PINSetInputTriggerState` results, and the last key. Select on the navigator opens or closes the input area. The red box at the top right, or any application button, quits.

- Each frame is composed a row at a time in a row buffer, text included (a 3x5 font, doubled), and copied to the screen, so every pixel is written once per frame and nothing flickers. It makes no Window Manager drawing calls once running.
- Palm OS 5 has two input area APIs. PalmSource's Pen Input Manager (`palm/pins.h`, feature `'pins'`) is on Palm OS Garnet devices. The Tungsten T3 (Palm OS 5.2.1) has none of it, only palmOne's: `PinLib` and `StatusBarMgrLib`, shared libraries with features `'pinM'` and `'sBar'` (`palm/palmone.h`, from palmOne's "Palm Extended API v1.0" guide). The example uses PalmSource's where it's present and palmOne's otherwise, and the panel shows which (`PINS`, `PALMONE` or `NONE`).
- palmOne's devices keep the input area open, with its button disabled, for any application without a `'Smrt'` 1000 resource holding 1 ("AIA aware"), whatever it calls. `tools/mkprc.py` adds one, unless `LEGACY_INPUT_AREA` (`--legacy-input-area`) is given. palmOne's input area states are `aiaInputArea*` in `palm/palmone.h`, as their values clash with PalmSource's, and their status bar functions are `StatLib*`, as `StatHide` and `StatShow` are PalmSource's names too.
- While the pen writes in an open input area, `SysHandleEvent` tracks the Graffiti stroke itself and the event loop doesn't run until the pen lifts.
- The input trigger is left enabled. Disabling it while the input area is closed opens it again and stops the user closing it ("Applications and the Dynamic Input Area", `PINSetInputTriggerState`). The form's policy and size constraints are set before it's drawn, the trigger is enabled again on every `winEnterEvent`, as version 1.0 needs, and the display extent is checked every frame, as version 1.0 only sends a notification when the input area changes, not `winDisplayChangedEvent`.

`make examples` builds it four times: `fullscreen.prc`, whose code runs in place with no relocations; `chunked.prc`, the same program split into 4 KB chunks with a table of string pointers, which goes through the feature memory and `DmWrite` paths a large program like Dots needs; and `probe.prc`, which shows an alert at each step of starting up (`STARTUP_ALERTS` in `grimpalm_add_executable`, `--startup-alerts` in `tools/mkarm.py`) and before each system call the example makes as it opens. If a launch fails, the last "Step" alert names where. `memory.prc` tries each way of getting a 100 KB block (`FtrPtrNew`, `MemChunkNew` with the allow-large flag, `MemPtrNew`) and `BmpCreate` for a 320x480 16-bit bitmap, runs a two-instruction function from each block, and shows the results and the free dynamic heap in alerts. `MemChunkNew` comes before `MemPtrNew`, as it's the one the runtime relies on.

`smartonly.prc` has the `'Smrt'` resource but makes no input area calls, to try the input area button by hand. Try `fullscreen.prc` first.

## How it runs

Palm OS 5 runs 68k applications under PACE, and an application reaches ARM code through `PceNativeCall`. A grimpalm `.prc` has:

| Resource | |
| --- | --- |
| `code` 1 | `runtime/m68k/launcher.s`: 264 bytes of 68k. It calls `SysAppStartup`, and for a normal launch checks for Palm OS 5 and an ARM processor, locks `ARMC` 1 and calls it with `PceNativeCall`, passing the `SysAppInfoType`. Other launch codes return 0 without running the ARM code; `launcher_reset.s` (272 bytes) is the same but also runs it for `sysAppLaunchCmdSystemReset`, and `launcher_panel.s` (280 bytes) for that and `sysAppLaunchCmdPanelCalledFromApp`. On an older device it shows `Talt` 1000 and returns `sysErrRomIncompatible` |
| `code` 0, `data` 0 | what `SysAppStartup` expects for a 68k application with 24 bytes of unused globals, as CodeWarrior writes them |
| `ARMC` 1 to n | the code image, in chunks |
| `pref` 0, `tAIN` 1000, `tver` 1000, `tAIB` 1000 and 1001, `Talt` 1000 and 1001 | the usual application resources and the launcher's two alerts |

The code image is the ELF's code and read-only data, linked at 0, then its initialised data, then a relocation table. It starts with a branch over a 64-byte header (`include/grimpalm/image.h`).

- Code is compiled `-fropi -frwpi`: code and read-only data are addressed relative to the PC, so the code runs where Palm OS put the resource, and writable data relative to `r9`, so it can be anywhere. `runtime/loader.c` allocates the data and bss in the dynamic heap, copies the initialised data in, applies the relocations and points `r9` at it.
- Palm OS keeps its own value in `r9`, so every call into the system goes through `__grimpalm_call_68k` in `runtime/arm/start.S`, which puts the system's back for the call.
- Relocations are pointers in initialised data: to data, code or read-only data. They're applied to the copy in the heap at every launch.
- Pointers in read-only data (`const char *const names[]`) live with the code, which can't be patched in the resource: `DmWrite` is documented for databases open for writing, and Palm OS opens the application read-only. So code with such pointers, or code over one chunk (the chunks aren't contiguous), is copied into feature memory (`FtrPtrNew`, the storage heap) with `DmWrite`, relocated on the way, run from there and freed on exit. Code with neither runs in place.
- Palm OS documents feature memory chunks as at most 64 KB, but on the Tungsten T3 `FtrPtrNew` gives more. When `FtrPtrNew` refuses the image, the loader copies it into the dynamic heap instead (`MemChunkNew` with the allow-large flag), relocates it there directly, and reads 64 KB or more of other memory through the data cache, so the copy reaches memory before it runs. `tools/mkarm.py` warns when an image is over 64 KB. `grimpalm_code_location()` says where the code ended up: in place, feature memory or the heap. The loader and startup code are linked first and `tools/mkarm.py` refuses a chunk size that doesn't hold them, so they always run from `ARMC` 1.
- Memory: `malloc` uses `MemPtrNew` up to 65000 bytes and `MemChunkNew` with the allow-large flag above that, owned by the application (its owner ID comes from the `SysAppInfoType` the launcher passes). `PilotMain` returning frees whatever is left.
- PACE refuses traps the reference lists as for system use only, with the alert "Sys 0505 (0, n)", where `0505` is `sysErrNotAllowed` and `n` is the trap number less `0xA000`. The runtime calls none of them except `MemChunkNew` (large allocations only, which PalmOSGlue's `MemGluePtrNew` also relies on) and `MemChunkFree` (what `MemPtrFree` is).

## API

`#include <PalmOS.h>` declares the Palm OS API the runtime wraps, with Palm's names and native (little-endian) types and structures. Each function marshals its arguments onto a big-endian 68k stack frame and calls the trap through PACE, then converts what comes back.

| Header | Declares |
| --- | --- |
| `palm/system.h` | `FtrGet`, `FtrSet`, `FtrUnregister`, `FtrPtrNew`, `FtrPtrFree`, `SysTicksPerSecond`, `SysRandom`, `SysTaskDelay`, launch codes and flags, processor and ROM version features |
| `palm/memory.h` | `MemPtrNew`, `MemChunkNew`, `MemPtrFree`, `MemPtrSize`, `MemPtrResize`, `MemPtrOwner`, `MemHandle*`, `MemMove`, `MemSet`, `MemHeapFreeBytes` |
| `palm/data.h` | `DmGetResource`, `DmGet1Resource`, `DmReleaseResource`, `DmWrite`, `DmSet` |
| `palm/time.h` | `TimGetTicks`, `TimGetSeconds`, `TimSecondsToDateTime` |
| `palm/event.h` | `EvtGetEvent`, `EvtAddEventToQueue`, `SysHandleEvent`, `EvtGetPen`, `EvtGetPenNative`, `EvtResetAutoOffTimer`, `KeyCurrentState`, `KeySetMask`, the event types, virtual characters, 5-way navigator bits and key bits |
| `palm/window.h` | `WinGetDisplayWindow`, `WinGetBitmap`, `WinGetBounds`, `WinSetBounds`, `WinGetDisplayExtent`, `WinScreenMode`, `WinScreenLock`, `WinScreenGetAttribute`, `WinSetCoordinateSystem`, `WinSetConstraintsSize`, `WinDrawChars` and others |
| `palm/bitmap.h` | `BmpGetBits`, `BmpGetDimensions`, `BmpGetBitDepth`, `BmpGetDensity`, `BmpGetVersion` |
| `palm/form.h` | `FrmNewForm`, `FrmSetActiveForm`, `FrmGetWindowHandle`, `FrmDrawForm`, `FrmCloseAllForms`, `FrmAlert`, `FrmSetDIAPolicyAttr` |
| `palm/pins.h` | the Pen Input Manager, for the dynamic input area: `PINSetInputAreaState`, `PINSetInputTriggerState`, `StatHide`, `StatShow` and their constants |
| `palm/preferences.h` | `PrefGetAppPreferences`, `PrefSetAppPreferences` |
| `palm/sound.h` | `SndStreamCreate` and the stream functions, `SndPlaySystemSound`. An ARM-native stream callback (`armNative` true) is called through a trampoline that sets the program's `r9` |
| `grimpalm/screen.h` | the full-screen setup the examples and Dots use: the input area through PalmSource's or palmOne's API, the status bar, the screen bitmap, and following changes in the display extent |
| `grimpalm/call.h` | `grimpalm_trap`, `grimpalm_selector_trap` and the big-endian helpers, to call a trap the headers don't wrap |

- `EventType` is converted a 16-bit word at a time, so the header fields and `data.keyDown` read as usual. A 32-bit field in `data` reads with `EvtGetPointer(event, index)`, and an event passed back to `SysHandleEvent` or `EvtAddEventToQueue` converts back exactly.
- Traps that dispatch on a selector in `D2` (the high-density and Pen Input Manager functions) are called through a 20-byte 68k function the runtime writes into its data, as PACE can only pass arguments on the stack.
- One-byte arguments (`Boolean`, `UInt8`, and enums such as `WinScreenModeOperation`) take two bytes on the 68k stack with the value in the first, as CodeWarrior pushes them. That's checked against 68k applications' calls to `WinScreenMode` and `WinScreenGetAttribute`.

The headers are written from PalmSource's public documentation: the Palm OS Programmer's API Reference and Companion for Palm OS 5, "Palm OS 5 ARM Programming", "Applications and the Dynamic Input Area", and palmOne's 5-way navigator guide, in [ardiri/dev-palmos](https://github.com/ardiri/dev-palmos). Trap and selector numbers and constants are facts taken from the Palm OS 5 SDK (68K) R3's headers. No SDK header, sample or library is copied.

## Runtime

`grimpalm::runtime` is always linked, and a program only gets the parts it calls.

| Part | Gives |
| --- | --- |
| `runtime/arm/start.S` or `runtime/m68k/start.S`, `runtime/loader.c`, `runtime/startup.c` | the entry point, the loader, constructors (`.init_array`), `PilotMain`, `atexit` handlers and destructors |
| `runtime/palm` | the API above |
| `runtime/libc` | `memcpy`, `memmove`, `memset` (a word at a time where they can), `memcmp`, `memchr`, the `str*` functions in `string.h`, `malloc`, `calloc`, `realloc`, `free`, `atexit`, `abs`, `labs`, `rand`, `srand`, `qsort` (insertion sort) |
| `runtime/compiler-rt` | LLVM's builtins, `e5e7bbf3`: soft float, 64-bit and 32-bit division, the ARM EABI helpers. Apache 2.0 with LLVM exceptions, `runtime/compiler-rt/LICENSE.TXT`. `m68k/mulsi3.S` is the 68000's 32-bit multiply |

`stdint.h`, `stddef.h`, `stdbool.h` and the other freestanding headers are clang's.

## Tools

| Tool | |
| --- | --- |
| `tools/mkarm.py` | ARM or m68k ELF to code image. For ARM it accepts only position-independent relocations, plus absolute ones in data and read-only data, and names the symbol for anything else (so code built without `-fropi -frwpi`, or with `-fPIC`, fails here). For m68k it accepts absolute and PC-relative relocations, and checks that the loader has no absolute ones and reaches nothing past its end |
| `tools/armres.py` | checks a code image and lists its relocations |
| `tools/check68000.py` | disassembles each function in an m68k ELF as 68000 code and reports anything the 68000 can't run, such as the 68020's `mulu.l` |
| `tools/mkprc.py` | code image to `.prc`, with the launcher and `ARMC` resources for ARM, or `code` resources for m68k |
| `tools/prc.py` | `dump`, `extract` or `check` (parse and rewrite, byte for byte) a `.prc` or `.pdb` |
| `tools/bitmap.py` | PNG to a `Tbmp`/`tAIB` bitmap family. `prc.py dump` uses it to describe bitmaps |
| `tools/asm68k.py` | assembles `runtime/m68k/launcher.s` into `launcher.bin` `launcher_reset.s` into `launcher_reset.bin` and `launcher_panel.s` into `launcher_panel.bin`, which are checked in. It knows only the forms the launcher uses |

## Checks

`make check` runs `tests/test_tools.py`, checks the three launchers against their sources, builds the examples for `DEVICE` (`t3` by default) and runs them against `tests/fakepalm.py`. With `GRIMPALM_M68K_LLVM_ROOT` set, it also builds the examples for `M68K_DEVICE` (`m500` by default) and runs them as Palm OS 4.0.

`tests/fakepalm.py` runs a `.prc` under [Unicorn](https://www.unicorn-engine.org/) (`pip install unicorn`): the 68k launcher on a 68000 and the ARM code on an ARM926, sharing memory, with the traps they call answered by a fake Palm OS. It fails on any trap it doesn't know, a system-use-only trap (as PACE does, with the same "Sys 0505 (0, n)"), a call into the system without the system's `r9`, a write to the storage heap other than through `DmWrite`, a `DmWrite` into a resource, past the end of a chunk or not at a chunk's start, `FtrPtrNew` over 64 KB, `MemChunkNew` for another owner, an unbalanced stack or a chunk left allocated, and can save the framebuffer as a PNG (`--screenshot`). `--script` sends events from a file (`nil 100`, `down x y`, `move x y`, `up x y`, `key chr code modifiers`, `area open` or `area closed` as the slider would, `shot file.png`, `stop`), `--launches` runs it again keeping the preferences, `--input-area` picks the device's input area API and `--rom-version` the ROM version it reports. A 68k application runs entirely on the 68000, and `--check-alignment` fails on a word or long access at an odd address, which the 68000 faults on and Unicorn doesn't.

`tests/test_tools.py` checks:

- `.prc` writing, parsing and byte-for-byte rewriting, and bitmap families. `prc.py check` also round-trips real applications.
- `launcher.bin` against its source, both through `asm68k.py` and through binutils' m68k disassembler.
- A test program full of pointers in data and read-only data: its image, relocated by `armres.py` as the loader does, matches the same objects linked at other code and data addresses, byte for byte.
- The same program run by `fakepalm.py`: in place, gathered from several chunks, twice, and through the launcher, including the launcher's refusal on Palm OS 4 and its alert when loading fails.
- The same program for m68k, when an M68k clang is found (`GRIMPALM_M68K_LLVM_ROOT` or `~/Development/misc/llvm-m68k`): its big-endian image relocated and compared with links at other addresses, the loader's placement, a loader built without `-fpic` refused, and runs on a fake Palm OS 4.0 from one chunk and several, falling back to the heap, and failing to load.

No emulator runs Palm OS 5 ARM code: POSE, CloudpilotEmu and Mu are 68k, and Palm's Simulator runs PACE natives as Windows DLLs. A real device is the test.

On a Tungsten T3 (Palm OS 5.2.1):

- `fullscreen.prc` and `chunked.prc` launch, run and exit: the 68k launcher, `PceNativeCall`, the loader, code gathered and relocated in feature memory, drawing straight into the screen bitmap without flicker, pen and 5-way input.
- With the `'Smrt'` resource, `fullscreen.prc` closes the input area and hides the status bar through palmOne's `PinLib` and `StatusBarMgrLib`, called through the runtime's 68k function, and runs at 320x480. It follows the slider in and out, resizing as the screen does.
- `smartonly.prc` shows that the `'Smrt'` resource alone gives the status bar with a working input area button.
- Before the fixes: calling `MemPtrOwner` gave "Sys 0505 (0, 23)", and without `'Smrt'` the input area stayed open with its button disabled.

- `memory.prc`: `FtrPtrNew` allocates 100 KB, over the documented 64 KB, and code runs from it; `MemChunkNew` with the allow-large flag is allowed under PACE, and code runs from it too; `MemPtrNew` refuses 100 KB. The dynamic heap has about 11 MB free.
- Dots (129 KB of code in 3 chunks, about 1 MB of drawing buffers from `MemChunkNew`, a `BmpCreate` frame) runs and is responsive, and its sound stream plays through the ARM-native callback and the stub that sets `r9`.

Not yet tried on hardware: PalmSource's Pen Input Manager path (Palm OS Garnet devices).

## 68k

`GRIMPALM_ARCH=m68k` builds 68k code for Palm OS 3.5 and 4: the m500 (16-level grey) and m505 (colour), 160x160 on a Dragonball VZ, and others. It uses the same image format, loader and runtime as ARM, in big-endian:

- C is compiled for the 68000 with `-mcmodel=medium -fno-pic`, so globals and functions are addressed absolutely and the loader relocates them. `-ffixed-a5` leaves the `A5` globals that `SysAppStartup` sets up alone, and `-fno-vectorize -fno-slp-vectorize` avoids vector code LLVM's m68k backend can't lower.
- `tools/mkarm.py` splits the code into segments of up to 64,000 bytes (`CHUNK_SIZE`), at function and object starts, never across a PC-relative reference or at the end of an object something points to the end of. Each segment is a `code` resource from `code` 1, followed by one resource with the data and the relocations, which must also fit 64,000 bytes. The segment table is in `code` 1, after the header.
- `runtime/m68k/start.S` is at the start of `code` 1: it calls `SysAppStartup`, and for a normal launch runs `runtime/loader.c` in place, built with `-fpic` so it uses only PC-relative addresses. The loader puts each segment in its own feature memory chunk (or all of them in the dynamic heap if feature memory is refused), relocates them through a 2 KB window with `DmWrite`, reading the relocations from their resource in place, and puts the data and bss in the dynamic heap. Other launch codes return 0. The start code calls `__grimpalm_main` through a relocated pointer after the runtime context, so it can be in any segment.
- `ld/m68k.ld` keeps the start code, the loader, its strings and `__mulsi3` together at the start of `code` 1.
- `grimpalm_screen` assumes low density and big-endian RGB565 before Palm OS 5, without the high-density calls.
- The 68000 has only 16 x 16 bit multiplies and no floating point, so `runtime/compiler-rt/m68k` replaces some of compiler-rt for it: `__mulsi3` (one `mulu.w` when both operands fit 16 bits), `__muldi3` and `memcpy` in assembly; `__mulsf3` and `__divsf3` in C around assembly kernels for the significands; and `__addsf3` in assembly for normal operands, falling back to compiler-rt's for zeros, subnormals, infinities and NaNs. `tests/test_tools.py` checks them against Python and the float ones against compiler-rt, bit for bit.
- `__grimpalm_call_68k` copies the arguments onto the stack and runs a three-instruction `trap #15` stub built on the stack, so every function in `runtime/palm` works unchanged. Pointers come back in `A0`, in Palm's convention and LLVM's.
- ARM only: preference panels, `RESET_LAUNCH`, and `runtime/palm/sound.c` (sound streams are Palm OS 5). The high-density and Pen Input Manager functions need a system that has them.

The `hello` example is the one that builds for m68k: text, a division and multiplication check, taps and a clock. A proof of concept with its own simpler loader ran on an m500 (Palm OS 4.0). The grimpalm build has run under `fakepalm.py` but not yet on hardware.
