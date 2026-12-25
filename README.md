# Polished Crystal Save Patcher

This project is a WebAssembly-based tool that patches Polished Crystal save files between the following versions:

| Save Version | Canonical Name |
|--------------|----------------|
| 7            | 3.0.0-beta     |
| 8            | 3.0.0          |
| 9            | 3.1.x          |
| 10           | 3.2.0–3.2.3    |
| 11           | 3.3.0          |

## Features

- Provides a user-friendly web interface for patching save files.
- Outputs detailed logs for troubleshooting.
- Migrates version 10 saves to Polished Crystal 3.3.0 (save version 11), including Arbok forms, Pokédex entries, Fly destinations, map references, and event state.

The [web patcher](https://fellowship-of-the-roms.github.io/polished-save-patcher/) and CLI default to save version 11 for Polished Crystal 3.3.0. Save upstairs in a Pokémon Center on your old ROM and back up the original file. Once you load the converted save in 3.3.0, go downstairs before interacting with anything.

**If you tested 3.3.0 early**, patch your original pre-3.3.0 save again to get the release fixes. Progress made after that save cannot be transferred. The patcher blocks repeat conversions of version 11 saves.

If a fossil disappeared at the Pewter Museum, check the conversion log. When upgrading to v11, the patcher can reopen a Helix Fossil or Dome Fossil pickup on Mt. Moon B2F or the Old Amber gift from the old man in Pewter City. You collect the item in the game. The save has no record of a failed revival, so [recovery has limits](docs/v3.3.0-save-audit.md#fossil-recovery).

See the [migration audit](docs/v3.3.0-save-audit.md) for field mappings and the [release review](docs/release-readiness.md) for tests, upstream changes and limitations. Use saves from released versions. Some development ROMs changed saved data without changing the version number.

## Architecture Overview

The patcher ships as a WebAssembly module compiled from the C++ sources in `src/`. The browser-hosted UI in `build/index.html` loads the compiled module, feeds it the uploaded save file, and streams progress back to JavaScript for display. Each patch lives in `src/patching` where it consumes helpers from `src/core` to read and modify binary structures.
The native CLI uses the same migrations.

The patcher embeds the per-version symbol databases as filtered, uncompressed blobs in the compiled binary (WASM/CLI). They are parsed at runtime, and the in-memory symbol map will use more memory than the embedded data.

### Data Flow
- User uploads a save file through the web UI.
- The JavaScript shim validates file size and forwards the bytes to the WebAssembly entry point.
- C++ parsing logic in `SaveBinary` maps the byte stream into versioned structures.
- Selected patch routines mutate the in-memory representation using utilities in `CommonPatchFunctions` and constants in `PatcherConstants.h`.
- The patched save is serialized back to bytes and returned to JavaScript for download alongside log output written through `Logging`.

## Usage

1. **Save your game near the stairs on the second floor of a Pokémon Center.**
2. **Back up your original save file somewhere safe.**
3. Open the [Polished Crystal Save Patcher](https://fellowship-of-the-roms.github.io/polished-save-patcher/).
4. Drop a `.sav` or `.srm` file onto the page, or click the upload area to choose a file.
5. Select a newer target version, then click **Patch Save**.
6. Once the patching is complete, a new save file will be downloaded automatically.
7. After loading your patched save for the first time, promptly exit the Pokémon Center before interacting with anything.

---

## Platform-Specific Setup & Usage Examples

### Windows (PowerShell)
1. Install the latest [emsdk](https://emscripten.org/docs/getting_started/downloads.html) and run `emsdk_env.ps1` to populate environment variables.
2. Confirm the toolchain: `emcc --version`.
3. Clone the repository and build:
   ```powershell
   git clone https://github.com/fellowship-of-the-roms/polished-save-patcher.git
   cd polished-save-patcher
   make release
   ```
4. Serve the build for local testing:
   ```powershell
   cd build
   python -m http.server
   ```
5. Open `http://localhost:8000` in a browser and load a save file as described above.

### macOS (zsh)
1. Install emsdk via Homebrew or the official installer, then `source path/to/emsdk_env.sh`.
2. Validate the compiler: `emcc --version`.
3. Build and run:
   ```zsh
   git clone https://github.com/fellowship-of-the-roms/polished-save-patcher.git
   cd polished-save-patcher
   make release
   python3 -m http.server --directory build
   ```
4. Visit `http://localhost:8000` and patch your save file.

### Linux (bash)
1. Install emsdk following the official docs and activate it with `source ./emsdk_env.sh`.
2. Ensure dependencies: `which emcc python3`.
3. Build and serve:
   ```bash
   git clone https://github.com/fellowship-of-the-roms/polished-save-patcher.git
   cd polished-save-patcher
   make
   python3 -m http.server --directory build
   ```
4. Navigate to `http://localhost:8000` in your preferred browser to apply patches.

## Building From Source

### Requirements for WASM version

- [Emscripten](https://emscripten.org/docs/getting_started/index.html) (Ensure you can run `emcc` in your environment.)
- [Python 3](https://www.python.org/) (for serving files locally if you want to test in a browser)

### Requirements for CLI version

- a C++-17 compiler and a C compiler (distro-provided gcc or clang should work)
- Python 3

You can either build natively on Linux/macOS or use Windows with Emscripten. If using Windows Subsystem for Linux (WSL), see the note below about serving files locally.

### Steps

1. **Clone the repository**:

   ```sh
   git clone https://github.com/fellowship-of-the-roms/polished-save-patcher.git
   cd polished-save-patcher
   ```

2. **Build**:

   ```sh
   # Normal build (unoptimized)
   make
   # OR for a release (optimized) build
   # make release
   ```
   CLI version:
   ```sh
   # Normal build (unoptimized)
   make CLI_VERSION=1
   # OR for a release (optimized) build
   # make release CLI_VERSION=1
   ```

   The web build serves `build/index.html`. For a native build, run `build/polished_save_patcher old.sav new.sav [target_version]` with separate input and output names. Specify `10` to target a released 3.2.x ROM. Omitting the target selects **11 for testing**.

3. **Serve the build locally**:

   ```sh
   python3 -m http.server --directory build
   ```
   Open [http://localhost:8000](http://localhost:8000). In WSL, if localhost forwarding is unavailable, use the WSL IP address on port 8000.

### Windows Users
* If you prefer a full Windows approach without WSL, you can:
   1. Install and activate Emscripten on Windows (using `emsdk`).
   2. Open a command prompt or PowerShell with Emscripten environment set (`emsdk_env.bat`).
   3. Run `make release` (or just `make`) from there.
   4. Serve the files (using `python3 -m http.server`) similarly from the `build` directory.

## Troubleshooting
- **`ReferenceError: FS` or missing WASM file**: Re-run `make` to regenerate `polished_save_patcher.js` and ensure the `build` directory is served.
- **Unsupported version** — Start from a battery save from version 7, 8, 9 or 10. Emulator save states are incompatible. The patcher rejects repeated migrations and downgrades. For an earlier v11 development build, repatch the original save.
- **Browser refuses to download output**: Check for pop-up blockers or try a different browser; the download is triggered via JavaScript `Blob`.
- **`emcc` not found**: Verify the Emscripten environment script was sourced (`emsdk_env` on Windows, `emsdk_env.sh` on Unix-based systems).

## Development and regression checks

Run these commands from the repository root with Python 3.10 or newer and a C++17 toolchain. The web build needs an active Emscripten environment. Its offline tests use Node.js 18 or newer for the built-in `Response` and `Blob` APIs.

```sh
make test
make release
node tests/test_web.mjs
```

For native Windows tests, run `mingw32-make test` in an MSYS2 UCRT64 shell with the UCRT64 builds of GCC, Make and Python. The same test runner finds the native executable on each platform and uses temporary copies of the inputs.

- `make test` builds the CLI, checks every case in [the fixture manifest](tests/verified_save_manifest.json) byte for byte and runs the Python regression suite. Use `make test-verified-saves` for just the fixture comparisons or `make test-v11` for the latest migration.
- The two v7 inputs in `tests/verified-saves` are original saves. The v8–v10 expected outputs include corrections to the historical migrations. The v11 tests use these families and synthetic boundary cases for both save copies, RTC trailers, options, maps, scenes, events, forms, facilities and invalid input.
- The Node suite exercises the built WebAssembly module, expected outputs, the site's target selection, file switching and download behavior. Run it after building the web version.
- Keep migration-specific policy in `src/patching` and shared record layouts and conversions in `include/core` and `src/core`. Register new steps in `src/main.cpp` and list their sources in the Makefile.

### Checking a ROM revision

Use a local Polished Crystal clone with the relevant history and tags. The first three scripts verify the audited revisions. The others help review changes since a release. These commands read the clone without switching its checkout.

```sh
rom=/path/to/polishedcrystal
python3 tools/audit_event_migrations.py "$rom"
python3 tools/audit_v11_tables.py "$rom"
python3 tools/audit_v11_scenes.py "$rom"
python3 tools/unused_events.py HEAD --repo "$rom"
python3 tools/map_events.py v3.2.3 HEAD list_diff --repo "$rom" \
    --rename EVENT_BEAT_FIREBREATHER_DICK EVENT_BEAT_FIREBREATHER_CYD
python3 tools/map_tuples.py v3.2.3 HEAD --changed --repo "$rom"
```

Review renames and reused names against the actual scripts. For example, Cyd inherits the original Firebreather Dick's beaten flag, while the new Dick starts unbeaten. See the [v3.3.0 audit](docs/v3.3.0-save-audit.md) for ROM table comparisons and coverage limits.

## Running From a Release
If you prefer to use a pre-built release instead of compiling from source:
   1. Download the build package from the [Releases](https://github.com/fellowship-of-the-roms/polished-save-patcher/releases) page.
   2. Extract it into a folder of your choice.
   3. Start a local server from inside that folder:
      ```sh
      python3 -m http.server
      ```
   4. Open [http://localhost:8000](http://localhost:8000) in your browser.
