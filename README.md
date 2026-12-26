<!-- [Plugins] Changed start: the name of this fork. -->
<!-- [Plugins] Original: # Bunnymod XT -->
# BunnymodXT-Plugin
<!-- [Plugins] Changed end. -->

### VAC BAN WARNING: Do NOT connect to servers with this injected, or you might get VAC banned!

Bunnymod XT (BXT for short) is a cross-platform tool that provides speedrunning and TAS-related features for GoldSource games such as Half-Life and its modifications.

Used by hundreds if not thousands of speedrunners worldwide.

Bunnymod XT provides state-of-the-art speedrunning and TASing features and utilities, ranging from detailed HUDs to advanced autostrafing. It is a successor to the obsoleted hlspbunny and Bunnymod Pro.

<!-- [Plugins] Added start: this section. -->
## Plugins
This fork can load plugins from the `bxt_plugins` folder next to the Bunnymod XT library. See [plugins/README.md](plugins/README.md) for how to use and write them.

### Starting the game

This fork's DLL is `BunnymodXT-Plugin.dll`. The [injector](https://github.com/YaLTeR/BunnymodXT-Injector) looks for `BunnymodXT.dll` unless you tell it the name, so add `-dllname` right after `Injector.exe` in your shortcut or `.bat` file:

    Injector.exe -dllname BunnymodXT-Plugin.dll "C:\path\to\Half-Life\hl.exe" -game valve

Other tools, such as [bxt-rs](https://github.com/YaLTeR/bxt-rs) with its TAS editor, only work with a DLL called `BunnymodXT.dll`. The injector also doesn't load `bxt_rs.dll` together with `-dllname`. If you use them, rename the file to `BunnymodXT.dll`. Everything works the same with that name, and the injector doesn't need `-dllname` then.

On Linux the library is still called `libBunnymodXT.so`, because the launcher and bxt-rs look for that name.

### What's different from the original

In the code, `[Plugins] Added start` and `[Plugins] Added end` are around everything that was added, and `[Plugins] Changed start` and `[Plugins] Changed end` are around the changed lines, together with the original line.

Files with changed lines:

| File | Changed | Added |
| --- | --- | --- |
| `BunnymodXT/runtime_data.hpp` | `PluginStatus` at the end of the types of data in demos | The name, version and hash of a plugin in a demo |
| `CMakeLists.txt` | Links with Luau, and with `dl` on Linux | Builds Luau, the plugin system and its tests, and names the DLL `BunnymodXT-Plugin.dll` |
| `.github/workflows/main.yml` | The name of the DLL and its downloads | |
| `tests/tas/example-windows-launcher.bat`, `tests/tas/README.md` | The name of the DLL | |
| `README.md` | The title | The Plugins section |

Original files where code was only added:

| File | Added |
| --- | --- |
| `.gitmodules` | The Luau submodule |
| `BunnymodXT/hud_custom.cpp`, `BunnymodXT/hud_custom.hpp` | Tells plugins when the timer starts, stops and resets, and lets them draw text and read the player's info |
| `BunnymodXT/modules/ClientDLL.cpp` | Runs plugins every frame, and when drawing the HUD and the world |
| `BunnymodXT/modules/HwDLL.cpp`, `BunnymodXT/modules/HwDLL.hpp` | The plugin commands, turning plugins on at the start and unloading them at the end, telling them when a map loads, recording them in demos, and giving them the engine's variables |
| `BunnymodXT/modules/ServerDLL.cpp`, `BunnymodXT/modules/ServerDLL.hpp` | Tells plugins when the player is stuck |
| `BunnymodXT/stdafx.hpp` | Lets native plugins use every hook that is made with the `HOOK_DECL` and `HOOK_DEF` macros |
| `BunnymodXT/runtime_data.cpp` | Writes plugins to demos and reads them |

New files and folders:

| Path | What it is |
| --- | --- |
| `BunnymodXT/plugins/` | The plugin system |
| `plugins/` | The included plugins, and how to use and write plugins |
| `tests/plugins/` | Tests for the plugin system |
| `luau/` | [Luau](https://github.com/luau-lang/luau), the language for script plugins, as a submodule without changes |
<!-- [Plugins] Added end. -->

## Why?

Despite the "mod" in Bunnymod XT, this is not a mod in the usual sense. Most Half-Life modifications work by modifying the Half-Life SDK and distributing the resulting DLLs. This includes the deprecated Bunnymod Pro. The downside is that while you can "mod" Half-Life itself, you cannot "mod" another Half-Life mod. This is a serious limitation for speedrunners intending to speedrun Half-Life mods and expansions.

To rectify this, Bunnymod XT injects into the Half-Life process while leaving every file on the disk intact. This means all modifications are done on-the-fly in RAM. This also means Bunnymod XT supports a wider range of Half-Life engines, from WON to the latest Steam.

## Installation

### Windows

The instructions are described [here](https://github.com/YaLTeR/BunnymodXT/wiki).

### Linux

Use the [Bunnymod XT Launcher](https://github.com/YaLTeR/bxt-launcher).

## Documentation

[On the Wiki pages](https://github.com/YaLTeR/BunnymodXT/wiki).

### Environment variables

- **BXT_SCRIPT** - if set to a filename of a hltas script, loads the non-shared RNG from that script on load.
- **BXT_LOGFILE** - if set, logs all Bunnymod XT messages into a file with that filename.
- **SPTLIB_DEBUG** - if set to 1, logs all dlopen, dlclose and dlsym calls.
- **BXT_DISABLE_DEBUG_CONSOLE** - if set, disables the Bunnymod XT debug console.
- **BXT_DISABLE_DISCORD_RPC** - if set, disables the Discord RPC module.
- **BXT_DISABLE_VSYNC** - if set, disables the V-Sync on initialization (Windows-only).

## Building

### Windows

Building on Windows requires

- Visual Studio 2019 or 2022
- [Boost](http://www.boost.org/)
- [Rust](https://rustup.rs/)
  - The `i686-pc-windows-msvc` target must be installed. You can do that using `rustup target add i686-pc-windows-msvc`.

Run the following commands, replacing `path\to\boost\base\dir` with path to the Boost base directory:

    git clone https://github.com/YaLTeR/BunnymodXT --recurse-submodules
    cd BunnymodXT
    cmake -A Win32 -B build -DBOOST_ROOT=path\to\boost\base\dir -Wno-dev

Then compile the `ALL_BUILD` project from the generated VS solution in the `build` folder.

If you want to make a release build, you need to specify `-DCMAKE_BUILD_TYPE=Release` in the `cmake` command line arguments. This is needed because the Rust CMake module uses that variable to determine whether to build the crate in release or debug mode.

### Linux

#### GNOME Builder
1. Set up Flathub by following the [guide](https://flatpak.org/setup/) for your distribution.
1. Install [GNOME Builder](https://flathub.org/apps/details/org.gnome.Builder).
1. Open GNOME Builder.
1. Press the Clone Repository button, enter `https://github.com/YaLTeR/BunnymodXT.git` and press Clone Project. Wait until it finishes.

   The cloning window should close, and a new window with the BunnymodXT project should open.
1. If Builder prompts you to install missing SDKs, press Install and wait for the process to finish. It will take a while. You can monitor the progress by pressing the circle in the top-right.
1. Click on the bar at the top-center which says BunnymodXT, and click the Build button.
1. Once the build finishes, in the same bar menu click the Export Bundle button. The file manager will open in a path that looks like `gnome-builder/projects/BunnymodXT/flatpak/staging/x86_64-master`. Navigate up to the `BunnymodXT` folder, then down to `builds/rs.bxt.BunnymodXT.json-...` where you will find the built `libBunnymodXT.so`.
1. Now you can make some changes to the code and press Build, then grab `libBunnymodXT.so` from the same folder.

#### Manually

Building on Linux requires

- A recent GCC or Clang toolchain
- Boost
- Rust: either from your distribution's packages, or from [rustup](https://rustup.rs/).
  - The `i686-unknown-linux-gnu` target must be installed. You can do that using `rustup target add i686-unknown-linux-gnu`.

Many of these dependencies can be installed from a package manager.

    git clone https://github.com/YaLTeR/BunnymodXT --recurse-submodules
    cd BunnymodXT
    cmake -B build -Wno-dev
    make -C build

Note that `-DBOOST_ROOT` is not required as CMake should be able to find its location in your system. In case it couldn't, you need to specify it manually like the case on Windows.
