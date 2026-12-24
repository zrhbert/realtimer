#!/usr/bin/env python3
import struct
import unittest

import build_help


class HelpDocs(unittest.TestCase):
    def setUp(self):
        self.nodes, self.names = build_help.read_docs(build_help.ROOT / "docs/modules.md")

    def test_every_standard_module(self):
        for name in ("TRA PUF MAN VAR GEN GMI CMI CMO KOO A3D ED4 EC4 MAA MAE MTR LFO SPG SPO SPS SYN PAR EFF").split():
            self.assertIn(name, self.names)

    def test_hyp_index_and_links(self):
        data = build_help.hyp(self.nodes, self.names)
        self.assertEqual(data[:4], b"HDOC")
        index_size, count, version, system = struct.unpack(">IHBB", data[4:12])
        self.assertEqual((count, version, system), (len(self.nodes) + 1, 3, 2))
        offsets = []
        pos = 12
        for index in range(count):
            size, kind, offset, diff, next_node, prev_node, toc = struct.unpack(">BBIHHHH", data[pos:pos + 14])
            if index == count - 1:
                self.assertEqual((size, kind, offset, diff, next_node, prev_node, toc),
                                 (14, 255, len(data), 0, 0, 0, 0))
                pos += size
                break
            name = data[pos + 14:pos + size].split(b"\0")[0].decode("ascii")
            self.assertEqual(name, self.nodes[index][0])
            self.assertEqual((kind, diff, toc), (0, 0, 0))
            self.assertEqual(next_node, index + 1 if index + 1 < count - 1 else 0)
            self.assertEqual(prev_node, index - 1 if index else 0)
            offsets.append(offset)
            pos += size
        self.assertEqual(pos + 4, offsets[0])
        self.assertEqual(index_size, pos - 12)
        for index, offset in enumerate(offsets):
            end = offsets[index + 1] if index + 1 < len(offsets) else len(data)
            payload = data[offset:end]
            self.assertTrue(payload.endswith(b"\0\0"))
            if index == 0:
                self.assertIn(b"\x1b$", payload)
        stg = build_help.stg(self.nodes, self.names)
        self.assertIn("@{PUF link PUF}", stg)
        self.assertIn("Related: @{CMI link CMI}, @{A3D link A3D}, @{KOO link KOO}.", stg)
        self.assertTrue(all(not line.endswith((" ", "\t")) for line in stg.splitlines()))
        self.assertFalse(stg.endswith("\n\n"))


if __name__ == "__main__":
    unittest.main()
