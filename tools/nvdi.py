#!/usr/bin/env python3
"""Install a local NVDI package on an isolated Hatari GEMDOS drive."""

import os
from pathlib import Path
import shutil
import errno
import tempfile


def same_contents(source, destination):
    if not destination.is_file() or source.stat().st_size != destination.stat().st_size:
        return False
    try:
        right = destination.open("rb")
    except PermissionError:
        return False
    with source.open("rb") as left, right:
        while True:
            a, b = left.read(65536), right.read(65536)
            if a != b:
                return False
            if not a:
                return True


def copy_font(source, destination):
    source, destination = Path(source), Path(destination)
    if same_contents(source, destination):
        return destination
    destination.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix=".nvdi-", dir=destination.parent)
    temporary = Path(name)
    try:
        with os.fdopen(fd, "wb") as out, source.open("rb") as inp:
            shutil.copyfileobj(inp, out)
        shutil.copymode(source, temporary)
        os.utime(temporary, ns=(source.stat().st_atime_ns, source.stat().st_mtime_ns))
        try:
            os.replace(temporary, destination)
        except PermissionError as error:
            if error.errno != errno.EPERM or not destination.exists():
                raise
            # APFS can refuse to open an existing compressed file for writing.
            # Replacing its directory entry does not require opening that file.
            destination.unlink()
            os.replace(temporary, destination)
    finally:
        if temporary.exists():
            temporary.unlink()
    return destination


def source(folder=None):
    if folder and folder is not True:
        return Path(folder).expanduser().resolve()
    env = os.environ.get("NVDI_DIR")
    if env:
        return Path(env).expanduser().resolve()
    root = Path(__file__).resolve().parent.parent
    return root.parent / "GEMDOS_Disks" / "Disks_orig" / "C"


def install(root, folder, machine, color):
    root, folder = Path(root), source(folder)
    assign = folder / "ASSIGN.SYS"
    if not assign.is_file():
        raise FileNotFoundError(f"NVDI ASSIGN.SYS missing: {assign}")
    gems = folder / "GEMSYS"
    driver = "NVDIDRV4.SYS" if color else ("NVDIDRVH.SYS" if machine == "tt" else "NVDIDRV1.SYS")
    if not (gems / driver).is_file() and not color and machine == "tt":
        driver = "NVDIDRV1.SYS"
    if not (gems / driver).is_file():
        raise FileNotFoundError(f"NVDI screen driver missing: {gems / driver}")
    auto = folder / "AUTO" / "NVDI.PRG"
    if not auto.is_file():
        auto = folder / "auto" / "NVDI.PRG"
    if not auto.is_file():
        raise FileNotFoundError(f"NVDI.PRG missing: {auto}")
    (root / "AUTO").mkdir(parents=True, exist_ok=True)
    (root / "GEMSYS").mkdir(exist_ok=True)
    shutil.copyfile(assign, root / "ASSIGN.SYS")
    shutil.copyfile(auto, root / "AUTO" / "NVDI.PRG")
    if (folder / "NVDI.INF").is_file():
        shutil.copyfile(folder / "NVDI.INF", root / "NVDI.INF")
    for pattern in ("NVDI*.SYS", "OFF*.NOD", "MFM*.SYS", "NFM*.SYS", "MONACO*.FNT"):
        for path in gems.glob(pattern):
            shutil.copyfile(path, root / "GEMSYS" / path.name.upper())
    shutil.copyfile(gems / driver, root / "GEMSYS" / "SCREEN.SYS")
    fonts = folder / "BTFONTS"
    if fonts.is_dir():
        shutil.copytree(fonts, root / "BTFONTS", dirs_exist_ok=True, copy_function=copy_font)


def prepare(workspace, drive, program, folder, machine, color):
    workspace, drive = Path(workspace), Path(drive).expanduser().resolve()
    program = Path(program)
    if not program.is_absolute():
        program = workspace / program
    if not program.is_file():
        raise FileNotFoundError(f"Atari program not found: {program}")
    install(drive, folder, machine, color)
    target = drive / program.name.upper()
    shutil.copyfile(program, target)
    for pattern in ("*.rsc", "*.RSC", "*.err", "*.ERR"):
        for path in workspace.glob(pattern):
            if path.is_file():
                shutil.copyfile(path, drive / path.name.upper())
    for name in ("INTRFACE.INF", "ST-GUIDE.ACC"):
        path = workspace / name
        if path.is_file():
            shutil.copyfile(path, drive / name)
    for name in ("SETUPS", "INFOS", "HELP"):
        origin = workspace / name
        if origin.is_dir():
            destination = drive / name
            destination.mkdir(exist_ok=True)
            for path in origin.iterdir():
                if path.is_file():
                    target_file = destination / path.name
                    if name == "HELP" or not target_file.exists():
                        shutil.copyfile(path, target_file)
                        if name == "INFOS" and path.suffix.upper() == ".INF":
                            data = target_file.read_bytes()
                            target_file.write_bytes(data.replace(b"G:\\", b"C:\\"))
    return drive, target
