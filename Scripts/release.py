"""Builds a release of the game and drafts it on GitHub.

    python Scripts/release.py 0.9.0                         # every platform's package, their files, a draft release
    python Scripts/release.py 0.9.0 --archives-only         # the files alone, to look at before drafting
    python Scripts/release.py 0.9.0 --platforms Windows     # one platform
    python Scripts/release.py 0.9.0 --built                 # the draft, of the files that --archives-only left

The release is built from HEAD, which must be clean, already pushed to GitHub (the draft points at it) and carry the version in
Config/DefaultGame.ini's ProjectVersion. Each platform's package is built, run and archived by its own script; its files are then named
by the version in out/releases:

    Psypher-<version>-Windows-x64.zip   the Unreal version (package.py)
    Psypher-<version>-Windows-SDL.zip   the SDL version (package_sdl.py)
    Psypher-<version>-Linux-x64.zip     the SDL version
    Psypher-<version>-macOS.zip         the SDL version, for both kinds of Mac (GitHub's Macs: see below)
    Psypher-<version>-Android.apk       the SDL version, signed with the project's key (package_android.py)

Launchers that install releases from GitHub pick a player's file by its system and processor: the SDL version's for Windows goes without a
processor, so that they take the other. The symbols lie beside them as ...-symbols.zip and stay with whoever builds releases (they turn a
player's crash report into source lines). The notes go beside them as Psypher-<version>-notes.md.

The macOS app is built on GitHub from the same commit: start that with "gh workflow run apple.yml" once the commit is pushed, and run this
when it has finished.

Without --archives-only a draft release is made with the GitHub CLI (gh, logged in), the players' files attached and the notes as its text,
and the commit is tagged v<version> here. Nothing is published: the draft waits on the release page to be read, edited and published by
hand, which creates the tag on GitHub. GitHub attaches the tag's source code to the release by itself.
"""

import argparse
import json
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
RELEASES = REPO / "out" / "releases"
BUILDS = REPO / "out" / "builds"


@dataclass(frozen=True)
class Platform:
    """What builds a platform's package, the folder that holds it, and its archives as that script names them, by the commit."""
    script: tuple
    folder: Path
    archive: str
    kind: str = ".zip"


PLATFORMS = {
    "Windows-x64": Platform(("package.py", "Shipping"), BUILDS / "Shipping" / "Windows", "Psypher-{}-Windows"),
    "Windows-SDL": Platform(("package_sdl.py",), BUILDS / "Sdl" / "Windows", "Psypher-{}-SDL-Windows"),
    "Linux-x64": Platform(("package_sdl.py", "--platform", "Linux"), BUILDS / "Sdl" / "Linux", "Psypher-{}-SDL-Linux"),
    "Android": Platform(("package_android.py",), BUILDS / "Sdl" / "Android", "Psypher-{}-Android", ".apk"),
}
MACOS = "macOS"
# The workflow that builds the macOS app, what it uploads, and the app's file in that.
APPLE_WORKFLOW = "apple.yml"
APPLE_ARTIFACT = "psypher-sdl-macos"
MACOS_FILE = "Psypher-SDL-macOS.zip"
VERSION = re.compile(r"\d+\.\d+\.\d+")
PROJECT_VERSION = re.compile(r"^ProjectVersion=(.*)$", re.MULTILINE)

NOTES = """\
Psypher {version} is a remaster of Vanillaware's *Odin Sphere Leifthrasir* (PlayStation 3 and 4, 2016), rebuilt in Unreal Engine 5. Both
of the game's modes are there, Refined and Classic. You need your own copy of the game. No game data is included.

## New in {version}

- **Classic mode no longer gets stuck after you press R2**, the button that sorts your bags. This happened with every copy of the game
  except the European PlayStation 4 one.
- With those copies, mixing and the signs over people's heads in Classic mode are drawn as they should be again.
- Classic mode's first lesson names the right button for attacking.
- Psypher looks harder for the letters in the Hong Kong copy, which stopped it with an error. I don't have that copy myself, so please tell
  me if it works now.
- If you start Psypher from RecompLauncher, it keeps your games, saves and settings in the launcher's folder and leaves updates to the
  launcher.

To update, close Psypher, unzip the new version into the same folder and replace the files. On Android, open the new APK. Your games, mods,
saves and settings stay.

## What Psypher adds

- The game's own art drawn at your screen's resolution, smooth at any refresh rate, and more of each stage on a wide screen.
- Up to 100 save slots in each mode, quick saves, and an auto save each time you go on to another stage.
- Saves from your PlayStation 3 or 4, which you can carry on with.
- Options for how much experience, money, max HP, phozons and item drops you get, from the original's to four times as much, and for how
  many of the same item share a place in your bag.
- Fixes for many of the original game's bugs. You can pick which ones to use.
- PlayStation, Xbox and Switch controllers, keyboard and mouse buttons, all of which you can remap.
- The game's trophies, 48 new ones for Classic mode, and RetroAchievements in Classic mode.
- Mods: your own pictures, music, voices and texts.

## Which copy works

One of these is enough:

- **PlayStation 3, Americas:** the disc's image (`.iso`, decrypted), or the game's folder.
- **PlayStation 4, Europe, Americas or Japan:** the game's package (`.pkg`) as dump tools make it, and its update's if you have it, or their
  folders.
- **PlayStation 4, Hong Kong:** the same, but nobody has tried Psypher with it yet.

## Playing

| Your system | Download |
|---|---|
| Windows 10 or 11 | `Psypher-{version}-Windows-x64.zip` |
| Linux, Steam Deck | `Psypher-{version}-Linux-x64.zip` |
| Mac with macOS 13.3 or later | `Psypher-{version}-macOS.zip` |
| Android 10 or later | `Psypher-{version}-Android.apk` |

If the Windows one doesn't run well on your computer, try `Psypher-{version}-Windows-SDL.zip`. It's a much smaller version of the same game
that doesn't use Unreal Engine.

1. Unzip it wherever you like.
2. Put your copy of the game in the `Games` folder, or press **Choose folder** when Psypher starts.
3. Run `Psypher.exe`, or `PsypherSdl` in the other versions.

On a Mac, macOS blocks the app the first time: try to open it, then click **Open Anyway** under **System Settings → Privacy & Security**. On
Android, copy your game to the device, install the APK and pick the game's files when Psypher asks. The
[README](https://github.com/Roman215/Psypher#readme) covers controls, saves, mods and everything else.

## What to expect

Both modes are complete, from the title screen to their endings, and the way they play has been checked against the original game's code.
Still, few people have played Psypher so far, which is why this isn't 1.0 yet:

- **Refined mode:** I'm playing through it myself on Windows. I've finished the first book and started the second, and I've fixed what I
  found on the way. The rest has been played by automated tests.
- **Classic mode:** I've only played the beginning myself.
- **Android:** I've played it on a Galaxy S23 Ultra, where it keeps 60 frames a second.
- **Linux:** it has only run inside Windows' own Linux, not on a real Linux computer or a Steam Deck.
- **Mac:** I don't have one. It has only started on one of GitHub's Macs, without a game.

If something goes wrong, please open a
[bug report](https://github.com/Roman215/Psypher/issues/new?template=bug_report.md) or tell me on
[Discord](https://discord.gg/R33dND9Wxs). The README explains
[which files to attach](https://github.com/Roman215/Psypher#reporting-a-problem). If you've tried Psypher on Linux, a Steam Deck or a Mac, I'd
like to hear how it went, even if everything worked.

Psypher is not affiliated with or endorsed by Vanillaware, Atlus or NIS America.

## Support

If you'd like to help support Psypher or my future ports, you can do so through
[GitHub Sponsors](https://github.com/sponsors/Roman215) or [Ko-fi](https://ko-fi.com/roman215).
"""


def unwrapped(text):
    """Text with each paragraph, list item and table row on one line: GitHub shows a release's notes with every line break kept."""
    lines = []
    for line in text.splitlines():
        joins = lines and lines[-1].strip() and line.strip() and not line.startswith("#") and not lines[-1].startswith("#")
        if joins and not re.match(r"(\d+\.|[-*]) |\|", line):
            lines[-1] += " " + line.strip()
        else:
            lines.append(line)
    return "\n".join(lines) + "\n"


def git(*arguments):
    return subprocess.run(["git", "-C", str(REPO), *arguments], capture_output=True, text=True, check=True).stdout.strip()


def refuse(message):
    sys.exit(f"release: {message}")


def check_source(version):
    """Refuses unless HEAD is clean, carries the version and has no release tag yet."""
    if git("status", "--porcelain"):
        refuse("the working tree has changes: commit them first")
    ini = (REPO / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    found = PROJECT_VERSION.search(ini)
    if found is None or found.group(1).strip() != version:
        refuse(f"Config/DefaultGame.ini's ProjectVersion is {found.group(1).strip() if found else 'missing'}, not {version}")
    if subprocess.run(["git", "-C", str(REPO), "rev-parse", "-q", "--verify", f"refs/tags/v{version}"], capture_output=True).returncode == 0:
        refuse(f"v{version} is tagged already")


def check_pushed(commit):
    """Refuses unless gh is logged in and GitHub has the commit the draft will point at."""
    try:
        found = subprocess.run(["gh", "api", f"repos/{{owner}}/{{repo}}/commits/{commit}", "--silent"], cwd=REPO, capture_output=True, text=True)
    except FileNotFoundError:
        refuse("the GitHub CLI (gh) is not installed")
    if found.returncode != 0:
        refuse(f"GitHub does not have {commit[:7]} (push it first; is gh logged in?): {found.stderr.strip()}")


def build(name, commit):
    """The platform's package of commit built, run and archived by its script; the archives' paths."""
    if name == MACOS:
        return macos_app(commit)
    print(f"release: building the package for {name}")
    platform = PLATFORMS[name]
    status = subprocess.run([sys.executable, str(REPO / "Scripts" / platform.script[0]), *platform.script[1:], "--archive", "--revision", commit]).returncode
    if status != 0:
        refuse(f"the {name} package failed (exit status {status}): see {platform.script[0]}'s output above")
    revision = (platform.folder / "Revision.txt").read_text(encoding="utf-8").strip()
    if revision != git("rev-parse", "--short", commit):
        refuse(f"the {name} package is of {revision}, not of {commit[:7]}")
    stem = platform.archive.format(revision)
    return RELEASES / f"{stem}{platform.kind}", RELEASES / f"{stem}-symbols.zip"


def macos_app(commit):
    """The macOS app GitHub built from commit, fetched into RELEASES; its path, and one for the symbols it has none of."""
    runs = json.loads(subprocess.run(["gh", "run", "list", "--workflow", APPLE_WORKFLOW, "--commit", commit, "--status", "success",
                                      "--json", "databaseId"], cwd=REPO, capture_output=True, text=True, check=True).stdout)
    if not runs:
        refuse(f"GitHub has built no macOS app of {commit[:7]}: run it with \"gh workflow run {APPLE_WORKFLOW}\" and wait for its end")
    RELEASES.mkdir(parents=True, exist_ok=True)
    fetched = RELEASES / f"Psypher-{commit[:7]}-SDL-macOS.zip"
    with tempfile.TemporaryDirectory(dir=RELEASES) as folder:
        subprocess.run(["gh", "run", "download", str(runs[0]["databaseId"]), "--name", APPLE_ARTIFACT, "--dir", folder], cwd=REPO, check=True)
        (Path(folder) / MACOS_FILE).replace(fetched)
    return fetched, fetched.with_name(f"{fetched.stem}-symbols.zip")


def players_file(version, name):
    return RELEASES / f"Psypher-{version}-{name}{PLATFORMS[name].kind if name in PLATFORMS else '.zip'}"


def built_record(version):
    """Names the commit a version's files were built from, for a draft made of them later."""
    return RELEASES / f"Psypher-{version}-commit.txt"


def main():
    sys.stdout.reconfigure(line_buffering=True)
    every = [*PLATFORMS, MACOS]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", help="the release's version, as ProjectVersion has it (0.9.0)")
    parser.add_argument("--platforms", nargs="+", default=every, choices=every, metavar="PLATFORM", help=f"the platforms to release (default: {' '.join(every)})")
    parser.add_argument("--archives-only", action="store_true", help="write the players' files and the notes, but tag and draft nothing")
    parser.add_argument("--built", action="store_true", help="draft the files that are in out/releases, if they were built from HEAD")
    args = parser.parse_args()
    if not VERSION.fullmatch(args.version):
        parser.error(f"a version is three numbers, as 0.9.0: not {args.version}")
    if args.built and args.archives_only:
        parser.error("--built drafts what --archives-only built: one of them")

    check_source(args.version)
    commit = git("rev-parse", "HEAD")
    if not args.archives_only or MACOS in args.platforms:
        check_pushed(commit)

    record = built_record(args.version)
    built = record.read_text(encoding="utf-8").split() if record.is_file() else []
    # The first line is the commit, the rest the platforms whose files are there.
    done = built[1:] if built[:1] == [commit] else []
    players = []
    for name in args.platforms:
        named = players_file(args.version, name)
        if args.built and name in done and named.is_file():
            print(f"release: {named.relative_to(REPO)} is there")
        elif args.built and name != MACOS:
            refuse(f"{named.name} was not built from {commit[:7]}: leave --built out")
        else:
            archive, symbols = build(name, commit)
            archive.replace(named)
            if symbols.is_file():
                symbols.replace(RELEASES / f"Psypher-{args.version}-{name}-symbols.zip")
            done = [*(each for each in done if each != name), name]
            record.write_text("\n".join([commit, *done]) + "\n", encoding="utf-8")
            print(f"release: {named.relative_to(REPO)}")
        players.append(named)
    notes = RELEASES / f"Psypher-{args.version}-notes.md"
    notes.write_text(unwrapped(NOTES.format(version=args.version)), encoding="utf-8")
    print(f"release: {notes.relative_to(REPO)}")
    if args.archives_only:
        return 0

    drafted = subprocess.run(["gh", "release", "create", f"v{args.version}", *map(str, players), "--draft", "--target", commit,
                              "--title", f"Psypher {args.version}", "--notes-file", str(notes)], cwd=REPO)
    if drafted.returncode != 0:
        refuse(f"gh could not make the draft (exit status {drafted.returncode})")
    git("tag", f"v{args.version}", commit)
    print(f"release: drafted v{args.version}: read it on the release page, then publish it there")
    return 0


if __name__ == "__main__":
    sys.exit(main())
