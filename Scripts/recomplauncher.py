"""The recomplauncher.json a package carries beside its program, for RecompLauncher (recomplauncher.com).

The launcher installs a release from GitHub, asks for the player's copy of the game, puts it into the package's Games folder before each
start (as a link, or a copy on another drive) and starts the program. It backs up the saves and sends the newest log with a crash report:
both lie in the Portable folder beside the program where there is one, else in the user's own folder.
"""

import json
from pathlib import Path

NAME = "recomplauncher.json"
SCHEMA = "https://recomplauncher.com/schema/recomplauncher.json"
PORTABLE = "{install}/Portable"
# Each platform's program, the folder of the user's that programs keep their files in with what lies between it and the saves, and what it needs.
PLATFORMS = {
    "Windows": ("Psypher.exe", "{local}/Romasters/Psypher", "/Saved", {"windows": {"version": "10", "graphics": {"d3d11": "11_0"}}}),
    "Linux": ("PsypherSdl", "{local}/Romasters/Psypher", "", {"linux": {"glibc": "2.31", "graphics": {"vulkan": "1.0"}}}),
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
    program, user, within, system = PLATFORMS[platform]
    return {
        "$schema": SCHEMA,
        "format": 1,
        "name": "Psypher",
        "repo": "Roman215/Psypher",
        "inputs": INPUTS,
        "start": {"program": [program], "opens": "game"},
        "saves": [f"{PORTABLE}{within}/SaveGames", f"{user}{within}/SaveGames"],
        "folders": {
            "saves": [{"path": f"{PORTABLE}{within}/SaveGames", "if": PORTABLE}, {"path": f"{user}{within}/SaveGames"}],
            "logs": [{"path": f"{PORTABLE}{within}/Logs", "if": PORTABLE}, {"path": f"{user}{within}/Logs"}],
            "mods": [{"path": "{install}/Mods"}],
        },
        "system": system,
    }


def write(package, platform):
    """Writes the manifest into the platform's package folder."""
    (Path(package) / NAME).write_text(json.dumps(manifest(platform), indent=2) + "\n", encoding="utf-8")
