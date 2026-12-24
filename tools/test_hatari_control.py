#!/usr/bin/env python3
import argparse
import unittest

import hatari_control
import ehypview
import nvdi
import tempfile
from pathlib import Path


class VdiOptions(unittest.TestCase):
    def args(self, **overrides):
        values = dict(hatari="/bin/true", tos=None, fast=True, screenshot_dir="/tmp",
                      socket="/tmp/realtimer-test.sock", log="/tmp/realtimer-test.log",
                      machine="tt", color=False,
                      zoom=None, debugger=False, midi_in="", midi_out="",
                      hatari_opts="", prg=None, sdk="")
        values.update(overrides)
        return argparse.Namespace(**values)

    def test_native_colour(self):
        command = hatari_control.Session(self.args(color=True)).hatari_args()
        self.assertIn("--monitor", command)
        self.assertEqual(command[command.index("--monitor") + 1], "vga")
        self.assertEqual(command[command.index("--tos-res") + 1], "ttmed")
        self.assertEqual(command[command.index("--vdi") + 1], "no")

    def test_extended_defaults_and_dimensions(self):
        self.assertEqual(hatari_control.vdi_args(self.args(vdi=True)),
                         ["--vdi", "yes", "--vdi-width", "896", "--vdi-height", "672",
                          "--vdi-planes", "4"])
        command = hatari_control.Session(self.args(vdi_width=1280, vdi_height=960,
                                                   vdi_planes=2)).hatari_args()
        self.assertEqual(command[-8:], ["--vdi", "yes", "--vdi-width", "1280",
                                       "--vdi-height", "960", "--vdi-planes", "2"])
        self.assertIn("--scsi", command)
        self.assertEqual(command[command.index("--scsi") + 1], "0=none")
        self.assertEqual(command[command.index("--gemdos-drive") + 1], "C")
        command = hatari_control.Session(self.args(vdi=True, hatari_opts="--scsi 0=test.img "
                                                   "--gemdos-drive G")).hatari_args()
        self.assertEqual(command.count("--scsi"), 1)
        self.assertEqual(command[command.index("--scsi") + 1], "0=test.img")
        self.assertEqual(command[command.index("--gemdos-drive") + 1], "G")

    def test_invalid_and_omitted_options(self):
        self.assertEqual(hatari_control.vdi_args(self.args()), [])
        for key, value in (("vdi_width", 320), ("vdi_width", 2049),
                           ("vdi_height", 200), ("vdi_height", 1281),
                           ("vdi_planes", 8)):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                hatari_control.vdi_args(self.args(**{key: value}))
        with self.assertRaisesRegex(ValueError, "300 KB"):
            hatari_control.vdi_args(self.args(vdi_width=1280, vdi_height=960, vdi_planes=4))

    def test_ehypview_accessory_is_default(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            ehypview.install(root)
            self.assertEqual((root / "ST-GUIDE.ACC").read_bytes(),
                             ehypview.files()["ehypview.acc"].read_bytes())
            self.assertTrue((root / "EHYPVIEW" / "EHYPVIEW.PRG").is_file())

    def test_missing_program_is_reported_before_launch(self):
        with self.assertRaisesRegex(SystemExit, "Atari program not found: .*missing.prg"):
            hatari_control.Session(self.args(prg="missing.prg")).start()

    def test_nvdi_drive_preserves_setups_and_rewrites_program(self):
        with tempfile.TemporaryDirectory() as tmp:
            workspace = Path(tmp) / "workspace"
            source = Path(tmp) / "nvdi"
            drive = Path(tmp) / "drive"
            (workspace / "SETUPS").mkdir(parents=True)
            (workspace / "INFOS").mkdir()
            (workspace / "HELP").mkdir()
            (source / "AUTO").mkdir(parents=True)
            (source / "GEMSYS").mkdir()
            (source / "ASSIGN.SYS").write_text("PATH = C:\\GEMSYS\\\n01p SCREEN.SYS\n")
            (source / "AUTO" / "NVDI.PRG").write_bytes(b"nvdi")
            (source / "GEMSYS" / "NVDIDRV4.SYS").write_bytes(b"screen")
            (workspace / "realtim5.prg").write_bytes(b"old")
            (workspace / "realtim5.rsc").write_bytes(b"resource")
            (workspace / "SETUPS" / "DEFAULT.PUF").write_bytes(b"setup")
            (workspace / "INFOS" / "PUF_1.INF").write_bytes(b"G:\\SETUPS\\DEFAULT.PUF\n")
            nvdi.prepare(workspace, drive, "realtim5.prg", source, "tt", True)
            self.assertEqual((drive / "REALTIM5.PRG").read_bytes(), b"old")
            self.assertEqual((drive / "REALTIM5.RSC").read_bytes(), b"resource")
            self.assertEqual((drive / "INFOS" / "PUF_1.INF").read_bytes(), b"C:\\SETUPS\\DEFAULT.PUF\n")
            (workspace / "realtim5.prg").write_bytes(b"new")
            (drive / "SETUPS" / "DEFAULT.PUF").write_bytes(b"changed")
            nvdi.prepare(workspace, drive, "realtim5.prg", source, "tt", True)
            self.assertEqual((drive / "REALTIM5.PRG").read_bytes(), b"new")
            self.assertEqual((drive / "SETUPS" / "DEFAULT.PUF").read_bytes(), b"changed")


if __name__ == "__main__":
    unittest.main()
