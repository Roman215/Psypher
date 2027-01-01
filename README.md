# Psypher

![Refined's title screen in Psypher, with Continue, New Game, Load, Classic Mode, Options and Exit](Docs/Title.jpg)

Psypher is a remaster of Vanillaware's *Odin Sphere Leifthrasir* (PlayStation 3 and 4, 2016), rebuilt in Unreal Engine 5: the
game's own art drawn at your screen's resolution, smooth at any refresh rate, and as wide as your screen. Both of the game's modes
are there, Refined and Classic.

You need [your own copy of the game](#supported-releases). Psypher doesn't include any game data.

**Status:** Both modes are complete, from the title screen through all five stories to the endings, and the way they play has been
checked against the original game's code. It isn't 1.0 yet because few people have played it. I'm playing through Refined mode
myself and have finished the first book; automated tests have played the rest. I've only played the beginning of Classic mode. I fix
problems as people report them: see [Reporting a problem](#reporting-a-problem).

Join the [Discord server](https://discord.gg/R33dND9Wxs) for news and help.

Psypher is not affiliated with or endorsed by Vanillaware, Atlus or NIS America. All game content and trademarks belong
to their respective owners.

- [What Psypher adds](#what-psypher-adds)
- [Getting started](#getting-started)
- [Supported releases](#supported-releases)
- [Android](#android)
- [Playing](#playing)
- [Saves](#saves)
- [Mods](#mods)
- [Reporting a problem](#reporting-a-problem)
- [Development](#development)

## What Psypher adds

Almost everything here can be changed or turned off in the options.

**Graphics**

- The game's art at your screen's resolution, kept crisp on screens sharper than 1080p.
- More of each stage on a screen wider than 16:9. Menus and story scenes stay as they are.
- Smooth motion on a screen faster than 60 Hz. The game plays at its original speed.

**Saves**

- Up to 100 save slots in each mode, a quick save, and an auto save each time you go on to another stage.
- Saves from your PlayStation 3 or 4, which you can carry on with.
- Backups of all your saves, and a way back to them.

**Playing**

- PlayStation, Xbox and Nintendo Switch controllers, keyboard and mouse buttons. You can remap all of them, and the game shows the
  buttons of whatever you're playing with.
- Fixes for many of the original game's bugs. You can pick which ones to use.
- *Balance* options, all at the original's values until you change them: up to four times the experience, max HP from food, money,
  restaurant coins, item drops and phozons, and up to 99 of the same item in one place in your bag.
- Each mode with its own gauges and music, or with the other's.
- Where the PlayStation 3 and 4 play differently, both ways as options, whichever one you own.
- The game's trophies, and 48 new ones for Classic mode. [RetroAchievements](#trophies-and-achievements) in Classic mode.

**Mods**

- Your own pictures, music, voices and texts in place of the game's, and an export of the game's own to start from.

## Getting started

1. Download the file for your system from the [releases page](https://github.com/Roman215/Psypher/releases): `Windows-x64`, `Linux-x64` or
   `macOS`. For phones and tablets, see [Android](#android).
2. Unzip it wherever you like.
3. Put your copy of the game in the `Games` folder. Subfolders work too, and there's nothing to unpack.
4. Run `Psypher.exe` on Windows or `PsypherSdl` on Linux. For a Mac, see [below](#macos).

If your games are in another folder, press **Choose folder** on the first screen. They're read from there without being copied. If Psypher
can't play what it finds, that screen tells you why.

### Windows

You need 64-bit Windows 10 or 11 and a graphics card with DirectX 12 or 11.

Some graphics drivers crash or leave the screen black with DirectX 12. Start Psypher again, and it switches to DirectX 11 by itself. You
can also choose either one under **Options → Language and Window → Graphics API**.

The `Windows-SDL` download is a second version of Psypher that doesn't use Unreal Engine. It's much smaller and plays the same game with the
same options, saves and mods. Use it only if the normal one doesn't run well on your computer. It needs a graphics card with Vulkan; start
it with `PsypherSdl.exe`. The Linux, macOS and Android versions are this one too.

### Linux

You need a 64-bit system from about 2020 or newer and a Vulkan driver. So far I've only run it inside Windows' own Linux, so please tell me
how it goes on your computer or Steam Deck.

### macOS

You need macOS 13.3 or later, on Apple silicon or Intel. I don't have a Mac, so please tell me how it runs on yours.

The app isn't notarized by Apple, so macOS blocks it the first time. Try to open `PsypherSdl`, then go to
**System Settings → Privacy & Security** and click **Open Anyway**. Keep the app beside the `Games` folder it came with.

### Updating

Psypher asks GitHub for the newest version when it starts, and tells you on the title screen when there is one. Nothing is downloaded by
itself: **Options → Updates** opens the download page, and can also turn the check off.

To update, close Psypher, unzip the new version into the same folder and replace the files. Your games, mods, saves and settings stay.

## Supported releases

One of these is enough. If you have more, the languages of all of them are in the options.

| Release | Languages | What to put in `Games` |
|---|---|---|
| PlayStation 3, Americas (the disc, `BLUS31601`, or PlayStation Network, `NPUB31840`) | English | The disc's image (`.iso`), decrypted, or the game's folder, with its `USRDIR` |
| PlayStation 4, Europe (`CUSA05262`) | English, French, German, Italian, Spanish | The game's package (`.pkg`) as dump tools make it, and its update's if you have it, or their folders |
| PlayStation 4, Americas (`CUSA05083`) | English | The same |
| PlayStation 4, Japan (`CUSA01290`) | Japanese | The same |
| PlayStation 4, Hong Kong (`CUSA03873`) | Chinese | The same. **Untested:** I don't have this copy, and 0.9.0 stopped with an error. If you have it, please tell me how 0.9.1 goes |

Psypher's own menus are in the same languages.

## Android

The Android version needs a 64-bit phone or tablet with Android 10 or later and Vulkan 1.1. It isn't on Google Play. Download the APK from the
[releases page](https://github.com/Roman215/Psypher/releases) and open it on your device. I've played it on a Galaxy S23 Ultra, where it keeps
60 frames a second.

**If Android won't install it:**

- Allow your browser or file manager to install apps when Android asks.
- On Samsung devices, turn off Auto Blocker under Settings → Security and privacy.
- If Android blocks it because the developer isn't verified, follow
  [Android's instructions](https://developer.android.com/developer-verification/guides/faq). You may have to allow apps from unverified
  developers in Developer options and wait 24 hours, once.
- You can also install it from a computer with `adb install`.

**Adding your game:** copy its packages or disc image to your device (the Download folder will do), start Psypher and pick the files when it
asks. They're read where they are, so don't delete them.

**Controls** appear over the game when you touch the screen, and hide during cutscenes and while you use a controller. Under **Options →
Controls** you can change the D-pad to a stick and make the controls fainter or clearer. Android's Back button leaves a menu and pauses the game.

**Picture and battery:** the game is drawn at 1080 lines and 60 frames a second to spare the battery. You can change both under **Options →
Language and Window**.

**Files:** Android keeps the app's folder hidden, so the options copy files in and out. *Import Saved Games* and *Back Up to a File* are under
*Saved Games*, *Add a Mod* under *Mods*, and *Game Files* and *Save the Log* under *Language and Window*.

To update, install the new APK over the old one. Removing the app deletes your saves, so back them up to a file first.

## Playing

| | Controller (PlayStation / Xbox) | Keyboard |
|---|---|---|
| Move | Left stick or D-pad | WASD or arrow keys |
| Attack, hold to guard | Square / X | J |
| Jump | Cross / A | Space |
| Skill | Circle / B | K |
| Confirm | Cross / A | Enter or Space |
| Cancel | Circle / B | Backspace or K |
| Item ring | Triangle / Y | I |
| Evade, hold to absorb | R1 / RB | L or left Shift |
| Skill shortcuts | L1 / LB | Q |
| Map | Touch pad / View | Tab |
| Pause | Options / Menu | Escape |
| Quick save, quick load | | F5, F9 |
| Full screen or window | | Alt+Enter or F11 |

You can change all of this under **Options → Controls**. With a Japanese copy, Circle confirms and Cross cancels, as in the original; that can
be changed too.

Classic mode starts from the title screen and has its own saves. Psypher's options are under *Port Options* there. The game starts in the mode
you played last.

Once you've finished Gwendolyn's story, *Gwendolyn's Outfit* under *Enhancements* lets her fight in her dress in Refined mode. She plays exactly
as she does in her armor.

### Trophies and achievements

Trophies are kept beside your saves, and you'll find their list in the options. If you'd like them announced as the PlayStation 3 does it, put
Sony's system update (`PS3UPDAT.PUP`) or an emulator's `dev_flash` folder in `Games` as well. A PlayStation 3 disc's image already has the
update in it.

Classic mode can also unlock the PlayStation 2 game's achievements at [RetroAchievements](https://retroachievements.org/game/2666): sign in with
your account under *RetroAchievements* in its options. They count as casual unlocks, and most need Normal difficulty or higher.

## Saves

- **Save slots:** each mode has up to 100. The list grows as you fill it, and left and right go through it five at a time.
- **Auto saves:** the game saves each time you go on to another stage and keeps the last five in each mode, apart from your own slots.
  *Continue* on the title lists them with your quick save and the last game you saved yourself, the newest first.
- **Quick saves:** F5 makes one and F9 goes back to it, one for each mode. In a Refined battle, the battle begins again. In Classic, you go on
  from where you entered the place.
- **From a console:** put the save file in `Games`, `SAVE0.DAT` from a PlayStation 3 or `OS2SAVEFILE00.DAT` from a PlayStation 4, and choose
  **Options → Saved Games → Import Console Saves** on the title. Each game goes into an empty slot. An emulator's save works as it is; one
  copied from a console is encrypted and has to be decrypted first.
- **Backups:** the same page backs up all your saves and goes back to a backup.

Your saves, options and logs are here:

| System | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\Romasters\Psypher\Saved` |
| Linux | `~/.local/share/Romasters/Psypher` |
| macOS | `~/Library/Application Support/Romasters/Psypher` |

To keep all of it beside the game instead, on a USB drive for instance, close Psypher and make a folder named `Portable` next to `Games`. The
next time it starts, Psypher copies your saves and options there and uses that copy from then on.

If you play through [RecompLauncher](https://recomplauncher.com), all of it is in `recompdata` in the folder it installed Psypher to. It
starts there without saves: to carry on with the ones you have, copy your `SaveGames` folder into `recompdata\Saved` on Windows or
`recompdata` on Linux.

## Mods

A mod is a folder or a `.zip` file with your own pictures, music, voices or texts. Put it in the `Mods` folder and switch it on under
**Options → Mods** on the title. The same page writes the game's own files out for you to start from. Nothing of the game itself is changed.

[The modding guide](Docs/Modding.md) has the rest.

## Reporting a problem

Open an [issue](https://github.com/Roman215/Psypher/issues) or tell me on [Discord](https://discord.gg/R33dND9Wxs), and describe what you were
doing. A save from just before the problem helps a lot: it's the newest file in the `SaveGames` folder, next to `Logs`.

- **On Windows:** attach the newest file in `%LOCALAPPDATA%\Romasters\Psypher\Saved\Logs`. If the game crashed, zip the newest folder in `Crashes`
  beside it and attach that too.
- **In the SDL version, on Linux and on a Mac:** attach `Psypher-SDL.log` from the `Logs` folder. The run before it is in
  `Psypher-SDL-Before.log`.
- **On Android:** use **Options → Language and Window → Save the Log** and attach the file.

If you have a `Portable` folder, look for the logs in there, and in `recompdata` if you play through RecompLauncher.

## Development

The core (`Source/PsypherCore`) has no Unreal dependencies, so you can build and run its tests separately. You'll need
CMake 3.25+ and a C++20 compiler:

```sh
cd Tests
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

Tests that need the game look for it in `Games/`, then in the folder `PSYPHER_TEST_GAMES` names, and report a skip if a release is
missing. One test looks for the PS4 release's unpacked folders in that second folder alone, and a few for a PlayStation 3's `dev_flash` folder in
`PSYPHER_TEST_PS3_SYSTEM` and the folder of its system update in `PSYPHER_TEST_PS3_UPDATE`. Run them through CTest, which gives each test its own process.
The preset `windows-addresses` builds the same tests to stop at the first wrong memory access; it takes several times as long.

The game itself is the Unreal project `Psypher.uproject` (Unreal Engine 5.8). Its editor module has a headless tool
that draws a stage's frames into pictures:

```sh
UnrealEditor-Cmd Psypher.uproject -run=CaptureStage -Stage=Stage/Valentine/Area54_18.osb -Out=frames -Frames=360 -ToX=3000 -AllowCommandletRendering -RenderOffscreen -unattended
```

What depends on Unreal has automation tests of its own:

```sh
UnrealEditor-Cmd Psypher.uproject -ExecCmds="Automation RunTests Psypher;Quit" -RenderOffscreen -unattended
```

To build a package you can play without the editor (Windows, with Unreal Engine's source build named by `UE_ROOT` in the
environment or a `local.env` file):

```sh
python Scripts/package.py Shipping
```

It builds the last commit into `out/builds/Shipping/Windows`, links your `Games` folder into it, then starts it once without a
window to check that it finds the game. With `--archive` it also writes a zip to `out/releases`, without your games. The launcher's
engine works for a Development package: `python Scripts/package.py --installed-engine`.

The SDL version is a CMake project of its own in `Source/PsypherSdl`, on the same core. It needs CMake and the
[Vulkan SDK](https://vulkan.lunarg.com) (named by `VULKAN_SDK`), whose tools compile its shaders, and downloads SDL itself:

```sh
cd Source/PsypherSdl
cmake --preset windows
cmake --build --preset windows
```

On Linux the preset is `linux`, for Clang, Ninja and the libraries
[SDL asks for](https://wiki.libsdl.org/SDL3/README-linux).

`python Scripts/package_sdl.py` builds its Windows package from the last commit into `out/builds/Sdl/Windows` and lets it play for a few
seconds, unseen, to check it. With `--platform Linux` it builds the Linux package in WSL, against Valve's Steam Runtime (`WSL_DISTRO`,
`STEAM_RUNTIME_SDK` and `VULKAN_SDK_LINUX` in `local.env`; `Source/PsypherSdl/Linux/steam-runtime.sh` fetches the Steam Runtime).
`python Scripts/package_android.py` builds the Android app into `out/builds/Sdl/Android` with the Android SDK, its NDK and a JDK (`ANDROID_HOME`,
`NDKROOT`, `ANDROID_JAVA_HOME`), signed with a key it makes for your own trials unless `ANDROID_KEYSTORE` names another; `--check` lets it play for a few seconds on a phone connected over USB.

`python Scripts/release.py 0.9.0` builds every platform's package of a commit that is on GitHub, names their files by the version in
`out/releases` and drafts the release there with its notes; with `--archives-only` it stops at the files.

The macOS app is built on GitHub by `.github/workflows/apple.yml`, when the branch `apple-build` is pushed or
by hand from the Actions tab. `PsypherSdlRender`, built beside the game, draws a stage's frames into pictures as the Unreal tool above does.

## License

Psypher's code is under the MIT License; see `LICENSE`. Third-party code keeps its own license, listed in
`ThirdPartyNotices.md`. This license applies only to Psypher, not to *Odin Sphere Leifthrasir* or its content and
trademarks.

## Support

If you'd like to help support Psypher or my future ports, you can do so through
[GitHub Sponsors](https://github.com/sponsors/Roman215) or [Ko-fi](https://ko-fi.com/roman215).
