#!/usr/bin/env python3
"""Build a bootable SCSI2Pi hard disk image with Realtimer for a real Atari.

The image boots with HDDRIVER. Its layout copies HDDRIVER's bootable
"TOS/Windows-compatible" SCSI image (hddrXXYY_scsi.img in the HDDRIVER
distribution), enlarged to --size MB:

    sector 0      root sector: HDDRIVER boot loader, an MBR entry (type 06,
                  LBA 32) and an AHDI entry (BGM, bootable, sector 33)
    sector 32     DOS boot sector, 512-byte sectors (seen by macOS/Windows)
    sector 33     Atari boot sector with HDDRIVER's loader, logical sectors
                  of up to 8 KB (seen by TOS)
    sector 33+r   FATs, root directory and clusters, shared by both views

TOS (before 4.x) allows at most 32766 clusters of two logical sectors, so
partitions above 32 MB need logical sectors larger than 512 bytes; the
second boot sector describes the same FAT16 file system in those units.
macOS can therefore mount the DOS view, and the script copies the files that
way: HDDRIVER.SYS and the HDDRIVER tools from the distribution, and
Realtimer with its resources, SETUPS and INFOS in C:\\REALTIM5.

    tools/scsi2pi_image.py              build, write build/scsi2pi/realtimer.hds
    tools/scsi2pi_image.py --no-build   use the current realtim5.prg

HDDRIVER is commercial software: keep the image for your own machines.
"""

import argparse
import glob
import os
import shutil
import struct
import subprocess
import sys

import aranym_run as ar

WORKSPACE = ar.WORKSPACE
OUT = os.path.join(WORKSPACE, "build", "scsi2pi")
DEFAULT_IMAGE = os.path.join(OUT, "realtimer.hds")
DEFAULT_HDDRIVER = os.path.join(os.path.dirname(WORKSPACE), "GEMDOS_Disks", "INST", "hddr1302")
FOLDER = "REALTIM5"

SECTOR = 512
DOS_START = 32                  # DOS boot sector (MBR partition start)
ATARI_START = 33                # Atari boot sector (AHDI partition start)
ROOT_ENTRIES = 512
MAX_CLUSTERS = 32766            # GEMDOS limit before TOS 4
MIN_CLUSTERS = 4085             # FAT16 for DOS and macOS


def fix_checksum(sector, offset, target):
    """Set the big-endian word at offset so the sector's word sum is target
    (0x1234 makes a root or boot sector executable for TOS)."""
    sector[offset:offset + 2] = b"\0\0"
    total = sum(struct.unpack(">256H", bytes(sector))) & 0xFFFF
    struct.pack_into(">H", sector, offset, (target - total) & 0xFFFF)


def geometry(sectors):
    """FAT16 parameters for an Atari partition of sectors physical sectors
    starting at ATARI_START, with the smallest logical sector size (bps) that
    keeps the cluster count within the GEMDOS limit."""
    for bps in (512, 1024, 2048, 4096, 8192):
        ratio = bps // SECTOR
        nsec = sectors // ratio
        if nsec > 0xFFFF:
            continue
        root = ROOT_ENTRIES * 32 // bps
        spf = 1
        while True:
            clusters = (nsec - 1 - 2 * spf - root) // 2
            if (clusters + 2) * 2 <= spf * bps:
                break
            spf += 1
        if clusters <= MAX_CLUSTERS:
            if clusters < MIN_CLUSTERS:
                sys.exit("--size: too small for a FAT16 partition")
            return dict(bps=bps, ratio=ratio, nsec=nsec, spf=spf, root=root,
                        clusters=clusters)
    sys.exit("--size: too large for TOS (at most 512 MB)")


def find_hddriver(folder):
    template = sorted(glob.glob(os.path.join(folder, "hddr*_scsi.img")))
    driver = sorted(glob.glob(os.path.join(folder, "HDDR*", "AUTO", "HDDRIVER.PRG")))
    if not template or not driver:
        sys.exit(f"No hddr*_scsi.img and HDDR*/AUTO/HDDRIVER.PRG in {folder}; "
                 "use --hddriver")
    return template[-1], driver[-1]


def check_template(data):
    root = data[:SECTOR]
    mbr_type, mbr_start = root[0x1C2], struct.unpack_from("<I", root, 0x1C6)[0]
    flag, ident, start = root[0x1DE], root[0x1DF:0x1E2], struct.unpack_from(">I", root, 0x1E2)[0]
    if (mbr_type, mbr_start, flag & 1, ident, start) != (6, DOS_START, 1, b"BGM", ATARI_START) \
            or data[DOS_START * SECTOR + 510:DOS_START * SECTOR + 512] != b"\x55\xAA":
        sys.exit("The HDDRIVER image does not have the expected TOS/Windows layout")


def build_image(path, size_mb, template):
    with open(template, "rb") as f:
        data = f.read((ATARI_START + 1) * SECTOR)
    check_template(data)
    total = size_mb * 2048
    g = geometry(total - ATARI_START)
    r = g["ratio"]

    root = bytearray(data[:SECTOR])
    struct.pack_into("<I", root, 0x1CA, total - DOS_START)          # MBR size
    struct.pack_into(">I", root, 0x1E6, g["nsec"] * r)              # AHDI size
    fix_checksum(root, 0x1BC, 0x1234)

    dos_total = 1 + g["nsec"] * r
    dos = bytearray(data[DOS_START * SECTOR:(DOS_START + 1) * SECTOR])
    struct.pack_into("<HBHBH", dos, 11, SECTOR, 2 * r, 1 + r, 2, ROOT_ENTRIES)
    struct.pack_into("<H", dos, 19, dos_total if dos_total <= 0xFFFF else 0)
    struct.pack_into("<H", dos, 22, g["spf"] * r)
    struct.pack_into("<II", dos, 28, DOS_START, dos_total if dos_total > 0xFFFF else 0)
    dos[54:62] = b"FAT16   "

    atari = bytearray(data[ATARI_START * SECTOR:(ATARI_START + 1) * SECTOR])
    struct.pack_into("<HBHBHH", atari, 11, g["bps"], 2, 1, 2, ROOT_ENTRIES, g["nsec"])
    struct.pack_into("<H", atari, 22, g["spf"])
    struct.pack_into("<H", atari, 28, ATARI_START)
    fix_checksum(atari, 0x1FE, 0x1234)

    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.truncate(total * SECTOR)
        f.write(root + data[SECTOR:DOS_START * SECTOR] + dos + atari)
        fat = (ATARI_START + r) * SECTOR
        for i in range(2):
            f.seek(fat + i * g["spf"] * g["bps"])
            f.write(b"\xF8\xFF\xFF\xFF")
    return g


def fill(path, prg, driver):
    dev, mnt = ar.attach(mount=True, image=path)
    try:
        shutil.copyfile(driver, os.path.join(mnt, "HDDRIVER.SYS"))
        tools = os.path.dirname(os.path.dirname(driver))
        ar.copy_tree(tools, os.path.join(mnt, os.path.basename(tools).upper()))
        dst = os.path.join(mnt, FOLDER)
        os.makedirs(dst)
        shutil.copyfile(os.path.join(WORKSPACE, prg), os.path.join(dst, "REALTIM5.PRG"))
        for pattern in ar.PROGRAM_FILES:
            for src in glob.glob(os.path.join(WORKSPACE, pattern)):
                shutil.copyfile(src, os.path.join(dst, os.path.basename(src).upper()))
        for d in ar.DATA_DIRS:
            src = os.path.join(WORKSPACE, d)
            if os.path.isdir(src):
                ar.copy_tree(src, os.path.join(dst, d))
        os.makedirs(os.path.join(dst, "CLIPBRD"), exist_ok=True)
        for junk in ar.MAC_JUNK:
            shutil.rmtree(os.path.join(mnt, junk), ignore_errors=True)
        for top, _, names in os.walk(mnt):
            for name in names:
                if name.startswith("._"):
                    os.remove(os.path.join(top, name))
        usage = shutil.disk_usage(mnt)
    finally:
        ar.run(["hdiutil", "detach", dev])
    return usage


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--output", default=DEFAULT_IMAGE,
                   help="image file (default: build/scsi2pi/realtimer.hds)")
    p.add_argument("--size", type=int, default=50, help="image size in MB (default: 50)")
    p.add_argument("--prg", default="realtim5.prg",
                   help="program to install as C:\\REALTIM5\\REALTIM5.PRG "
                        "(default: realtim5.prg, the TT build)")
    p.add_argument("--hddriver", default=DEFAULT_HDDRIVER,
                   help="HDDRIVER distribution folder with hddr*_scsi.img and "
                        "HDDR*/AUTO/HDDRIVER.PRG (default: %(default)s)")
    p.add_argument("--no-build", action="store_true", help="skip make")
    a = p.parse_args()

    if not 8 <= a.size <= 512:
        sys.exit("--size: 8 to 512 MB")
    template, driver = find_hddriver(a.hddriver)
    if not a.no_build:
        subprocess.run(["make"], cwd=WORKSPACE, check=True)
    if not os.path.isfile(os.path.join(WORKSPACE, a.prg)):
        sys.exit(f"{a.prg} not found; build it first")

    g = build_image(a.output, a.size, template)
    usage = fill(a.output, a.prg, driver)
    print(f"{a.output}: {a.size} MB, HDDRIVER from {os.path.basename(template)}")
    print(f"C: FAT16, {g['bps']}-byte logical sectors for TOS, {g['clusters']} clusters, "
          f"{usage.used // 1024} KB used, {usage.free // 1024} KB free")
    print(f"Realtimer: C:\\{FOLDER}\\REALTIM5.PRG")


if __name__ == "__main__":
    main()
