"""Copies another game's files from the Mac into the iOS app's Documents folder, under the name the app looks for
(docs/ios.md, "Adding the other games"). The app finds them at its next start (src/ios/ios_roms.cpp).

Usage:
  python3 tools/ios/add_game.py <device UDID> <game> <path>
  python3 tools/ios/add_game.py <device UDID> list            what is in the app's Documents now

<game> and <path>:
  rush1           SF Rush: Extreme Racing (USA) N64 ROM (.z64/.n64/.v64)   -> Documents/rush1.<ext>
  rush2049        SF Rush 2049 (USA) N64 ROM                               -> Documents/rush2049.<ext>
  calspeed        California Speed (USA) N64 ROM                           -> Documents/calspeed.<ext>
  rush2049-arcade ProjectR's Data/sf2049se folder (TRACKS/, CARS/)         -> Documents/arcade/sf2049se/
  sfrush-arcade   ProjectR's Data/sfrushrk folder (TRACKS/)                -> Documents/arcade/sfrushrk/
  sfrush-ps1      SF Rush PlayStation disc (.cue/.chd/.ccd/.bin/.img/.iso) -> Documents/ps1/
  rush2049-dc     Rush 2049 Dreamcast disc (.gdi/.cdi/.chd/.cue/.iso)      -> Documents/dc2049/

An N64 ROM is checked against its USA SHA-1 first (the app ignores any other). For a .cue, .gdi or .ccd disc the track
files it names are copied with it. The app must be installed on the device (tools/ios/device_run.sh) and the device
connected and unlocked. RUSH2_IOS_BUNDLE_ID overrides the bundle id. Then quit the app (swipe it away in the app
switcher) and open it again.
"""
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

BUNDLE_ID = os.environ.get("RUSH2_IOS_BUNDLE_ID", "com.rush2recompiled.Rush2Recompiled")

# SHA-1 of each N64 ROM as .z64 (the same table as README.md, "What you need").
ROMS = {
    "rush1": "cc62539cb30b180c3c7e0aa927786ed061d8d9ab",
    "rush2049": "3f99351d7bb61656614bdb2aa1a90cfe55d1922c",
    "calspeed": "bd4c070a71ef58499587cb811fb7490b88dd7c0b",
}
FOLDERS = {"rush2049-arcade": "arcade/sf2049se", "sfrush-arcade": "arcade/sfrushrk"}
DISCS = {"sfrush-ps1": "ps1", "rush2049-dc": "dc2049"}


def to_z64(rom: bytes) -> bytes:
    """Big-endian copy of an N64 ROM in any of the three byte orders (as tools/extract.py)."""
    magic = rom[:4]
    if magic == b"\x80\x37\x12\x40":
        return rom
    if magic == b"\x37\x80\x40\x12":  # .v64: byte pairs swapped
        b = bytearray(rom)
        b[0::2], b[1::2] = rom[1::2], rom[0::2]
        return bytes(b)
    if magic == b"\x40\x12\x37\x80":  # .n64: 32-bit words reversed
        b = bytearray(rom)
        for i in range(4):
            b[i::4] = rom[3 - i::4]
        return bytes(b)
    raise SystemExit("Not an N64 ROM (unknown header).")


def disc_files(disc: Path) -> list[Path]:
    """The disc image and the track files its descriptor names (.cue, .gdi), or the same-name .img/.sub (.ccd)."""
    ext = disc.suffix.lower()
    files = [disc]
    if ext == ".cue":
        names = re.findall(r'^[ \t]*FILE[ \t]+"?(.+?)"?[ \t]+\S+[ \t]*\r?$', disc.read_text(errors="replace"), re.M | re.I)
    elif ext == ".gdi":
        # After the track count, each line: <track> <lba> <type> <sector size> <file name, maybe quoted> <offset>
        names = [m.group(1) or m.group(2) for m in
                 re.finditer(r'^[ \t]*\d+[ \t]+\d+[ \t]+\d+[ \t]+\d+[ \t]+(?:"([^"]+)"|(\S+))', disc.read_text(errors="replace"), re.M)]
    elif ext == ".ccd":
        names = [p.name for p in (disc.with_suffix(".img"), disc.with_suffix(".sub")) if p.exists()]
    else:
        names = []
    for name in names:
        track = disc.parent / name
        if not track.is_file():
            raise SystemExit(f"{disc.name} names {name}, which isn't next to it.")
        files.append(track)
    return files


def devicectl(udid: str, *args: str) -> str:
    cmd = ["xcrun", "devicectl", "device", *args, "--device", udid,
           "--domain-type", "appDataContainer", "--domain-identifier", BUNDLE_ID]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout[-2000:] + r.stderr[-2000:])
        raise SystemExit("devicectl failed: is the device connected and unlocked, and the app installed "
                         "(tools/ios/device_run.sh)?")
    return r.stdout


def copy(udid: str, source: Path, destination: str) -> None:
    print(f"{source}  ->  {destination}")
    devicectl(udid, "copy", "to", "--source", str(source), "--destination", destination)


def main() -> None:
    if len(sys.argv) == 3 and sys.argv[2] == "list":
        out = devicectl(sys.argv[1], "info", "files")
        print("\n".join(l for l in out.splitlines() if l.startswith("Documents")) or "Documents is empty.")
        return
    if len(sys.argv) != 4 or sys.argv[2] not in {**ROMS, **FOLDERS, **DISCS}:
        raise SystemExit(__doc__)
    udid, game, path = sys.argv[1], sys.argv[2], Path(sys.argv[3]).expanduser()
    if not path.exists():
        raise SystemExit(f"{path} not found.")

    if game in ROMS:
        ext = path.suffix.lower()
        if ext not in (".z64", ".n64", ".v64"):
            raise SystemExit("An N64 ROM is a .z64, .n64 or .v64 file.")
        sha1 = hashlib.sha1(to_z64(path.read_bytes())).hexdigest()
        if sha1 != ROMS[game]:
            raise SystemExit(f"Not the USA release of {game} (SHA-1 {sha1}, expected {ROMS[game]}); the app would "
                             "ignore it. See README.md, \"What you need\".")
        copy(udid, path, f"Documents/{game}{ext}")
    elif game in FOLDERS:
        if not path.is_dir() or not (path / "TRACKS").is_dir():
            raise SystemExit(f"{path} should be ProjectR's data folder for the game, with TRACKS/ inside.")
        copy(udid, path, f"Documents/{FOLDERS[game]}")
    else:
        if not path.is_file():
            raise SystemExit("Give the disc image file (for a .cue or .gdi, the tracks next to it are copied too).")
        for f in disc_files(path):
            copy(udid, f, f"Documents/{DISCS[game]}/{f.name}")
    print("Done. Quit the app (swipe it away in the app switcher) and open it again: it picks the files up at start.")


if __name__ == "__main__":
    main()
