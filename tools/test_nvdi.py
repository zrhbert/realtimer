#!/usr/bin/env python3
from pathlib import Path
import tempfile
import unittest

import test_regressions


class Nvdi(unittest.TestCase):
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
