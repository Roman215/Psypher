PSYPHER
A remaster of Odin Sphere Leifthrasir. You need your own copy of the game.


BEFORE YOU START

Put your copy of the game in the Games folder beside Psypher.exe. Folders within it work too. If your games are somewhere
else, start Psypher and press Choose folder on its first screen.

  - PlayStation 3, Americas (the disc, BLUS31601, or PlayStation Network, NPUB31840): the disc's image (.iso),
    decrypted, or the game's folder, with its USRDIR.
  - PlayStation 4, Europe (CUSA05262): the game's package (.pkg) as dump tools make it, and its update's if you
    have it, or their folders unpacked. Images and packages are read as they are.
  - PlayStation 4, Americas (CUSA05083): the same.
  - PlayStation 4, Japan (CUSA01290): the same. The game and Psypher's own menus are then in Japanese.
  - PlayStation 4, Hong Kong (CUSA03873): the same, in Chinese. Untried: nobody has run Psypher with a copy of it
    yet. If you have one, please tell how it goes.

One alone is enough. If you have more, the languages of all of them are in the options. If Psypher doesn't find your copy, its first screen tells you what is there and why it
can't play it; it keeps looking, so you can add files while it runs.

If you'd like trophies announced the way the PlayStation 3 does it, put Sony's system update (PS3UPDAT.PUP) or an
emulator's dev_flash folder in Games as well. A disc's image already has the update in it.


SAVES FROM A CONSOLE

You can go on with games you saved on a PlayStation 3 or 4, in either mode.

  1. Put the console's save file anywhere in the Games folder: SAVE0.DAT from a PlayStation 3, OS2SAVEFILE00.DAT from a
     PlayStation 4.
  2. On the title, open the options, then Saved Games, and choose Import Console Saves. It says how
     many games it found and asks before it adds them.

Each game goes into an empty place; none of yours is overwritten, and the console's file is only read. An emulator's
save can be used as it is. One copied from a console is encrypted, and has to be decrypted by a save tool first.

The same page backs up all your saves, and goes back to a backup; what you have then is backed up first. To take your
saves to another computer, copy a backup's folder into the Backups folder there (see GOOD TO KNOW).


MODS

A mod is a folder or a zip file with pictures, music, voices or texts that take the place of the game's. Put it in the
Mods folder beside Psypher.exe. Mods, on the title under Options, switches each on and off. The same page writes
the game's own pictures, sounds and texts into an Exports folder, for making mods of your own; Modding.md tells how.


CONTROLS

PlayStation, Xbox and Nintendo Switch controllers are recognized when you plug them in, and the game shows the buttons
of whatever you're playing with. These are the usual ones.

                              Controller (PlayStation / Xbox)     Keyboard
  Move                        left stick or directional pad       WASD or arrow keys
  Attack, hold to guard       Square / X                          J
  Jump                        Cross / A                           Space
  Skill                       Circle / B                          K
  Confirm                     Cross / A                           Enter or Space
  Cancel                      Circle / B                          Backspace or K
  Item ring                   Triangle / Y                        I
  Evade, hold to absorb       R1 / RB                             L or left Shift
  Skill shortcuts             L1 / LB                             Q
  Map                         touch pad / View                    Tab
  Pause                       Options / Menu                      Escape
  Map at a glance             right stick                         T, G, F, H

Which button confirms is read from your copy of the game: the bottom one in the American and European ones, the right
one in the Japanese. Enter and Backspace do the same with all of them. You can turn it around in the options, under
Controls, which is also where you change the keyboard's keys and swap a controller's buttons. Mouse buttons work as keys
too. The game's own choice of layouts is under Button Configuration.

L1 + R1 + touch pad + Options together (LB + RB + View + Menu) go back to the title at any time. Nothing is asked and
nothing is saved.

F5 makes a quick save, F9 goes back to it (Fn+F5 and Fn+F9 on most laptops and Macs). Refined and Classic have one each, and your save
slots aren't touched.

  - Refined: you go on right where you stood. If you saved during a battle, that battle begins again.
  - Classic: you go on from where you entered the place you're in.
  - It works wherever the pause menu would open. During the story's scenes, on the world map in Refined, in the lessons and in the final
    battles the game tells you that you can't quick save there.
  - F9 works at any time, on the title too. It doesn't ask first, so whatever you did since your last save is gone.

If you give one of the two keys to a button of the game under Controls, it does that instead.

Alt+Enter or F11 switches between full screen and a window. Language and Window in the options has the rest: the monitor,
the window's size, V-Sync, a frame limit, a frame counter, and whether the game pauses and is silent while you use
another program.


THE SDL VERSION

PsypherSdl is the same game without Unreal Engine, as a much smaller download. It has the same options and shares your
saves and mods with the normal version, so you can switch between the two. On Windows, use it only if Psypher.exe doesn't
run well on your computer. It needs a graphics card with Vulkan.

It's also the version for Linux: any 64-bit system from about 2020 or newer with a Vulkan driver, the Steam Deck too.

  - Start PsypherSdl. If your file manager won't run it, allow it to be executed in its properties.
  - Your saves are in ~/.local/share/Romasters/Psypher.

And for Android: version 10 or newer, on a 64-bit phone or tablet with Vulkan 1.1.

  - Copy your game's packages or disc image to it; the Download folder will do. Install the APK, start Psypher, and choose
    those files when it asks. It reads them where they lie, so leave them there.
  - Controls appear over the game when you touch the screen. The empty right side moves the map as the right stick does.
    A controller works too, and the controls go away while you use it. Android's Back button leaves a menu, and pauses the game.
  - There are no folders to put things in. In the options, Saved Games brings saves in and backs yours up to a file, Mods
    adds a mod, and Language and Window has Game Files and Save the Log. Under Controls, Touch Movement puts a stick in the
    D-pad's place, and Touch Controls sets how clearly they all show.
  - The game is drawn at 1080 lines and 60 frames a second there, to spare the battery. Language and Window changes both.
  - Your saves are in the app itself: removing Psypher removes them. Back them up to a file first.

And for the Mac: macOS 13.3 or later, Apple silicon and Intel.

  - The app isn't notarized by Apple, so macOS blocks it the first time. Try to open it, then go to System Settings,
    Privacy & Security, and choose Open Anyway.
  - Keep it beside the Games and Mods folders it came with. If it can't find your games there, it asks where they are.
  - Your saves are in the Library folder of your home folder, under Application Support/Romasters/Psypher.


GOOD TO KNOW

  - The options have seven pages of Psypher's own: Language and Window, Controls, Enhancements (the wide view, smooth
    motion, sharper artwork, the other mode's look and music, and the fixes), Balance, Saved Games, Mods and Updates.
    The last three are in the title's options only.
  - Each time it starts, Psypher asks GitHub whether a newer version is out. When there is one, the title tells you, and
    Updates in the options opens its download page in your browser. Nothing is downloaded by itself. The same page turns
    the check off.
  - Psypher draws with DirectX 12. With some graphics drivers that crashes or leaves the screen black: Graphics API under
    Language and Window changes it to DirectX 11. If a start never gets as far as a picture, the next one does that itself.
  - To update, close Psypher and unzip the new version over the old one. Your games, saves, mods and settings stay.
  - Classic mode starts from the title and has saves of its own. Its options have the same pages under Port Options.
  - Classic mode can unlock the PlayStation 2 game's achievements at retroachievements.org: sign in with your account
    under RetroAchievements in its options. They count as casual unlocks.
  - Your saves, options and trophies are in %LOCALAPPDATA%\Romasters\Psypher\Saved\SaveGames, backups in the Backups
    folder there. Earlier versions kept them in %LOCALAPPDATA%\Psypher; Psypher moves them the first time it starts. If
    you go back to an older version, move the Psypher folder back out of Romasters.
  - To have all of that beside the game instead, on a USB drive for instance, make a folder named Portable next to
    Psypher.exe. The saves and settings you have are copied into it the first time; the old ones stay where they are.
    Delete or rename the folder to go back to those.
  - If you play through RecompLauncher, all of that is in the recompdata folder where it installed Psypher, and the
    launcher looks after updates. To carry on with saves you already have, copy your SaveGames folder into Saved there.
  - If something goes wrong, the log of each run is in %LOCALAPPDATA%\Romasters\Psypher\Saved\Logs, or in
    Portable\Saved\Logs if you have that folder. It helps to send the newest with a report, and after a crash also the
    newest folder in Crashes beside it. Report problems at https://github.com/Roman215/Psypher/issues.

You need Windows 10 or 11 (64-bit) and a graphics card with DirectX 12 or DirectX 11; for the SDL version see above.

Psypher is not affiliated with or endorsed by Vanillaware, Atlus or NIS America. All game content and trademarks
belong to their respective owners. Its own license and those of the software in it are in the Licenses folder.
