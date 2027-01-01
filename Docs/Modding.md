# Making mods

A mod is a folder, or a `.zip` file, in the `Mods` folder next to the `Games` folder. It holds files that take the place of
the game's: pictures, music, voices, sounds, texts, or any file whole. Nothing of the game is changed. You need no other tool
than those you edit pictures, sounds and texts with.

- [Try one](#try-one)
- [Export what the game has](#export-what-the-game-has)
- [How a mod is laid out](#how-a-mod-is-laid-out)
- [Pictures](#pictures)
- [Music, voices and sounds](#music-voices-and-sounds)
- [Texts](#texts)
- [Whole files](#whole-files)
- [One release or one language only](#one-release-or-one-language-only)
- [Several mods](#several-mods)
- [When something doesn't show](#when-something-doesnt-show)

## Try one

1. On the title, choose *Options*, then *Mods*, the last item. Opening the page makes the `Mods` folder.
2. Choose *Export Pictures* and wait until it says *Done*.
3. Find `Exports/PS4/GUI/HD_title.ftx/0.png` (with the PlayStation 3's release: `Exports/PS3/...`) and paint something on it.
4. Save it as `Mods/My first mod/GUI/HD_title.ftx/0.png`.
5. Open the *Mods* page again. *My first mod* is listed and on. Leave the options: the title comes back with your picture.

## Export what the game has

The *Mods* page writes the game's own files into the `Exports` folder, laid out just as a mod is. Copy what you want to change
into your mod and leave the rest out.

| Item | What it writes |
|---|---|
| Export Pictures | Every picture of both modes, as PNG |
| Export Music | The music of both modes, as WAV with its loop |
| Export Voices and Sounds | Both languages' voices and all effects, as WAV |
| Export Texts | Every message of both modes, in each language your copy has |
| Export All Files | The game's files as they are, for tools of your own; in the folder `Exports/Files` |

You can play on while it writes, and choose the item again to stop. Files that are in the folder already are left as they
are, so an export that was stopped goes on where it was. All of it together takes some 30 GB.

Please share only what you made yourself. The exported files belong to the game's owners.

## How a mod is laid out

Two kinds of files, both under the game's own paths:

- **A part of a file** lies in a folder that is called like the game's file. `GUI/HD_title.ftx/0.png` is the first picture in the
  game's file `GUI/HD_title.ftx`. A part is known by the number its name begins with, so `12 Title.wav` and `12.wav` are the same.
- **A whole file** has the game's own name and format, and takes its place completely.

```
Mods/
  Autumn colors/
    GUI/HD_title.ftx/0.png
    Sound/bgm.acb/12 my own music.wav
    msgsheet/SystemMsg.fms/text.txt
```

Capital and small letters are the same to the game. In a zip file, the mod's own folder may be there or not.

## Pictures

Any PNG but an interlaced one, up to 16384 pixels a side. It may be larger than the game's: it's drawn at the same place and
size, and is just finer. Keep its shape, for its parts are cut out where the game's own are. The pictures of characters
and stages are sheets of many parts, some lying mirrored or turned.

Transparent edges are smoother if the color goes on under them.

## Music, voices and sounds

Uncompressed WAV files of 8, 16, 24 or 32 bits, or 32 bits of floating point. One channel or two; more are laid together. The
rate may be any; above 48000 it's brought down to that.

- Music that loops in the game loops in yours. If the file names a loop (a `smpl` chunk, which most sound editors write for
  loop points), that part plays again and again after the start; without one, the whole piece does.
- A line of speech lasts as long as your recording: the balloon waits for it.
- How loud a sound is comes from the game. Use the exported file as a measure.

`Sound/bgm.acb` has the music, `Sound/event.acb` and `Sound/event_us.acb` the voices of the story's scenes in Japanese and
English, `npc_re.acb` and `all_re.acb` Refined's voices and effects, `npc_or.acb` and `all_or.acb` Classic's.

## Texts

A text file has every message under its number:

```
[17]
Do you want to go back to the title?

[18]
Yes
```

Change what you like and leave the numbers. Messages you delete from the file stay as the game has them, so a mod only needs
those it changes. The file is UTF-8, which every editor writes. What looks like `@#(106)`, `$$(0)` or `##(START)` isn't text but a
sign for the game: a button, a color, another text. The letters are the game's own fonts', so only those it has can be shown.

A line of the game's text doesn't break by itself. Break it where the original does.

## Whole files

Everything else can be replaced as a whole file in the game's own format: the drawings' animations (`.mbs`), stages, tables,
scripts. Psypher has no editors for them, and doesn't check much of what it reads. If the game stops with an error,
switch the mod off.

## One release or one language only

The releases' files differ here and there. A folder `PS3`, `PS4` (the European one), `PS4 USA`, `PS4 Japan` or `PS4 Hong Kong` at a mod's
top holds what's meant for that release only; one called `English`, `French`, `German`, `Italian`, `Spanish`, `Japanese` or `Chinese` what's
meant for that language; and `PS4/French` both. They come
before what the mod has for all. Exports have the same folders: texts in other languages and pictures with words in them are
under their language.

```
Mods/
  Nicer menus/
    GUI/HD_Interface.ftx/0.png            for everyone
    PS4/German/GUI/HD_title.ftx/0.png     for the PlayStation 4's release in German
```

## Several mods

All that are switched on count. When two replace the same thing, the first by name has it, so put a number before the names
if the order matters: `1 Portraits`, `2 Everything else`.

## When something doesn't show

- Changes take effect when the title comes back: open the *Mods* page once more and leave the options, or start the game anew.
- The log tells what couldn't be read, each line beginning with *Mods*: `%LOCALAPPDATA%\Romasters\Psypher\Saved\Logs`.
