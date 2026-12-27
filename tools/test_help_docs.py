#!/usr/bin/env python3
import re
import struct
import unittest

import build_help


class HelpDocs(unittest.TestCase):
    def setUp(self):
        self.nodes, self.names = build_help.read_docs(build_help.ROOT / "docs/modules.md")

    def test_every_standard_module(self):
        for name in ("TRA PUF MAN VAR GEN GMI CMI CMO KOO A3D ED4 EC4 MAA MAE MTR LFO SPG SPO SPS SYN PAR EFF").split():
            self.assertIn(name, self.names)

    def test_hyp_base255_number_byte_order(self):
        for value, encoded in ((0, b"\x01\x01"), (1, b"\x02\x01"),
                               (254, b"\xff\x01"), (255, b"\x01\x02"),
                               (256, b"\x02\x02")):
            with self.subTest(value=value):
                self.assertEqual(build_help.number(value), encoded)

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

    def test_hyp_all_links_resolve_to_their_named_nodes(self):
        data = build_help.hyp(self.nodes, self.names)
        index_size, count = struct.unpack_from(">IH", data, 4)
        entries = {}
        pos = 12
        for index in range(count):
            size, kind, offset = struct.unpack_from(">BBI", data, pos)
            name = data[pos + 14:pos + size].split(b"\0")[0].decode("ascii")
            entries[index] = (name, offset)
            pos += size
        self.assertEqual(pos, 12 + index_size)
        for index, (name, _, body) in enumerate(self.nodes):
            offset = entries[index][1]
            end = entries[index + 1][1]
            expected = [(m[2].upper(), m[1]) for m in
                        re.finditer(r"\[([^]]+)\]\(#([a-z0-9-]+)\)", body)]
            if name == "Main":
                expected.extend((n, n) for n, _, _ in self.nodes[1:])
            actual = []
            for match in re.finditer(b"\x1b\\$", data[offset:end]):
                low, high, length = data[offset + match.start() + 2:offset + match.start() + 5]
                target = (low - 1) + (high - 1) * 255
                self.assertLess(target, count - 1, name)
                self.assertEqual(entries[target][0], self.nodes[target][0])
                label_start = offset + match.start() + 5
                label = data[label_start:label_start + length - 32].decode("ascii")
                actual.append((entries[target][0], label))
            self.assertEqual(actual, expected, name)


if __name__ == "__main__":
    unittest.main()
