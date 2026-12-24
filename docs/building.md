# Building ISS2000

Original project work: **djultra64**.

The current supported game build targets `iss2000-pal-en-de-rev0` (PAL English).
Dependency revisions and toolchain requirements are pinned in
[`config/dependencies.json`](../config/dependencies.json). Use the exact pinned
N64Recomp, N64ModernRuntime, RT64 and their dependencies; changing revisions can
invalidate the private source and renderer derivative receipts.

## Private prerequisites

Supply your own verified ROM. Original CPU and RSP translations, boot sources,
section analysis and metadata must be generated locally and stay under ignored
`.local/`. They are not included in this repository or a release archive. See
the [development journal](development-history.md),
[native input identity](research/native-build-inputs.md), and public `tools/`
modules for provenance and generation steps. This is a research build workflow;
a clean checkout alone does not contain the original game's build inputs.

The tested final Linux configuration uses Release, PAL metadata revision 04,
the direct runtime lookup mode, the production runtime and RT64 builds, and both
`ISS2000_ENABLE_INPUT_TESTING=OFF` and `ISS2000_ENABLE_RENDER_EVIDENCE=OFF`.
Version 0.8.0 was compiled but not tested in this configuration; see its
[release record](releases/0.8.0.md#verification).

The game CMake configuration requires explicit paths for:

- `ISS2000_GAME_GENERATED`: verified original PAL CPU source directory.
- `ISS2000_GENERATED`: original boot translations.
- `ISS2000_NATIVE_METADATA`: verified PAL metadata and native bindings.
- `ISS2000_AUDIO_GENERATED`: verified original RSP audio translation.
- `ISS2000_PAL_ROM`: private exact PAL ROM, used by build-time identity guards.
- `ISS2000_N64RECOMP_SOURCE`, `ISS2000_RUNTIME_SOURCE`, `ISS2000_RT64_SOURCE`:
  pinned dependency source checkouts.
- `ISS2000_RUNTIME_BUILD`, `ISS2000_RT64_BUILD`: matching dependency builds.

Configure with `ISS2000_BUILD_GAME=ON`,
`ISS2000_ROM_REVISION=iss2000-pal-en-de-rev0` and
`ISS2000_RUNTIME_LOOKUP_MODE=DIRECT`. CMake verifies original input receipts and
prepares authenticated private derivatives; it fails on stale inputs. Build the
configured tree with `cmake --build <build-directory>`.

These options are also available:

- `ISS2000_PAL_FULL_AUDIO_CROWD` (default `ON`) restores the crowd reaction sounds
  while High graphics stay on. `OFF` keeps only the Training music fix. See the
  [audio notes](research/pal-full-audio-in-high.md).
- `ISS2000_XORGPROTO_INCLUDE_DIR` and `ISS2000_DBUS_LIBRARY_HINT` (Linux) point to
  the Xorg protocol headers and the D-Bus library when they are outside the
  compiler's normal search paths.

## Version number

The version is set once, in the `project()` line of `CMakeLists.txt`. CMake generates
`iss2000_version.h` from it in the build directory, and the executable uses that for
`--version`, the log and the runtime. Pass the same number to the packager's
`--version` option; the packager does not read it from the build.

## Linux release build

The 0.8.0 Linux release is built on Ubuntu 22.04 with GCC 12, CMake 3.22, Ninja and
SDL2 2.32.10. That gives a glibc 2.35 floor. Building on a newer system usually
raises the floor, so check the required symbol versions before you distribute such
a build. The game is compiled with SSE4.1.

The Linux executable has the RPATH `$ORIGIN/lib:$ORIGIN/../lib`, so it finds bundled
libraries in both the portable folder and the AppImage layout. It is an RPATH rather
than a RUNPATH so that it also covers libraries that SDL opens itself.

## Checks and packaging

Run `python3 -m unittest discover -s tests -v`. Private integration checks also
accept `ISS2000_ROM` (historical US input), `ISS2000_PAL_ROM` and `ISS2000_GAME`
(the executable, with its matching library path). Without these, the relevant
tests explicitly skip. At least six test files don't match the 0.8.0 code yet; the
[release record](releases/0.8.0.md#verification) lists them.
Historical NTSC native diagnostics are separate from current PAL gameplay checks.

Validate the factual player-name table with
`python3 -m tools.generate_pal_real_names --check`. Public source and release
packages must exclude ROMs, extracted original assets, original generated game
source, saves and private captures. Use `python3 -m tools.package_portable --help`
for explicit executable, dependency and notice inputs, and see
[packaging](packaging.md) for the layouts. A package manifest records
hashes; packaging by itself does not establish runtime acceptance.

Windows uses the pinned Microsoft/LLVM toolchain and authentic redistribution
notices for the selected dependencies. Windows 0.7 compiled with clang-cl 20.1.8 and the Visual Studio 2022
x64 SDK toolchain. The factual roster generator explicitly reads UTF-8, and the
renderer avoids the Windows SDK `small` macro. The [0.7.1 release record](releases/0.7.1.md)
covers the last recorded Windows smoke test and its unresolved close behavior. The
[0.8.0 release record](releases/0.8.0.md) gives the Windows status of this version.
