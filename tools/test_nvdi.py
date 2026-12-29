#!/usr/bin/env python3
from pathlib import Path
import errno
import os
import tempfile
import unittest
from unittest import mock

import nvdi
import test_regressions


class Nvdi(unittest.TestCase):
    def test_font_repair_and_repeat_are_atomic(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "source" / "BTFONTS"
            destination = Path(temp) / "drive" / "BTFONTS"
            (source / "FONT").mkdir(parents=True)
            (destination / "FONT").mkdir(parents=True)
            (source / "FONT" / "FACE.SPD").write_bytes(b"font data")
            target = destination / "FONT" / "FACE.SPD"
            target.write_bytes(b"")
            nvdi.copy_font(source / "FONT" / "FACE.SPD", target)
            self.assertEqual(target.read_bytes(), b"font data")
            inode = target.stat().st_ino
            nvdi.copy_font(source / "FONT" / "FACE.SPD", target)
            self.assertEqual(target.stat().st_ino, inode)
            self.assertEqual(list(destination.rglob(".nvdi-*")), [])

    def test_font_replaces_destination_that_refuses_writes(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "source"
            destination = Path(temp) / "destination"
            source.write_bytes(b"font data")
            destination.write_bytes(b"")
            replace = os.replace
            attempts = 0

            def replace_once(src, dst):
                nonlocal attempts
                attempts += 1
                if attempts == 1:
                    raise PermissionError(errno.EPERM, "compressed destination")
                return replace(src, dst)

            with mock.patch("nvdi.os.replace", side_effect=replace_once):
                nvdi.copy_font(source, destination)
            self.assertEqual(destination.read_bytes(), b"font data")
            self.assertEqual(attempts, 2)

    def test_matching_screen_driver_and_assign(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "source"
            (source / "AUTO").mkdir(parents=True)
            (source / "GEMSYS").mkdir()
            (source / "ASSIGN.SYS").write_text("PATH = C:\\GEMSYS\\\n01p SCREEN.SYS\n")
            (source / "AUTO" / "NVDI.PRG").write_bytes(b"nvdi")
            for name in ("NVDIDRV1.SYS", "NVDIDRV4.SYS", "NVDIDRVH.SYS",
                         "OFF002.NOD", "MONACO08.FNT"):
                (source / "GEMSYS" / name).write_bytes(name.encode())
            for machine, color, expected in (("tt", True, "NVDIDRV4.SYS"),
                                             ("tt", False, "NVDIDRVH.SYS"),
                                             ("st", False, "NVDIDRV1.SYS")):
                root = Path(temp) / (machine + str(color))
                root.mkdir()
                test_regressions.install_nvdi(root, source, machine, color)
                self.assertEqual((root / "GEMSYS" / "SCREEN.SYS").read_bytes(), expected.encode())
                self.assertEqual((root / "GEMSYS" / "OFF002.NOD").read_bytes(), b"OFF002.NOD")
                self.assertEqual((root / "ASSIGN.SYS").read_bytes(), (source / "ASSIGN.SYS").read_bytes())


if __name__ == "__main__":
    unittest.main()
