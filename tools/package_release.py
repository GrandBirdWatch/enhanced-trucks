"""Build from a clean Git commit and verify the archives before promotion."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import subprocess
import sys
import struct
import tempfile
import urllib.request
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
COMMON = {
    "README.md", "README.zh-CN.md", "THIRD_PARTY.md", "LICENSE", "VERSION", "CHANGELOG.md",
    "installer/Install.ps1", "installer/Warning.ps1", "docs/brand/enhanced-trucks.svg",
    "docs/images/car-on-ramp.jpg", "docs/images/carriers-at-sunset.jpg", "docs/images/d7700-basket.jpg",
    "installer/Session.ps1", "setup/launcher.py", "setup/easy.py", "setup/look.py", "setup/setup.py",
    "docs/brand/install.svg", "docs/brand/controls.svg", "docs/brand/uninstall.svg",
    "docs/brand/install-zh.svg", "docs/brand/controls-zh.svg", "docs/brand/uninstall-zh.svg",
}
SOURCE = COMMON | {
    "docs/Freight-animations.csv", "docs/Freight-animations.zh-CN.md",
    "src/NpcPayment.inc", "src/NpcPrompt.inc", "src/NpcRelease.inc",
    "tests/npc-payment.inc", "tests/npc-prompt.inc", "tests/npc-release.inc",
    "src/ReelCargo.inc", "src/FreightStraps.inc",
    "installer/Deactivate.cpp", "installer/Uninstall.bat",
    "docs/DEVELOPMENT.md", "docs/GAMEPLAY.zh-CN.md", "tools/d7700_basket.py",
    ".gitattributes", ".gitignore", ".github/workflows/checks.yml", ".github/ISSUE_TEMPLATE/bug.yml",
    "Setup.ps1", "build.ps1", "Release.ps1", "requirements.txt", "installer/Install.bat",
    "docs/INSTALL.txt", "tools/Zig.ps1", "tools/Sdk.ps1", "tools/package_release.py", "tools/slot_ids.py",
    "tests/installer.ps1", "tests/offline.cpp", "tests/transport-switch.cpp", "tests/transport-phone.cpp", "tests/vise.cpp",
    "tests/test_catalog.py", "tests/test_deck_persistence.py",
    "docs/Deck-width.zh-CN.md", "docs/Deck-persistence.zh-CN.md",
    "src/ExcavatorTracks.inc",
    "src/DeckReload.h",
    "common/Bindings.h", "common/GameLanguage.h", "common/GameText.h",
    "common/GameTextCatalog.inc", "common/Native.h", "common/Runtime.h",
    "common/Vehicle.h", "common/World.h",
    "src/BasketControl.inc", "src/BensonContact.inc", "src/BensonDock.inc",
    "src/BensonDraw.inc", "src/BensonLever.inc", "src/BensonMotion.inc",
    "src/BensonPins.inc", "src/BensonStraps.inc", "src/BensonSurface.inc",
    "src/BensonWarning.inc", "src/RampAudio.inc", "src/CargoTracker.inc", "src/CarrierAccess.h",
    "src/ObjectCargo.inc", "src/ForkliftCargo.inc", "src/DebugMenu.inc", "src/DeckWidth.inc", "src/EnhancedTrucks.cpp",
    "src/MuleSettings.h", "src/RampText.inc", "src/SlotIds.inc",
    "src/SteelSpawn.h", "src/TrackedCargo.inc",
    "transport/BuckMe.cpp", "transport/BuckMe.h", "transport/TransportDialogue.h",
    "transport/TransportDelivery.inc", "transport/TransportSurvey.inc", "transport/TransportDispatcher.inc", "transport/TransportForecourt.inc", "transport/TransportIcon.h",
    "transport/TransportIndex.inc", "transport/TransportIndexVM.inc", "transport/TransportMarker.inc",
    "transport/TransportMission.cpp", "transport/TransportMission.h", "transport/TransportOrder.h",
    "transport/TransportSite.h", "transport/TransportPhone.inc", "transport/TransportAvatar.inc", "transport/TransportPhoneExit.inc", "transport/TransportVoice.inc", "transport/TransportCallAudio.inc",
}


def verify_plugin(data: bytes, version: str) -> None:
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError("Expected the built Windows plugin")
    offset = struct.unpack_from("<I", data, 60)[0]
    if offset + 24 > len(data) or data[offset:offset + 6] != b"PE\x00\x00\x64\x86":
        raise ValueError("Expected a Windows x64 PE file")
    flags = struct.unpack_from("<H", data, offset + 22)[0]
    if not flags & 0x2000:
        raise ValueError("Expected a DLL")
    if f"Enhanced Trucks {version} ready".encode() not in data:
        raise ValueError("Plugin version does not match VERSION")
    for required in (b"et_vt_cleanup_v1", b"et_vt_survey_v1", b"Transport: survey toggle and point filter registered.", b"Transport: debug reset action registered.",
                     b"Transport: debug reset requested.", b"et_deck_handoff_v1", b"et_wide_surfaces_v1"):
        if required not in data:
            raise ValueError(f"Missing hot-switch or reset component {required!r}")
    if any(item in data for item in (b"vise:vehicle_shop", b"DeckShop:", b"WheelShop:", b"DeckTab:")):
        raise ValueError("SprayGate owns truck modification inventory")
    if b"gbw_benson_workshop_v1" not in data or b"BensonTow: native" in data:
        raise ValueError("Workshop ownership differs from the SprayGate contract")
    if b"MB2-10: stand on foot" in data or b"MB2-10: fitting carrier" in data:
        raise ValueError("Unexpected truck spawn command in the player plugin")


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def archive(path, prefix, files):
    # Stable order, timestamp and file attributes, independent of checkout time.
    with ZipFile(path, "w") as z:
        for name, data in sorted(files.items()):
            info = ZipInfo(prefix + "/" + name)
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            z.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(path) as z:
        if z.testzip() or len(z.namelist()) != len(files):
            raise ValueError(f"Bad ZIP: {path}")
        for name, data in files.items():
            if z.read(prefix + "/" + name) != data:
                raise ValueError(f"Bad entry: {name}")


def snapshot(draft):
    if Path(git("rev-parse", "--show-toplevel").decode().strip()).resolve() != ROOT:
        raise ValueError("Run Release.ps1 in a Git checkout of Enhanced Trucks.")
    if draft:
        commit = "local working tree (draft)"
        paths = git("ls-files", "-co", "--exclude-standard", "-z").decode().split("\0")
        files = {}
        for name in paths:
            path = ROOT / name
            if not name or not path.is_file():
                continue
            if path.resolve() != path:
                raise ValueError(f"Refusing linked file: {name}")
            data = path.read_bytes()
            files[name] = data if name.endswith((".png", ".jpg")) else data.replace(b"\r\n", b"\n")
    else:
        if git("status", "--porcelain", "--untracked-files=normal"):
            raise ValueError("Use -Draft for a working tree or commit the intended files first.")
        commit = git("rev-parse", "HEAD").decode().strip()
        with ZipFile(io.BytesIO(git("archive", "--format=zip", commit))) as z:
            files = {name: z.read(name) for name in z.namelist() if not name.endswith("/")}
    includes = {n for n in files if re.fullmatch(r"docs/releases/v\d+\.\d+\.\d+(?:-[a-z0-9.-]+)?\.md", n)}
    diff = files.keys() ^ (SOURCE | includes)
    if diff:
        raise ValueError(f"Review the source allowlist: {sorted(diff)}")
    shared = ROOT.parent / "installer/launcher.py"
    if shared.is_file() and shared.read_bytes().splitlines() != files["setup/launcher.py"].splitlines():
        raise ValueError("Shared launcher changed. Run python installer/sync.py in gta6mod before packaging.")
    version = files["VERSION"].decode().strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+(?:-[a-z0-9.-]+)?", version):
        raise ValueError("Invalid VERSION")
    if os.getenv("GITHUB_REF_TYPE") == "tag" and os.getenv("GITHUB_REF_NAME") != "v" + version:
        raise ValueError("Git tag and VERSION differ")
    notes = f"docs/releases/v{version}.md"
    if notes not in files or not files[notes].startswith(f"# Enhanced Trucks v{version}\n".encode()):
        raise ValueError(f"Add release notes for {version}")
    for action in ("Install", "Uninstall"):
        button = f"{action}.bat"
        for name in ("README.md", "README.zh-CN.md", "docs/INSTALL.txt"):
            if button.encode() not in files[name]:
                raise ValueError(f"Missing {button} in {name}")
        launcher = "installer/" + button
        files[launcher] = files[launcher].replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    print(f"Building Enhanced Trucks {version} from {commit}", flush=True)
    return files, version, notes


def embedded_python():
    name = "python-3.12.10-embed-amd64.zip"
    cached = ROOT / "build" / "deps" / name
    if cached.is_file():
        data = cached.read_bytes()
    else:
        with urllib.request.urlopen("https://www.python.org/ftp/python/3.12.10/" + name, timeout=90) as response:
            data = response.read()
    if digest(data) != "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3":
        raise ValueError("Unexpected embedded Python archive")
    with ZipFile(io.BytesIO(data)) as z:
        return {"setup/python/" + filename: z.read(filename) for filename in z.namelist()}


def build(zig, sdk, draft=False):
    files, version, notes = snapshot(draft)
    base = f"EnhancedTrucks-{version}"
    releases = ROOT / "dist" / ("drafts" if draft else "releases")
    releases.mkdir(parents=True, exist_ok=True)
    dest = releases / ("v" + version)
    with tempfile.TemporaryDirectory(dir=releases, prefix="verify ") as stage:
        temp = Path(stage)
        out = temp / "artifacts"
        out.mkdir()
        src = out / f"{base}-source.zip"
        player = out / f"{base}-Windows-x64.zip"
        archive(src, base + "-source", files)
        with ZipFile(src) as z:
            z.extractall(temp)
        work = temp / (base + "-source")
        subprocess.run([sys.executable, "-B", "-X", "utf8", "-m", "unittest", "discover", "-s", "tests", "-v"],
                       cwd=work, check=True)
        subprocess.run(["pwsh", "-NoProfile", "-File", "Setup.ps1", "-BuildOnly", "-Zig", zig, "-Sdk", sdk],
                       cwd=work, check=True)
        binary = (work / "build/EnhancedTrucks.asi").read_bytes()
        verify_plugin(binary, version)
        if b"ReverseWarning hook=" not in binary or "ramp-warning.wav".encode("utf-16le") in binary:
            raise ValueError("Expected vehicle ReverseWarning without local WAV playback")
        payload = {name: files[name] for name in COMMON - {"CHANGELOG.md"}}
        for action in ("Install", "Uninstall"):
            button = f"{action}.bat"
            payload[button] = files["installer/" + button]
        helper = (work / "build/Deactivate.dll").read_bytes()
        if b"vise_plugin_init" not in helper or b"Enhanced Trucks inactive (no callbacks)." not in helper:
            raise ValueError("Uninstall helper missing or invalid")
        payload["installer/Deactivate.dll"] = helper
        payload["installer/Deactivate.dll.sha256"] = (digest(helper) + "\n").encode()
        payload["plugins/EnhancedTrucks.asi"] = binary
        payload["plugins/EnhancedTrucks.asi.sha256"] = (digest(binary) + "\n").encode()
        payload["INSTALL.txt"] = files["docs/INSTALL.txt"]
        payload.update(embedded_python())
        archive(player, base, payload)
        with ZipFile(player) as z:
            z.extractall(temp)
        package = temp / base
        verify_plugin((package / "plugins/EnhancedTrucks.asi").read_bytes(), version)
        subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                        work / "tests/installer.ps1", "-Package", package, "-Sandbox", temp], check=True)
        (out / "Release-Notes.md").write_bytes(files[notes])
        sums = "".join(f"{digest(p.read_bytes())}  {p.name}\n" for p in (player, src))
        (out / "SHA256SUMS.txt").write_bytes(sums.encode())
        if draft:
            dest = releases / ("v" + version + "-" + digest(src.read_bytes())[:10])
        if dest.exists():
            if (set(p.name for p in dest.iterdir()) != set(p.name for p in out.iterdir()) or
                    any(p.read_bytes() != (dest / p.name).read_bytes() for p in out.iterdir())):
                raise FileExistsError(f"Different artifacts at {dest}. Keep them and bump VERSION or move them aside.")
            print("Verified identical release.")
        else:
            out.rename(dest)
    print(dest)
    print(sums)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", required=True)
    parser.add_argument("--sdk", required=True)
    parser.add_argument("--draft", action="store_true")
    build(**vars(parser.parse_args()))
