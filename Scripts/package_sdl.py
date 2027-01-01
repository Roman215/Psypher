"""Builds a standalone package of the game's SDL version for Windows or Linux.

    python Scripts/package_sdl.py                         # for Windows: build and check it
    python Scripts/package_sdl.py --platform Linux        # for Linux
    python Scripts/package_sdl.py --revision my-branch    # another commit than HEAD
    python Scripts/package_sdl.py --check-only            # start the existing package and read its log
    python Scripts/package_sdl.py --archive               # also write the package as a zip archive for a release

As package.py does for the Unreal version, it exports a committed revision, into out/package/PsypherSdl, builds it there and
puts the result in out/builds/Sdl/<Platform>, the checkout's games hard-linked beside it. The build's full log is
out/builds/Sdl-<Platform>.log. Each new package is then run for some seconds, unseen and unheard, with saves of its own, and must
have begun a game, logged no error and left by itself.

With --archive, a package that built and ran is also written to out/releases as Psypher-<revision>-SDL-<Platform>.zip, without the
games, and its symbols beside it as ...-symbols.zip, which stays with whoever builds releases.

A Windows package needs CMAKE and VULKAN_SDK, from the environment or local.env. A Linux one is built and run in WSL_DISTRO, against
the Steam Runtime's SDK, so that it runs on the systems players have: Source/PsypherSdl/Linux/steam-runtime.sh fetches that, and
STEAM_RUNTIME_SDK names its folder there; VULKAN_SDK_LINUX names the Vulkan SDK's folder there. The version for macOS is built by
GitHub (.github/workflows/apple.yml).
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

import package
import recomplauncher

PROJECT = package.REPO / "out" / "package" / "PsypherSdl"
SOURCE = "Source/PsypherSdl"
PROJECT_PATHS = ["Source/PsypherCore", package.RCHEEVOS, SOURCE, "Shaders/Private", "Config/DefaultGame.ini", "Build/Windows/Application.ico", "ThirdParty/Catch2",
                 "LICENSE", "ThirdPartyNotices.md", "Scripts/README.txt", "Docs/Modding.md"]
NOTICES = "NOTICES.txt"


@dataclass(frozen=True)
class Platform:
    name: str
    built: Path
    program: str
    symbols: str

    @property
    def folder(self):
        return package.BUILDS / "Sdl" / self.name

    @property
    def log(self):
        return package.BUILDS / f"Sdl-{self.name}.log"

    @property
    def check_log(self):
        return package.BUILDS / f"Sdl-{self.name}-check.log"


WINDOWS = Platform("Windows", PROJECT / "out" / "sdl" / "windows" / "Release", "PsypherSdl.exe", "PsypherSdl.pdb")
LINUX = Platform("Linux", PROJECT / "out" / "sdl" / "linux-release", "PsypherSdl", "PsypherSdl.debug")
# The C library of the oldest systems a Linux package is meant for.
GLIBC = (2, 31)
# The game's window and sound where nobody attends: drawn and played, seen and heard by none.
UNATTENDED = {"SDL_VIDEODRIVER": "offscreen", "SDL_AUDIODRIVER": "dummy"}
CHECK_SECONDS = 25
# What the log must show, and what it must never show.
STARTED = ["Drawing through ", "Playing PlayStation", "Played for as long as it was to"]
FAILED = ["Error: ", "No release Psypher plays"]


def wsl_path(path):
    """A Windows path as WSL mounts it."""
    resolved = path.resolve()
    return "/mnt/" + resolved.drive[0].lower() + resolved.as_posix()[2:]


def in_wsl(*command, **settings):
    """A command run in the WSL distribution, settings in its environment."""
    return ["wsl", "-d", package.setting("WSL_DISTRO"), "--exec", "env", *(f"{name}={value}" for name, value in settings.items()), *command]


def build_commands(platform, scratch):
    if platform is WINDOWS:
        cmake = package.setting("CMAKE")
        return [[cmake, "--preset", "windows"], [cmake, "--build", "--preset", "windows", "--parallel"], [str(platform.built / "PsypherSdlTests.exe")]]
    script = scratch / "build.sh"
    script.write_text('. "$VULKAN_SDK_LINUX/setup-env.sh"\ncmake --preset linux-release\ncmake --build --preset linux-release\n'
                      f'cd "{wsl_path(platform.built)}"\n./PsypherSdlTests\nobjcopy --only-keep-debug {platform.program} {platform.symbols}\n',
                      encoding="utf-8", newline="\n")
    return [in_wsl("bash", "-e", wsl_path(script), STEAM_RUNTIME_SDK=package.setting("STEAM_RUNTIME_SDK"),
                   VULKAN_SDK_LINUX=package.setting("VULKAN_SDK_LINUX"))]


def build(platform, revision):
    """Compiles the export, runs its tests and replaces the previous package, only once all succeeded."""
    print(f"Building the SDL version for {platform.name} (log: {platform.log.relative_to(package.REPO)})")
    environment = {**os.environ, "VULKAN_SDK": package.setting("VULKAN_SDK")} if platform is WINDOWS else None
    with tempfile.TemporaryDirectory() as scratch, open(platform.log, "wb") as log:
        for command in build_commands(platform, Path(scratch)):
            status = subprocess.run(command, cwd=PROJECT / SOURCE, env=environment, stdout=log, stderr=subprocess.STDOUT,
                                    creationflags=package.CREATE_NO_WINDOW).returncode
            if status:
                print(f"FAILED with exit status {status}: {Path(command[0]).name}")
                return False
    folder = platform.folder
    folder.mkdir(parents=True, exist_ok=True)
    try:
        shutil.copyfile(platform.built / platform.program, folder / platform.program)
    except PermissionError:
        print(f"{folder.relative_to(package.REPO)} is in use (is the game running?): close the game and run this again")
        return False
    if platform is LINUX:
        subprocess.run(in_wsl("strip", wsl_path(folder / platform.program)), check=True, creationflags=package.CREATE_NO_WINDOW)
    package.add_documents(folder, PROJECT)
    shutil.copyfile(platform.built / NOTICES, folder / package.LICENSES / "SDL.txt")
    for name in [package.GAMES, "Mods"]:
        (folder / name).mkdir(exist_ok=True)
    package.link_games(folder)
    (folder / "Revision.txt").write_text(revision + "\n", encoding="utf-8")
    # On Windows it is the Unreal version that launchers install.
    if platform is LINUX:
        recomplauncher.write(folder, platform.name)
    print(f"Built: {(folder / platform.program).relative_to(package.REPO)}")
    return True


def newer_glibc(program):
    """The C library a Linux program asks for, where that is newer than GLIBC's."""
    symbols = subprocess.run(in_wsl("objdump", "-T", wsl_path(program)), capture_output=True, text=True, check=True,
                             creationflags=package.CREATE_NO_WINDOW).stdout
    asked = max(tuple(int(part) for part in version.split(".")) for version in re.findall(r"GLIBC_([0-9.]+)", symbols))
    return ".".join(str(part) for part in asked) if GLIBC < asked else None


def check(platform):
    """Runs the package for some seconds, its saves, settings and log in a folder of its own, then reads the log."""
    program = platform.folder / platform.program
    if not program.is_file():
        print(f"No package to check in {platform.folder.relative_to(package.REPO)}")
        return False
    if platform is LINUX and (asked := newer_glibc(program)):
        print(f"FAILED: the program needs glibc {asked}")
        return False
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        command, environment = [str(program), f"-Seconds={CHECK_SECONDS}", f"-Profile={profile}"], {**os.environ, **UNATTENDED}
        if platform is LINUX:
            command = in_wsl(wsl_path(program), command[1], f"-Profile={wsl_path(Path(profile))}", **UNATTENDED)
        try:
            status = subprocess.run(command, env=environment, timeout=package.START_SECONDS, creationflags=package.CREATE_NO_WINDOW).returncode
            ended = f"left with status {status}" if status else None
        except subprocess.TimeoutExpired:
            ended = "never left"
        logs = sorted(Path(profile).rglob("Logs/*.log"))
        text = logs[-1].read_text(encoding="utf-8", errors="replace") if logs else ""
    platform.check_log.write_text(text, encoding="utf-8")
    missing = [line for line in STARTED if line not in text]
    failures = [line for line in text.splitlines() if any(mark in line for mark in FAILED)]
    for line in failures[:10]:
        print("  " + line)
    if ended is None and not missing and not failures:
        print(f"Ran for {CHECK_SECONDS} s (log: {platform.check_log.relative_to(package.REPO)})")
        return True
    print(f"FAILED: {ended or 'it ran'}, its log lacks {missing} (log: {platform.check_log.relative_to(package.REPO)})")
    return False


def archive(platform):
    """Writes the package, the player's own folders left out, and its symbols as zip archives in RELEASES."""
    folder = platform.folder
    name = f"Psypher-{(folder / 'Revision.txt').read_text(encoding='utf-8').strip()}-SDL-{platform.name}"
    package.RELEASES.mkdir(parents=True, exist_ok=True)
    left_out = {own.casefold() for own in [package.GAMES, *package.PLAYERS]}
    files = sorted(path for path in folder.rglob("*") if path.is_file() and path.relative_to(folder).parts[0].casefold() not in left_out)
    release = package.RELEASES / f"{name}.zip"
    package.write_zip(release, folder, files, [package.GAMES, "Mods"], {folder / platform.program} if platform is LINUX else set())
    symbols = package.RELEASES / f"{name}-symbols.zip"
    package.write_zip(symbols, platform.built, [platform.built / platform.symbols])
    print(f"{release.relative_to(package.REPO)}: {release.stat().st_size / 2**20:.1f} MiB; symbols {symbols.stat().st_size / 2**20:.1f} MiB")


def main():
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description="Build a package of Psypher's SDL version.")
    parser.add_argument("--platform", default="Windows", choices=["Windows", "Linux"], help="the platform to package for (default: Windows)")
    parser.add_argument("--revision", default="HEAD", help="the commit to build (default: HEAD)")
    parser.add_argument("--check-only", action="store_true", help="check the existing package without building")
    parser.add_argument("--archive", action="store_true", help="write a package that ran as a zip archive in out/releases")
    args = parser.parse_args()
    platform = LINUX if args.platform == LINUX.name else WINDOWS
    if not args.check_only:
        revision = subprocess.run(["git", "-C", str(package.REPO), "rev-parse", "--short", args.revision], capture_output=True, text=True,
                                  check=True).stdout.strip()
        print(f"Exporting {revision} into {PROJECT.relative_to(package.REPO)}")
        package.export_revision(revision, PROJECT, PROJECT_PATHS)
        package.BUILDS.mkdir(parents=True, exist_ok=True)
        if not build(platform, revision):
            return 1
    if not check(platform):
        return 1
    if args.archive:
        archive(platform)
    return 0


if __name__ == "__main__":
    sys.exit(main())
