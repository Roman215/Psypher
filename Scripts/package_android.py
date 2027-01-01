"""Builds the Android app of the game's SDL version.

    python Scripts/package_android.py                    # build it from the last commit
    python Scripts/package_android.py --working-tree     # from the sources as they are, to try them out
    python Scripts/package_android.py --check            # then play it for some seconds on a phone or emulator
    python Scripts/package_android.py --archive          # also write it, with its symbols beside it, for a release

It compiles the frontend for 64-bit Arm with the NDK, and SDL's activity with the game's own (Source/PsypherSdl/Android), and puts the
app together with the SDK's tools: out/builds/Sdl/Android/Psypher.apk. The build's full log is out/builds/Sdl-Android.log.

It needs CMAKE, VULKAN_SDK, ANDROID_HOME (the SDK with its build tools and a platform), NDKROOT and ANDROID_JAVA_HOME (a JDK, 17 or newer), from the
environment or local.env. The app is signed with the key in ANDROID_KEYSTORE (a keystore whose key is named psypher), its password in
ANDROID_KEYSTORE_PASSWORD. Every later version has to be signed with the same key, or Android refuses it as an update; so --archive
needs it. Without it the app is signed with a key made here, for this computer's own trials.

The check wants one device that adb reaches, with a game in the app's Games folder. It plays without sound and with saves of its own.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

import package
import package_sdl

NAME = "io.github.roman215.psypher"
ACTIVITY = f"{NAME}/.PsypherActivity"
ABI = "arm64-v8a"
OLDEST, NEWEST = 29, 36
FOLDER = package.BUILDS / "Sdl" / "Android"
APK = FOLDER / "Psypher.apk"
SYMBOLS = FOLDER / "Symbols"
LOG = package.BUILDS / "Sdl-Android.log"
CHECK_LOG = package.BUILDS / "Sdl-Android-check.log"
TRIAL_KEY = package.REPO / "out" / "android-trial.keystore"
TRIAL_PASSWORD = "android"
KEY = "psypher"
# On the device, the app's own folder, and in it the check's saves.
DEVICE_FOLDER = f"/sdcard/Android/data/{NAME}/files"
CHECK_PROFILE = f"{DEVICE_FOLDER}/Check"


def optional(key):
    """A setting that may be missing."""
    env_file = package.REPO / "local.env"
    lines = env_file.read_text(encoding="utf-8").splitlines() if env_file.is_file() else []
    return os.environ.get(key) or next((line.partition("=")[2].strip() for line in lines if line.startswith(key + "=")), None)


def newest(folder):
    """The newest of the versions side by side in folder."""
    return max((path for path in folder.iterdir() if path.is_dir()), key=lambda path: [int(part) for part in re.findall(r"\d+", path.name)])


class Tools:
    def __init__(self, log):
        self.log = log
        self.sdk = Path(package.setting("ANDROID_HOME"))
        self.ndk = Path(package.setting("NDKROOT"))
        self.java = Path(package.setting("ANDROID_JAVA_HOME")) / "bin"
        self.build_tools = newest(self.sdk / "build-tools")
        self.platform = newest(self.sdk / "platforms") / "android.jar"

    def run(self, *command, **options):
        self.log.write(("\n> " + " ".join(Path(str(part)).name for part in command[:6]) + "\n").encode())
        self.log.flush()
        subprocess.run([str(part) for part in command], check=True, stdout=self.log, stderr=subprocess.STDOUT,
                       creationflags=package.CREATE_NO_WINDOW, **options)


def compile_native(tools, source):
    """The frontend and SDL as Android's libraries: the folder they are built in."""
    ninja = Path(package.setting("CMAKE")).parents[2] / "Ninja"
    environment = {**os.environ, "NDKROOT": tools.ndk.as_posix(), "VULKAN_SDK": package.setting("VULKAN_SDK"),
                   "PATH": f"{ninja}{os.pathsep}{os.environ['PATH']}"}
    cmake = package.setting("CMAKE")
    tools.run(cmake, "--preset", "android", cwd=source, env=environment)
    tools.run(cmake, "--build", "--preset", "android", "--target", "PsypherSdl", cwd=source, env=environment)
    return source.parents[1] / "out" / "sdl" / "android"


def compile_java(tools, source, built, scratch):
    """SDL's activity and the game's, as Android runs them: classes.dex."""
    sources = [*(built / "_deps" / "sdl3-src" / "android-project" / "app" / "src" / "main" / "java").rglob("*.java"),
               *(source / "Android" / "java").rglob("*.java")]
    listed = scratch / "sources.txt"
    listed.write_text("\n".join(f'"{path.as_posix()}"' for path in sources), encoding="utf-8")
    tools.run(tools.java / "javac.exe", "-nowarn", "--release", "17", "-classpath", tools.platform, "-d", scratch / "classes", f"@{listed}")
    tools.run(tools.java / "jar.exe", "cf", scratch / "classes.jar", "-C", scratch / "classes", ".")
    tools.run(tools.java / "java.exe", "-cp", tools.build_tools / "lib" / "d8.jar", "com.android.tools.r8.D8", "--release", "--lib", tools.platform,
              "--min-api", OLDEST, "--output", scratch, scratch / "classes.jar")
    return scratch / "classes.dex"


def version_of(project):
    """The version's name, and Android's code for it, which grows with every release: 0.8.5 is 805, 1.0.0 is 10000."""
    name = re.search(r"^ProjectVersion=(.+)$", (project / "Config" / "DefaultGame.ini").read_text(encoding="utf-8"), re.MULTILINE).group(1).strip()
    major, minor, patch = (int(part) for part in name.split("."))
    return name, major * 10000 + minor * 100 + patch


def signing(tools):
    """The keystore, its key's name and its password: the releases' own, or one made here for trials."""
    keystore, password = optional("ANDROID_KEYSTORE"), optional("ANDROID_KEYSTORE_PASSWORD")
    if keystore and password:
        return Path(keystore), KEY, password
    if not TRIAL_KEY.is_file():
        TRIAL_KEY.parent.mkdir(parents=True, exist_ok=True)
        tools.run(tools.java / "keytool.exe", "-genkeypair", "-keystore", TRIAL_KEY, "-alias", KEY, "-storepass", TRIAL_PASSWORD, "-keypass", TRIAL_PASSWORD,
                  "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Psypher trial")
    return TRIAL_KEY, KEY, TRIAL_PASSWORD


def assemble(tools, project, source, built, classes, scratch):
    """The app from its parts, aligned and signed."""
    resources, bare, whole = scratch / "resources.zip", scratch / "bare.apk", scratch / "whole.apk"
    name, code = version_of(project)
    aapt = tools.build_tools / "aapt2.exe"
    tools.run(aapt, "compile", "--dir", source / "Android" / "res", "-o", resources)
    tools.run(aapt, "link", "-o", bare, "-I", tools.platform, "--manifest", source / "Android" / "AndroidManifest.xml", "--min-sdk-version", OLDEST,
              "--target-sdk-version", NEWEST, "--version-code", code, "--version-name", name, resources)
    strip = next((tools.ndk / "toolchains" / "llvm" / "prebuilt").glob("*/bin/llvm-strip*"))
    SYMBOLS.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(bare, "a") as app:
        app.write(classes, "classes.dex", zipfile.ZIP_DEFLATED)
        # Android reads the libraries where they lie in the app: as they are, not compressed.
        for library in [built / "libmain.so", built / "_deps" / "sdl3-build" / "libSDL3.so"]:
            shutil.copyfile(library, SYMBOLS / library.name)
            tools.run(strip, "--strip-unneeded", "-o", scratch / library.name, library)
            app.write(scratch / library.name, f"lib/{ABI}/{library.name}", zipfile.ZIP_STORED)
        for text, licensed in [(project / "LICENSE", "Psypher.txt"), (project / "ThirdPartyNotices.md", "ThirdPartyNotices.md"),
                               (project / package.RCHEEVOS / "LICENSE", "rcheevos.txt"), (built / "NOTICES.txt", "SDL.txt")]:
            app.write(text, f"assets/{package.LICENSES}/{licensed}", zipfile.ZIP_DEFLATED)
    tools.run(tools.build_tools / "zipalign.exe", "-f", "-P", "16", "4", bare, whole)
    keystore, key, password = signing(tools)
    subprocess.run([str(tools.java / "java.exe"), "-jar", str(tools.build_tools / "lib" / "apksigner.jar"), "sign", "--ks", str(keystore), "--ks-key-alias", key,
                    "--ks-pass", "env:PSYPHER_KEY", "--out", str(APK), str(whole)], check=True, stdout=tools.log, stderr=subprocess.STDOUT,
                   env={**os.environ, "PSYPHER_KEY": password}, creationflags=package.CREATE_NO_WINDOW)
    print(f"Built: {APK.relative_to(package.REPO)}, {APK.stat().st_size / 2**20:.1f} MiB, signed with {'a trial key' if keystore == TRIAL_KEY else 'the release key'}")


def build(project, revision):
    source = project / package_sdl.SOURCE
    print(f"Building the SDL version for Android (log: {LOG.relative_to(package.REPO)})")
    FOLDER.mkdir(parents=True, exist_ok=True)
    try:
        with tempfile.TemporaryDirectory() as folder, open(LOG, "wb") as log:
            tools, scratch = Tools(log), Path(folder)
            built = compile_native(tools, source)
            assemble(tools, project, source, built, compile_java(tools, source, built, scratch), scratch)
    except subprocess.CalledProcessError as failed:
        print(f"FAILED with exit status {failed.returncode}: {Path(str(failed.cmd[0])).name}")
        return False
    (FOLDER / "Revision.txt").write_text(revision + "\n", encoding="utf-8")
    return True


def adb(*arguments):
    return subprocess.run([str(Path(package.setting("ANDROID_HOME")) / "platform-tools" / "adb.exe"), *arguments], capture_output=True, text=True,
                          encoding="utf-8", errors="replace", creationflags=package.CREATE_NO_WINDOW)


def check():
    """Plays the app for some seconds on the device, its sound off and its saves apart, then reads the log."""
    installed = adb("install", "-r", str(APK))
    if "Success" not in installed.stdout:
        print(f"FAILED: the app does not install: {(installed.stdout + installed.stderr).strip()[-300:]}")
        return False
    adb("shell", f"rm -rf {CHECK_PROFILE}; am force-stop {NAME}")
    adb("shell", f"am start -n {ACTIVITY} --es arguments '-Seconds={package_sdl.CHECK_SECONDS} -Silent -Profile={CHECK_PROFILE}'")
    deadline, text = time.monotonic() + package.START_SECONDS, ""
    while time.monotonic() < deadline and package_sdl.STARTED[-1] not in text:
        time.sleep(5)
        text = adb("shell", f"cat {CHECK_PROFILE}/Logs/*.log").stdout
    adb("shell", f"am force-stop {NAME}; rm -rf {CHECK_PROFILE}")
    CHECK_LOG.write_text(text, encoding="utf-8")
    missing = [line for line in package_sdl.STARTED if line not in text]
    failures = [line for line in text.splitlines() if any(mark in line for mark in package_sdl.FAILED)]
    for line in failures[:10]:
        print("  " + line)
    if missing or failures:
        print(f"FAILED: its log lacks {missing} (log: {CHECK_LOG.relative_to(package.REPO)})")
        return False
    print(f"Ran for {package_sdl.CHECK_SECONDS} s (log: {CHECK_LOG.relative_to(package.REPO)})")
    return True


def archive():
    """The app under a release's name, and its symbols beside it as a zip."""
    if not optional("ANDROID_KEYSTORE"):
        print("A release has to be signed with its own key: ANDROID_KEYSTORE is not set")
        return False
    name = f"Psypher-{(FOLDER / 'Revision.txt').read_text(encoding='utf-8').strip()}-Android"
    package.RELEASES.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(APK, package.RELEASES / f"{name}.apk")
    package.write_zip(package.RELEASES / f"{name}-symbols.zip", SYMBOLS, sorted(SYMBOLS.iterdir()))
    print(f"{(package.RELEASES / f'{name}.apk').relative_to(package.REPO)}")
    return True


def main():
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description="Build the Android app of Psypher's SDL version.")
    parser.add_argument("--revision", default="HEAD", help="the commit to build (default: HEAD)")
    parser.add_argument("--working-tree", action="store_true", help="build the sources as they are instead of a commit")
    parser.add_argument("--check-only", action="store_true", help="check the app that is there without building")
    parser.add_argument("--check", action="store_true", help="play it for some seconds on the device adb reaches")
    parser.add_argument("--archive", action="store_true", help="write the app and its symbols in out/releases")
    args = parser.parse_args()
    if not args.check_only:
        revision = "working-tree"
        project = package.REPO
        if not args.working_tree:
            revision = subprocess.run(["git", "-C", str(package.REPO), "rev-parse", "--short", args.revision], capture_output=True, text=True,
                                      check=True).stdout.strip()
            project = package_sdl.PROJECT
            print(f"Exporting {revision} into {project.relative_to(package.REPO)}")
            package.export_revision(revision, project, package_sdl.PROJECT_PATHS)
        package.BUILDS.mkdir(parents=True, exist_ok=True)
        if not build(project, revision):
            return 1
    if (args.check or args.check_only) and not check():
        return 1
    return 0 if not args.archive or archive() else 1


if __name__ == "__main__":
    sys.exit(main())
