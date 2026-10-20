<p align="center">
  <img src="projects/NarutoSenki/Resources/logo.png" alt="Naruto Senki" height="200">
  <img src="Doc/images/naruto-senki-v2.png" alt="Naruto Senki V2" height="200">
</p>

# Naruto Senki - V2 (Unlocked)

A 2D side-scrolling Naruto battle game built on cocos2d-x 2.x with C++ and Lua.
This fork unlocks every game mode and feature on all platforms. Skill cooldowns
are unchanged.

## What's different in this fork

- **All game modes unlocked.** Boss (3 VS 1) and Deathmatch (3 VS 3) are now
  playable alongside 1 VS 1, 3 VS 3, 4 VS 4, HardCore, Clone and Random Deathmatch.
- **Pick your teammates.** In every mode with fixed teams (3 VS 3, 4 VS 4,
  HardCore, Boss, Deathmatch), after choosing your character you can choose
  your computer-controlled teammates. Clone, Random Deathmatch and 1 VS 1 still
  pick characters themselves.
- **All characters selectable.** All 36 characters are on the select screen.
  Transformations (Sage Naruto, Rikudo Naruto, Sage Jiraiya, Immortal Sasuke,
  Nagato) are reached by transforming during a match.
- **Bonus portraits unlocked.** The second portrait for Hinata, Sakura, Ino,
  Tsunade, Tenten, Konan and Karin no longer needs 100 wins.
- **Return button everywhere.** The character select screen has a back button on
  every platform, not just desktop.
- **New startup splash.** `coinleft.png` replaces the original studio logo.

## Building

All platforms share the same game code (`projects/NarutoSenki/Classes`), Lua
scripts (`projects/NarutoSenki/lua`) and assets (`projects/NarutoSenki/Resources`).

### Android

1. Open `projects/NarutoSenki/proj.android-studio` in Android Studio
   (the NDK must be installed).
2. Build with **Build › Make Project** (`Ctrl + F9`), or run on a device.

The build copies `lua/` and `Resources/` into the APK automatically. It targets
SDK 31 (minimum 21) for `armeabi-v7a` and `arm64-v8a`; change the ABIs in
`gradle.properties` (`PROP_APP_ABI`).

### Linux

Install the dependencies (Arch shown):

```bash
pacman -Syu freetype gcc glfw freealut pthread sqlite3 tolua++ gdb
```

Then from the repository root:

```bash
./build.sh            # debug build
./deploy.sh           # release build packaged into Build/NarutoSenki.tar.gz
```

### Windows

Open `cocos2d-win32.sln` in Visual Studio 2022, or run `build.bat`.

### macOS

Requires Xcode and Python 3. From the repository root:

1. Clone [LuaJIT](https://github.com/LuaJIT/LuaJIT) into
   `scripting/lua/luajit/LuaJIT`, then build it:
   ```bash
   cd scripting/lua/luajit && ./build_mac_luajit.sh && cd -
   ```
2. Patch the Xcode project:
   ```bash
   python3 tools/patch_mac_xcode.py
   ```
3. Open `projects/NarutoSenki/proj.mac/hello.xcodeproj`. Add
   `projects/NarutoSenki/Resources` and `projects/NarutoSenki/lua` to the app
   target as **folder references** (blue folders) so they're copied into the app.
4. Build:
   ```bash
   xcodebuild -project projects/NarutoSenki/proj.mac/hello.xcodeproj -scheme hello -configuration Debug
   ```

If Xcode reports missing `external/imgui` or `external/chipmunk` files, run
`python3 tools/strip_imgui_from_cocos2dx_mac_xcode.py` or
`python3 tools/strip_chipmunk_from_hello_mac_xcode.py` once.

### iOS

An Xcode project is included in `projects/NarutoSenki/proj.ios`, but it isn't
maintained and may need fixes to build.

## Customizing

| What | Where |
|---|---|
| Startup splash image | `Resources/coinleft.png`, loaded in `lua/ui/GameScene.lua` (scaled to fit 80% of the screen) |
| Title logo | `Resources/logo.png` |
| "Push start" button | `Resources/push_start.png` |
| Character roster layout | `lua/class/basic.lua` (`ns.CharactersLayout`) |
| Game modes and lock state | `Classes/UI/GameModeLayer.cpp` |
| Per-mode rules | `Classes/GameMode/Impl/*.hpp` |
| Pre-match loading screen | `Classes/LoadLayer.cpp` |

The game draws at a 570×320 design resolution, so size images to fit within it.

## Project structure

```
projects/NarutoSenki/
├── Classes/              C++ game code
│   ├── Core/             Characters (Shinobi), summons, towers, projectiles
│   ├── GameMode/         Game mode handlers
│   ├── UI/               Mode select screen and battle UI
│   └── ...
├── lua/                  Lua scripts (menus, select screen, framework)
├── Resources/            Images, audio, maps, fonts, config
├── proj.android-studio/  Android project
├── proj.ios/             iOS project (unmaintained)
├── proj.linux/           Linux makefile
├── proj.mac/             macOS Xcode project
└── proj.win32/           Windows Visual Studio project
```

The repository root also holds the cocos2d-x engine (`cocos2dx/`,
`CocosDenshion/`, `extensions/`, `scripting/`), third-party libraries
(`external/`) and build tools (`tools/`).

## Credits

Based on [NarutoSenki-V2](https://github.com/real-re/NarutoSenki-V2) by Re,
which is itself based on the original NarutoSenki source code. This is a
non-commercial fan project; Naruto belongs to Masashi Kishimoto, Shueisha and
their licensors.
