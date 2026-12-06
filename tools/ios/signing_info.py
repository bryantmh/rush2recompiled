"""Prints the three values the iOS signing and install scripts take, and the commands with them filled in
(docs/ios.md, "5. Sign and install"):

  team id            Xcode's teams (Xcode > Settings > Accounts must be signed in)       -> make_profile.sh
  device UDID        iPhones and iPads paired with this Mac, with their Developer Mode    -> make_profile.sh, device_run.sh
  signing identity   Apple Development certificates in the keychain (SHA-1)               -> device_run.sh

Usage: python3 tools/ios/signing_info.py
Reads only: nothing is created or changed. The identity appears after make_profile.sh (or Xcode) has made one.
"""
import json
import plistlib
import re
import subprocess
import tempfile
from pathlib import Path


def run(*cmd: str) -> str:
    r = subprocess.run(cmd, capture_output=True)
    return r.stdout.decode(errors="replace") if r.returncode == 0 else ""


def teams() -> list[tuple[str, str]]:
    raw = subprocess.run(["defaults", "export", "com.apple.dt.Xcode", "-"], capture_output=True).stdout
    try:
        by_account = plistlib.loads(raw).get("IDEProvisioningTeamByIdentifier", {}) if raw else {}
    except Exception:
        by_account = {}
    found = {}
    for account_teams in by_account.values():
        for t in account_teams:
            if "teamID" in t:
                found[t["teamID"]] = t.get("teamName", "")
    return sorted(found.items())


def devices() -> list[tuple[str, str, str, bool]]:
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "devices.json"
        subprocess.run(["xcrun", "devicectl", "list", "devices", "--json-output", str(out)], capture_output=True)
        try:
            listed = json.loads(out.read_text())["result"]["devices"]
        except Exception:
            return []
    result = []
    for dev in listed:
        hw = dev.get("hardwareProperties", {})
        if hw.get("reality") != "physical" or hw.get("platform") != "iOS":
            continue
        name = dev.get("deviceProperties", {}).get("name", "?")
        mode = dev.get("deviceProperties", {}).get("developerModeStatus", "unknown")
        reachable = dev.get("connectionProperties", {}).get("tunnelState") != "unavailable"
        result.append((hw.get("udid", "?"), name, mode, reachable))
    return result


def identities() -> list[tuple[str, str]]:
    out = run("security", "find-identity", "-v", "-p", "codesigning")
    return re.findall(r'\)\s+([0-9A-F]{40})\s+"(Apple Development[^"]*)"', out)


def main() -> None:
    t, d, i = teams(), devices(), identities()
    print("Teams (Xcode > Settings > Accounts):")
    for team_id, name in t:
        print(f"  {team_id}  {name}")
    if not t:
        print("  none: open Xcode > Settings > Accounts and sign in with your Apple Account")
    print("Devices (iPhone, iPad):")
    for udid, name, mode, reachable in d:
        note = ("  <- not connected: plug it in and unlock it" if not reachable else "" if mode == "enabled"
                else "  <- turn on Developer Mode (docs/ios.md, \"3. Prepare the iPhone or iPad\")")
        print(f"  {udid}  {name}  (Developer Mode: {mode}){note}")
    if not d:
        print("  none: connect the device with a cable, unlock it and tap Trust")
    print("Signing identities:")
    for sha1, name in i:
        print(f"  {sha1}  {name}")
    if not i:
        print("  none yet: make_profile.sh creates one (or Xcode > Settings > Accounts > Manage Certificates > +)")

    team = t[0][0] if len(t) == 1 else "<team id>"
    ready = [dev for dev in d if dev[3]]
    udid = ready[0][0] if len(ready) == 1 else "<device UDID>"
    ident = i[0][0] if len(i) == 1 else "<identity SHA-1>"
    print("\nCommands:")
    print(f"  bash tools/ios/make_profile.sh {team} {udid}")
    print(f"  bash tools/ios/device_run.sh {udid} {ident}")


if __name__ == "__main__":
    main()
