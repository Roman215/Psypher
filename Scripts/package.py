"""Builds standalone Windows packages of the game, one folder per configuration.

    python Scripts/package.py                         # Development
    python Scripts/package.py DebugGame Shipping      # several configurations
    python Scripts/package.py --revision my-branch    # another commit than HEAD
    python Scripts/package.py --check-only Shipping   # start an existing package and read its log
    python Scripts/package.py --installed-engine      # with the launcher's engine, when the source build is busy
    python Scripts/package.py --archive Shipping      # also write the package as a zip archive for a release
    python Scripts/package.py --cook Shipping         # cook even where the last cooked files would do

Each package is built from a committed revision, exported into out/package/Psypher: a project tree of its own, so its
build, cook and staging never lock the files of the editor or of another checkout. The result lands in
out/builds/<Configuration>/Windows with Psypher.exe at its top and the revision in Revision.txt, and the games in the
checkout's Games folder are hard-linked into a Games folder beside it. The full log of each build is
out/builds/<Configuration>.log.

Where the cook would only make again what it made for the last package, it is left out, and with it the build of the
editor it runs in: the new executable then joins the last package's cooked files. In any doubt the package is cooked, and
the script says why. out/builds/<Configuration>/Cooked.json holds what the last cook went by.

The check starts each package without a window or sound and reads its log: it must have found a release and begun it, and
logged no error. A package that is being played is left whole: the new one waits beside it.
The mods in the package before it, and what was exported there, are taken over.

A package holds no debug files: the executable names its symbols where the build left them, in
out/package/Psypher/Binaries. With --archive, each package that built and ran is also written to out/releases as
Psypher-<revision>-Windows.zip (other configurations than Shipping add their name), without the games or what running it
left in it (its Games and Mods folders empty, no Saved folders), and its symbols beside it as ...-symbols.zip, which stays with
whoever builds releases: it turns a player's crash report into source lines. The zips are Deflate,
which any unzip reads. Each package carries the player's README.txt, the guide to mods, a Licenses folder with
the license and the third-party notices, and what RecompLauncher is told of it (recomplauncher.py).

UE_ROOT names an Unreal Engine source build, from the environment or local.env; UE_INSTALLED_ROOT the launcher's
build, the fallback (it ships the bootstrap launcher prebuilt).
"""

import argparse
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile
from pathlib import Path

import recomplauncher

REPO = Path(__file__).resolve().parent.parent
# The project's code, but for the SDL version's, which package_sdl.py builds.
CODE_PATHS = ["Source/Psypher", "Source/PsypherCore", "Source/PsypherEditor", "Source/ThirdParty", "Source/Psypher.Target.cs", "Source/PsypherEditor.Target.cs"]
# The project's files a package is built from.
PROJECT_PATHS = ["Psypher.uproject", "Config", *CODE_PATHS, "Shaders", "Build/Windows/Application.ico", "LICENSE",
                 "ThirdPartyNotices.md", "Scripts/README.txt", "Docs/Modding.md"]
PROJECT = REPO / "out" / "package" / "Psypher"
BUILDS = REPO / "out" / "builds"
RELEASES = REPO / "out" / "releases"
CONFIGURATIONS = ["DebugGame", "Development", "Shipping"]
# Beside each configuration's package: what its cook went by, and the files it left.
COOKED = "Cooked.json"
CREATE_NO_WINDOW = 0x08000000
# The cook's editor would ask UnrealBuildTool which platforms' SDKs there are, and so wait for another project's whole
# build on the engine or be refused by it. The builds before the cook have already used the SDK it needs.
ENVIRONMENT = {**os.environ, "UE_SKIP_UBT_SDK_SETUP": "1"}
# Of PROJECT_PATHS, what no cook reads: documents, which every package takes anew.
UNCOOKED = ("LICENSE", "ThirdPartyNotices.md", "Scripts/README.txt", "Docs/Modding.md")
# The project's code. Of a change to it a cook can see the classes it declares, for which the engine's header tool vouches
# (cook_state), but for those of the editor's modules, which the game is built without; the shaders it declares and what
# its modules do when they start; and the lines that name content or set the engine up. A change anywhere in a file with
# such classes, shaders or modules counts.
CODE = re.compile(r"Source/\w+/.+\.(?:cpp|h|inl)")
COOKED_FILE = re.compile(r"SHADER|IMPLEMENT_\w*MODULE")
COOKED_EDITOR_FILE = re.compile(COOKED_FILE.pattern + r"|\.generated\.h")
COOKED_LINE = re.compile(r'"/\w+/|ConstructorHelpers|SHADER|IMPLEMENT_(?!\w*TEST)|\.generated\.h|WITH_EDITOR|IsRunning\w*Commandlet|'
                         r'GIs(?:Cooker|Editor)|Console(?:Variable|Manager)')
# What the header tool writes down of a class that no cook sees: its comments, and sums over them.
CLASS_NOTE = re.compile(r'\{ "(?:\w+\.)?(?:Comment|ToolTip)",|VERSION_INFO\(|static FRegisterCompiledInInfo|^\s*0x[0-9A-F]{8},$')
# The numbers a shader's declaration takes from the code around it: an array's size, a define, a permutation's range.
SHADER_NUMBERS = re.compile(r"SHADER_PARAMETER\w*ARRAY\(.*\[(.*)\]|(?:SetDefine|SHADER_PERMUTATION_\w+)\([^,\n]*,(.*)")
# The player's games beside the package, and what running it leaves in it: never in a release archive.
GAMES = "Games"
# What else of the player's lies beside the game: a new package takes it over.
PLAYERS = ["Mods", "Exports", "Portable"]
SAVED = ("Psypher/Saved", "Engine/Saved")
# The executable inside the package, and its debug files where the build leaves them.
BINARIES = "Psypher/Binaries/Win64"
SYMBOLS = (".pdb",)
# A release's zips: Deflate, which every unzip reads (Windows' own among them). Its highest level takes twice as long to
# save half a percent.
ZIP_LEVEL = 6
# The engine's own lists of what it put in a package, of no use to a player.
MANIFESTS = "Manifest_"
# How long a finished package's move into place waits for a file in it that another program (a virus scan of the fresh
# files) still holds open: Windows refuses to move a folder meanwhile.
MOVE_TRIES = 30
MOVE_WAIT_SECONDS = 2
CHECK_SECONDS = 25
# The check's seconds count from when the log shows the game has started, which takes many times longer while other builds
# keep the processor busy: only a package that has not started after this long has failed.
START_SECONDS = 300
# What a package carries of its third-party parts' terms, beside the game.
LICENSES = "Licenses"
# Microsoft's C++ runtime, beside the program: a computer without it could not start the game. The last is asked for by Unreal's starter alone.
RUNTIME = ["msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll", "msvcp140_2.dll"]
RCHEEVOS = "Source/ThirdParty/Rcheevos"

# What a package's log must show after its first seconds, and what it must never show.
STARTED = ["LogPsypher: Display: Playing "]
FAILED = ["No release Psypher plays is in", "LogPsypher: Error", "Fatal error", "LogWindows: Error"]


def setting(key):
    if os.environ.get(key):
        return os.environ[key]
    env_file = REPO / "local.env"
    if env_file.is_file():
        for line in env_file.read_text(encoding="utf-8").splitlines():
            name, _, value = line.partition("=")
            if name.strip() == key and not line.lstrip().startswith("#"):
                return value.strip()
    sys.exit(f"package: {key} is not set in the environment or local.env")


def export_revision(revision, project=PROJECT, paths=PROJECT_PATHS):
    """Writes the project's files at revision into its folder, touching only those whose bytes changed."""
    # An older revision may lack a path: git archive refuses one it does not have.
    present = [path for path in paths
               if subprocess.run(["git", "-C", str(REPO), "cat-file", "-e", f"{revision}:{path}"], capture_output=True).returncode == 0]
    archive = subprocess.run(["git", "-C", str(REPO), "archive", "--format=tar", revision, *present],
                             capture_output=True, check=True).stdout
    wanted = set()
    with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
        for member in tar.getmembers():
            if not member.isfile():
                continue
            target = project / member.name
            wanted.add(target)
            data = tar.extractfile(member).read()
            if not target.is_file() or target.read_bytes() != data:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
    for root in paths:
        base = project / root
        for path in [base] if base.is_file() else sorted(base.rglob("*"), reverse=True):
            if path.is_file() and path not in wanted:
                path.unlink()
            elif path.is_dir() and not any(path.iterdir()):
                path.rmdir()


def run_logged(commands, log_path, mode="w"):
    """Runs each command in turn into one log; the first that fails ends the run with its status."""
    with open(log_path, mode, encoding="utf-8", errors="replace", buffering=1) as log:
        for command in commands:
            log.write("> " + " ".join(command) + "\n")
            process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                       encoding="utf-8", errors="replace", env=ENVIRONMENT, creationflags=CREATE_NO_WINDOW)
            for line in process.stdout:
                log.write(line)
                if "BUILD SUCCESSFUL" in line or "ERROR:" in line or "Error:" in line:
                    print("  " + line.rstrip())
            status = process.wait()
            if status:
                return status
    return 0


def git(*arguments, checkout=REPO):
    """What git answers; None where it cannot."""
    answer = subprocess.run(["git", "--no-optional-locks", "-C", str(checkout), *arguments], capture_output=True, text=True,
                            encoding="utf-8", errors="replace")
    return answer.stdout if answer.returncode == 0 else None


def cook_state(configuration, revision, ue_root, commands):
    """What a cook of the project and the package around it go by: besides the project's files at revision, the engine, the
    way it is called, and what the build before the cook has written down, the project's classes and the files its
    executable needs. What cannot be told is None."""
    engine = [(Path(ue_root) / "Engine" / "Build" / "Build.version").read_text(encoding="utf-8")]
    if (Path(ue_root) / ".git").exists():
        engine += [git("rev-parse", "HEAD", checkout=ue_root), git("diff", "HEAD", checkout=ue_root)]
    modules = [path.name for path in (PROJECT / "Source").iterdir() if path.is_dir()]
    builds = PROJECT / "Intermediate" / "Build" / "Win64"
    classes = []
    for path in sorted(path for module in modules for path in builds.glob(f"*/Inc/{module}/UHT/*.gen.cpp")):
        if not path.relative_to(builds).parts[0].endswith("Editor"):
            lines = path.read_text(encoding="utf-8").splitlines()
            classes += [str(path.relative_to(builds)), *(line for line in lines if not CLASS_NOTE.search(line))]
    try:
        name = PROJECT.name if configuration == "Development" else f"{PROJECT.name}-Win64-{configuration}"
        receipt = json.loads((PROJECT / "Binaries" / "Win64" / f"{name}.target").read_text(encoding="utf-8"))
        needed = [json.dumps({key: value for key, value in receipt.items() if key != "Version"})]
    except (OSError, ValueError):
        needed = []
    digests = {name: hashlib.sha256("\n".join(parts).encode()).hexdigest() if parts and None not in parts else None
               for name, parts in (("engine", engine), ("classes", classes), ("needed files", needed))}
    return {"revision": revision, "paths": PROJECT_PATHS, "commands": commands, **digests}


def cooked_change(cooked, revision, packaged):
    """The first change between two revisions that a cook could see; None if there is none. A file that lies in the package
    as it does in the project is none: each package takes it anew."""
    changes = git("diff", "--name-status", "--no-renames", cooked, revision, "--", *PROJECT_PATHS)
    lines = git("diff", "--unified=0", "--no-renames", "--no-color", "--no-ext-diff", cooked, revision, "--", *CODE_PATHS)
    if changes is None or lines is None:
        return f"revision {cooked}, which git cannot compare"
    code = set()
    for line in changes.splitlines():
        status, path = line.split("\t", 1)
        if path.startswith(UNCOOKED):
            continue
        if CODE.fullmatch(path):
            code.add(path)
        elif status != "M" or f"{PROJECT.name}/{path}" not in packaged:
            return path
    if not code:
        return None
    texts = {path.relative_to(PROJECT).as_posix(): path.read_text(encoding="utf-8", errors="replace")
             for path in (PROJECT / "Source").rglob("*") if path.suffix in (".cpp", ".h", ".inl")}
    numbers = {name for text in texts.values() for found in SHADER_NUMBERS.findall(text)
               for name in re.findall(r"\b[A-Z]\w+", " ".join(found))}
    path, whole, inside = "", False, False
    for line in lines.split("\n"):
        if line.startswith("diff --git "):
            path = line.rpartition(" b/")[2]
            editor = path.split("/")[1].endswith("Editor")
            whole = (COOKED_EDITOR_FILE if editor else COOKED_FILE).search(texts.get(path, "")) is not None
            inside = False
        elif line.startswith("@@"):
            inside = path in code
        elif inside and line.startswith(("+", "-")):
            statement = line[1:].strip()
            comment = not statement or statement.startswith(("//", "/*", "*"))
            if COOKED_LINE.search(line) or (whole and not comment) or numbers.intersection(re.findall(r"\w+", line)):
                return f"{path} ({statement})"
    return None


def stamp(path):
    """A file's size and time; None where there is no such file."""
    if not path.is_file():
        return None
    status = path.stat()
    return [status.st_size, status.st_mtime_ns]


def reuse_cooked(configuration, state, staging):
    """Puts the package together in staging from the last cooked one's files and what the build has left in the project.
    Where it has to be cooked instead, says why."""
    package = BUILDS / configuration / "Windows"
    try:
        cooked = json.loads((package.parent / COOKED).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return "there is no record of the last cook"
    for name, value in state.items():
        if name != "revision" and (value is None or cooked.get(name) != value):
            return f"changed since the last cook: the {name}"
    change = cooked_change(cooked["revision"], state["revision"], cooked["files"])
    if change:
        return f"changed since the last cook: {change}"
    # What lies in the project as it does in the package is the build's, and new; the rest is the cook's.
    files = {name: PROJECT.parent / name for name in cooked["files"]}
    kept = {name for name, built in files.items() if not built.is_file()}
    for name in kept:
        if stamp(package / name) != cooked["files"][name]:
            return f"not as the last cook left it: {name}"
    try:
        for name, built in files.items():
            (staging / name).parent.mkdir(parents=True, exist_ok=True)
            if name in kept:
                os.link(package / name, staging / name)
            else:
                shutil.copy2(built, staging / name)
    except OSError as error:
        shutil.rmtree(staging, ignore_errors=True)
        return f"could not take over the last cooked files: {error}"
    print(f"{configuration}: nothing the cook reads has changed since {cooked['revision']}: using its cooked files")
    return None


def build(configuration, revision, ue_root, installed, cook):
    """Compiles, cooks and archives a configuration, replacing its previous package only once all succeeded."""
    engine = Path(ue_root) / "Engine"
    project = PROJECT / "Psypher.uproject"
    # UBT is called directly to wait on its mutex: another project's build on the same engine may hold it,
    # and the builds BuildCookRun starts itself would fail rather than wait.
    ubt = str(engine / "Binaries" / "DotNET" / "UnrealBuildTool" / "UnrealBuildTool.exe")
    uat = str(engine / "Build" / "BatchFiles" / "RunUAT.bat")
    staging = BUILDS / f"{configuration}.new"
    shutil.rmtree(staging, ignore_errors=True)
    executable = [ubt, "Psypher", "Win64", configuration, f"-Project={project}", "-WaitMutex"]
    cooking = [
        *([] if installed else [[ubt, "BootstrapPackagedGame", "Win64", "Shipping", "-WaitMutex"]]),
        # Right before the cook, which runs in it: once another project has built the engine's editor anew, that refuses
        # the modules built before.
        [ubt, "PsypherEditor", "Win64", "Development", f"-Project={project}", "-WaitMutex"],
        [uat, "-WaitForUATMutex", "BuildCookRun", f"-project={project}", "-platform=Win64",
         f"-clientconfig={configuration}", "-skipbuild", "-cook", "-stage", "-pak", "-package", "-archive",
         f"-archivedirectory={staging}", "-nodebuginfo", "-SkipCookingEditorContent", "-noP4", "-unattended", "-utf8output"],
    ]
    log_path = BUILDS / f"{configuration}.log"
    print(f"{configuration}: building (log: {log_path.relative_to(REPO)})")
    started = time.monotonic()
    status = run_logged([executable], log_path)
    state = files = None
    if status == 0:
        state = cook_state(configuration, revision, ue_root, cooking)
        reason = "asked for" if cook else reuse_cooked(configuration, state, staging / "Windows")
        if reason:
            print(f"{configuration}: cooking ({reason})")
            status = run_logged(cooking, log_path, "a")
            files = {path.relative_to(staging / "Windows").as_posix(): stamp(path)
                     for path in (staging / "Windows").rglob("*") if path.is_file()}
    minutes = (time.monotonic() - started) / 60
    if status != 0:
        print(f"{configuration}: FAILED with exit status {status} after {minutes:.0f} min")
        return False
    add_documents(staging / "Windows")
    add_runtime(staging / "Windows")
    package = BUILDS / configuration / "Windows"
    package.parent.mkdir(parents=True, exist_ok=True)
    previous = package.with_name(package.name + ".old")
    if previous.exists() and not clear_away(previous, package):
        return False
    if package.exists():
        try:
            package.rename(previous)
        except PermissionError:
            print(f"{configuration}: built in {minutes:.0f} min, but {package.relative_to(REPO)} is in use (is the game running?): "
                  f"the new package stays in {(staging / 'Windows').relative_to(REPO)}; close the game and run this again")
            return False
    if files:
        (package.parent / COOKED).unlink(missing_ok=True)
    move_into_place(staging / "Windows", package)
    if files:
        (package.parent / COOKED).write_text(json.dumps({**state, "files": files}, indent=1), encoding="utf-8")
    shutil.rmtree(staging, ignore_errors=True)
    if previous.exists() and not clear_away(previous, package):
        return False
    print(f"{configuration}: built in {minutes:.0f} min: {(package / 'Psypher.exe').relative_to(REPO)}")
    return True


def clear_away(previous, package):
    """Deletes an old package once what of the player's lies in it has gone over to the one in its place."""
    if not package.exists():
        # A run was broken off before the new one came: it is still the one that is played.
        previous.rename(package)
        return True
    for folder in PLAYERS:
        old, new = previous / folder, package / folder
        if new.is_dir() and not any(new.iterdir()):
            new.rmdir()
        if old.exists() and not new.exists():
            old.rename(new)
        elif old.exists() and any(old.iterdir()):
            print(f"Both {old.relative_to(REPO)} and {new.relative_to(REPO)} are there: keep one of them, then run this again")
            return False
    shutil.rmtree(previous, ignore_errors=True)
    return True


def add_documents(package, project=PROJECT):
    """What the player reads: how to begin, and the licenses in a folder of their own."""
    licenses = package / LICENSES
    licenses.mkdir(parents=True, exist_ok=True)
    shutil.copy2(project / "LICENSE", licenses / "Psypher.txt")
    shutil.copy2(project / "ThirdPartyNotices.md", licenses / "ThirdPartyNotices.md")
    shutil.copy2(project / RCHEEVOS / "LICENSE", licenses / "rcheevos.txt")
    shutil.copy2(project / "Scripts" / "README.txt", package / "README.txt")
    shutil.copy2(project / "Docs" / "Modding.md", package / "Modding.md")


def runtime_folder():
    """Where Visual Studio keeps the runtime that goes with its newest compiler, which is the one that builds: an older one may not do."""
    finder = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    found = subprocess.run([str(finder), "-products", "*", "-property", "installationPath", "-utf8"], capture_output=True, text=True, encoding="utf-8",
                           check=True).stdout.split("\n")
    folders = [folder for studio in found if studio.strip() for folder in Path(studio.strip()).glob("VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT")
               if re.fullmatch(r"[\d.]+", folder.parents[1].name)]
    if not folders:
        sys.exit("package: Visual Studio's C++ runtime (VC/Redist/MSVC) is not installed")
    return max(folders, key=lambda folder: [int(part) for part in folder.parents[1].name.split(".")])


def add_runtime(package):
    source = runtime_folder()
    for name in RUNTIME:
        shutil.copy2(source / name, package / BINARIES / name)


def move_into_place(built, package):
    for _ in range(MOVE_TRIES - 1):
        try:
            built.rename(package)
            return
        except PermissionError:
            time.sleep(MOVE_WAIT_SECONDS)
    built.rename(package)


def link_games(package):
    """Hard-links the checkout's games beside the package: removing either side never removes the other's."""
    source = REPO / GAMES
    target = package / GAMES
    for file in (p for p in source.rglob("*") if p.is_file()):
        link = target / file.relative_to(source)
        if link.exists():
            continue
        link.parent.mkdir(parents=True, exist_ok=True)
        try:
            os.link(file, link)
        except OSError:
            print(f"Could not link the games (another drive?); copy them into {target}")
            return


def package_executable(package):
    return next(iter(sorted((package / BINARIES).glob("Psypher*.exe"))), None)


def read_log(log_path):
    return log_path.read_text(encoding="utf-8", errors="replace") if log_path.is_file() else ""


def run_checked(process, log_path):
    """Lets a started package run until CHECK_SECONDS after its log shows it has started, or shows an error: None if it
    still ran, else how it ended."""
    started = False
    limit = time.monotonic() + START_SECONDS
    while time.monotonic() < limit:
        try:
            return f"exited with status {process.wait(timeout=1)}"
        except subprocess.TimeoutExpired:
            text = read_log(log_path)
        if any(mark in text for mark in FAILED):
            break
        if not started and all(mark in text for mark in STARTED):
            started = True
            limit = time.monotonic() + CHECK_SECONDS
    process.kill()
    process.wait()
    return None


def check(configuration):
    """Starts the package without a window or sound for some seconds, then reads its log."""
    package = BUILDS / configuration / "Windows"
    executable = package_executable(package)
    if executable is None:
        print(f"{configuration}: FAILED: no package to check in {package.relative_to(REPO)}")
        return False
    log_path = BUILDS / f"{configuration}-check.log"
    log_path.unlink(missing_ok=True)
    # Its saves and settings in a folder of its own: never among the player's.
    with tempfile.TemporaryDirectory(dir=BUILDS, ignore_cleanup_errors=True) as profile:
        process = subprocess.Popen([str(executable), "-nullrhi", "-nosound", "-unattended", f"-abslog={log_path}", f"-UserDir={profile}"],
                                   creationflags=CREATE_NO_WINDOW)
        ended = run_checked(process, log_path)
    text = read_log(log_path)
    missing = [line for line in STARTED if line not in text]
    failures = [line for line in text.splitlines() if any(mark in line for mark in FAILED)]
    for line in failures[:10]:
        print("  " + line)
    passed = ended is None and not missing and not failures
    if passed:
        print(f"{configuration}: ran for {CHECK_SECONDS} s (log: {log_path.relative_to(REPO)})")
    else:
        print(f"{configuration}: FAILED: {ended or 'ran on'}, its log lacks {missing} (log: {log_path.relative_to(REPO)})")
    return passed


def write_zip(release, root, files, folders=(), programs=frozenset()):
    """A zip of files (their paths in it relative to root) and of empty folders; of the files, programs are marked as Linux marks what may
    be run."""
    release.unlink(missing_ok=True)
    with zipfile.ZipFile(release, "w") as written:
        for path in files:
            entry = zipfile.ZipInfo.from_file(path, path.relative_to(root).as_posix())
            if programs:
                entry.create_system, entry.external_attr = 3, (0o100755 if path in programs else 0o100644) << 16
            written.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=ZIP_LEVEL)
        for folder in folders:
            written.writestr(zipfile.ZipInfo(folder + "/", time.localtime()[:6]), b"")


def archive(configuration):
    """Writes the package, the games and what running it left out, and its symbols as zip archives in RELEASES; false
    if it cannot."""
    package = BUILDS / configuration / "Windows"
    revision_file = package / "Revision.txt"
    executable = package_executable(package)
    if not revision_file.is_file() or executable is None:
        print(f"{configuration}: no package to archive in {package.relative_to(REPO)}")
        return False
    revision = revision_file.read_text(encoding="utf-8").strip()
    name = f"Psypher-{revision}-Windows" + ("" if configuration == "Shipping" else f"-{configuration}")
    RELEASES.mkdir(parents=True, exist_ok=True)
    left_out = [package / folder for folder in [GAMES, *PLAYERS, *SAVED]]
    files = sorted(path for path in package.rglob("*")
                   if path.is_file() and not path.name.startswith(MANIFESTS)
                   and not any(path.is_relative_to(folder) for folder in left_out))
    release = RELEASES / f"{name}.zip"
    write_zip(release, package, files, [GAMES, "Mods"])
    built = PROJECT / "Binaries" / "Win64"
    symbols = [path for path in built.glob(executable.stem + ".*") if path.suffix in SYMBOLS]
    symbols_archive = RELEASES / f"{name}-symbols.zip"
    symbols_archive.unlink(missing_ok=True)
    if symbols:
        write_zip(symbols_archive, built, symbols)
    unpacked = sum(path.stat().st_size for path in files)
    print(f"{configuration}: {release.relative_to(REPO)}: {release.stat().st_size / 2**20:.1f} MiB, {unpacked / 2**20:.1f} MiB unpacked; "
          + (f"symbols {symbols_archive.stat().st_size / 2**20:.1f} MiB" if symbols else f"no symbols in {built.relative_to(REPO)}"))
    return True


def main():
    parser = argparse.ArgumentParser(description="Build Windows packages of Psypher.")
    # No default here: a list default is checked against the choices as a whole and refused.
    parser.add_argument("configurations", nargs="*", choices=CONFIGURATIONS, help="default: Development")
    parser.add_argument("--revision", default="HEAD", help="the commit to build (default: HEAD)")
    parser.add_argument("--check-only", action="store_true", help="only start existing packages and read their logs")
    parser.add_argument("--installed-engine", action="store_true", help="build with UE_INSTALLED_ROOT instead of UE_ROOT")
    parser.add_argument("--cook", action="store_true", help="cook even where the last package's cooked files would do")
    parser.add_argument("--archive", action="store_true", help="write each package that ran as a zip archive in out/releases")
    args = parser.parse_args()
    configurations = args.configurations or ["Development"]
    BUILDS.mkdir(parents=True, exist_ok=True)
    ok = True
    if not args.check_only:
        ue_root = setting("UE_INSTALLED_ROOT" if args.installed_engine else "UE_ROOT")
        revision = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--short", args.revision],
                                  capture_output=True, text=True, check=True).stdout.strip()
        export_revision(revision)
    for configuration in configurations:
        if not args.check_only:
            if not build(configuration, revision, ue_root, args.installed_engine, args.cook):
                ok = False
                continue
            (BUILDS / configuration / "Windows" / "Revision.txt").write_text(revision + "\n", encoding="utf-8")
            recomplauncher.write(BUILDS / configuration / "Windows", "Windows")
            link_games(BUILDS / configuration / "Windows")
        checked = check(configuration)
        if not checked:
            # Its cooked files may be what is wrong with it: the next package is cooked anew.
            (BUILDS / configuration / COOKED).unlink(missing_ok=True)
        ok = checked and ok
        if checked and args.archive:
            ok = archive(configuration) and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
