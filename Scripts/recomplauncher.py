"""The recomplauncher.json a package carries beside its program, for RecompLauncher (recomplauncher.com).

The launcher installs a release from GitHub, asks for the player's copy of the game, puts it into the package's Games folder before each
start (as a link, or a copy on another drive) and starts the program. It keeps a folder for all that the game writes ({data}), which the
program goes by where it is told of it, backs up the saves in it and sends the newest log there with a crash report.
"""

import json
from pathlib import Path

NAME = "recomplauncher.json"
SCHEMA = "https://recomplauncher.com/schema/recomplauncher.json"
# Each platform's program, the folder of the player's files, and what it needs.
PLATFORMS = {
    "Windows": ("Psypher.exe", "{data}/Saved", {"windows": {"version": "10", "graphics": {"d3d11": "11_0"}}}),
    "Linux": ("PsypherSdl", "{data}", {"linux": {"glibc": "2.31", "graphics": {"vulkan": "1.0"}}}),
}
# The launcher takes the kinds of file a copy may be from its label's words: each has to be named there. No check is asked for: it reads no
# PlayStation package or disc image, and the game's first screen says itself what is wrong with a copy.
INPUTS = [
    {
        "id": "game",
        "label": "Odin Sphere Leifthrasir (.iso, .pkg or its folder)",
        "help": "The PlayStation 3 disc's image, decrypted, or the PlayStation 4 game's package, not its update's.",
        "role": "game",
        "formats": [{"type": "file", "extensions": ["iso", "pkg"]}, {"type": "folder"}],
        "into": "Games",
    },
    {
        "id": "update",
        "label": "The PlayStation 4 game's update (.pkg)",
        "help": "Only if you have it: the game plays without it.",
        "role": "update",
        "optional": True,
        "formats": [{"type": "file", "extensions": ["pkg"]}],
        "into": "Games",
    },
]


def manifest(platform):
    """The manifest of a package for platform: "Windows" (the Unreal version) or "Linux"."""
    program, profile, system = PLATFORMS[platform]
    return {
        "$schema": SCHEMA,
        "format": 1,
        "name": "Psypher",
        "repo": "Roman215/Psypher",
        "inputs": INPUTS,
        "start": {"program": [program], "opens": "game"},
        "saves": [f"{profile}/SaveGames"],
        "folders": {
            "logs": [{"path": f"{profile}/Logs"}],
            "mods": [{"path": "{install}/Mods"}],
        },
        "system": system,
    }


def write(package, platform):
    """Writes the manifest into the platform's package folder."""
    (Path(package) / NAME).write_text(json.dumps(manifest(platform), indent=2) + "\n", encoding="utf-8")
