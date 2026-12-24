#!/usr/bin/env python3
"""Locate EHypView release files for the ARAnyM image and Hatari GEMDOS drive."""

import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent.parent
RELEASE = "v2.18"
PACKAGE = "ehypview-2.18.zip"
FILES = ("ehypview.prg", "ehypview.acc", "ehypview.hyp", "ehypview.ref")


def package(folder=None):
    if folder:
        return Path(folder).expanduser().resolve()
    env = os.environ.get("EHYPVIEW_DIR")
    if env:
        return Path(env).expanduser().resolve()
    for candidate in (ROOT / "EHYPVIEW", ROOT.parent / "EHypView", ROOT.parent / "ehypview",
                      ROOT.parent / "GEMDOS_Disks" / "INST" / "ehypview-2",
                      ROOT / "build" / "ehypview-download"):
        if (candidate / "ehypview.prg").exists() or (candidate / "binary" / "ehypview.prg").exists() or (candidate / PACKAGE).exists():
            return candidate / "binary" if (candidate / "binary" / "ehypview.prg").exists() else candidate
    return ROOT / "build" / "ehypview-download"


def files(folder=None):
    base = package(folder)
    if not (base / "ehypview.prg").exists():
        base.mkdir(parents=True, exist_ok=True)
        archive = base / PACKAGE
        if not archive.exists() and not (base / "ehypview.acc").exists():
            subprocess.run(["gh", "release", "download", RELEASE, "--repo", "whomper/EHypView",
                            "--pattern", PACKAGE, "--dir", str(base)], check=True)
        if archive.exists():
            shutil.unpack_archive(str(archive), str(base))
    found = {}
    for name in FILES:
        path = base / name
        if not path.is_file():
            raise FileNotFoundError(f"EHypView package missing {name}: {base}")
        found[name] = path
    for name in ("ehypview.rsc", "ehypvnv.rsc", "ehypview.icn", "ehypvwmk.icn"):
        path = base / name
        if not path.exists():
            path = base / "icons" / name
        if path.exists():
            found[name] = path
    return found


def install(destination, folder=None, accessory=True):
    destination = Path(destination)
    viewer = destination / "EHYPVIEW"
    viewer.mkdir(parents=True, exist_ok=True)
    paths = files(folder)
    for name, source in paths.items():
        if name.endswith(".acc"):
            if accessory:
                shutil.copyfile(source, destination / "ST-GUIDE.ACC")
            continue
        shutil.copyfile(source, viewer / name.upper())
    for name in ("ehypview.hyp", "ehypview.ref"):
        guides = destination / "GEMSYS" / "GUIDES"
        guides.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(paths[name], guides / name.upper())
    if not accessory:
        old = destination / "ST-GUIDE.ACC"
        if old.exists() and old.read_bytes() == paths["ehypview.acc"].read_bytes():
            old.unlink()
    return viewer
