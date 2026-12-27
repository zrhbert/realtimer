#!/usr/bin/env python3
"""Generate ST-Guide source and uncompressed HYP from the module Markdown."""

import argparse
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parent.parent
MODULES = re.compile(r"^## ([A-Z0-9]+) - (.+)$", re.M)
LINK = re.compile(r"\[([^]]+)\]\(#([a-z0-9-]+)\)")


def read_docs(path):
    text = path.read_text(encoding="utf-8")
    matches = list(MODULES.finditer(text))
    if not matches:
        raise ValueError("no module headings")
    intro = text[:matches[0].start()].strip()
    intro = re.sub(r"^# .+\n+", "", intro)
    nodes = [("Main", "Realtimer module help", intro)]
    for i, match in enumerate(matches):
        end = matches[i + 1].start() if i + 1 < len(matches) else len(text)
        nodes.append((match[1], match[2], text[match.end():end].strip()))
    names = {node[0].upper(): i for i, node in enumerate(nodes)}
    if len(names) != len(nodes):
        raise ValueError("duplicate module names")
    return nodes, names


def render(text, names):
    parts = []
    pos = 0
    for match in LINK.finditer(text):
        parts.append((None, text[pos:match.start()]))
        target = match[2].upper()
        if target not in names:
            raise ValueError("unknown help link: " + target)
        parts.append((names[target], match[1]))
        pos = match.end()
    parts.append((None, text[pos:]))
    return parts


def atari(text):
    return text.replace("**", "").replace("`", "").encode("cp437", errors="replace")


def stg(nodes, names):
    lines = ['@database "Realtimer"', '@default "Main"', '@options +z',
             '@author "Realtimer"', '']
    for name, title, body in nodes:
        lines.extend(['@node "%s" "%s"' % (name, title)])
        parts = []
        for target, text in render(body, names):
            if target is None:
                parts.append(text.replace("# Realtimer module help", "Realtimer module help").replace("**", "").replace("`", ""))
            else:
                parts.append("@{%s link %s}" % (text, nodes[target][0]))
        lines.extend(line.rstrip() for line in "".join(parts).split("\n"))
        if name == "Main":
            lines.append("")
            for start in range(1, len(nodes), 6):
                lines.append("Modules: " + ", ".join("@{%s link %s}" % (n, n)
                             for n, _, _ in nodes[start:start + 6]))
        lines.extend(["@endnode", ""])
    return "\n".join(lines).rstrip("\n") + "\n"


def number(value):
    # HYP stores base-255 digits low first, with each digit biased by one.
    return struct.pack("BB", value % 255 + 1, value // 255 + 1)


def node_data(name, title, body, nodes, names):
    data = bytearray()
    if name == "Main":
        for start in range(1, len(nodes), 6):
            body += "\n\nModules: " + ", ".join("[%s](#%s)" % (n, n.lower())
                                                for n, _, _ in nodes[start:start + 6])
    for target, text in render(body, names):
        if target is None:
            data.extend(atari(text).replace(b"\n", b"\0"))
        else:
            label = atari(text)
            if len(label) > 223:
                raise ValueError("link label too long")
            data.extend(b"\x1b$" + number(target) + bytes([len(label) + 32]) + label)
    data.extend(b"\0\0")
    return bytes(data)


def hyp(nodes, names):
    payloads = [node_data(*node, nodes, names) for node in nodes]
    index = bytearray()
    offset = 12
    entries = []
    for name, _, _ in nodes:
        raw = atari(name) + b"\0"
        length = (14 + len(raw) + 1) & ~1
        entries.append((length, raw))
        offset += length
    offset += 14 + 4  # terminal index entry and end-of-extended-headers marker
    for i, ((length, raw), payload) in enumerate(zip(entries, payloads)):
        index.extend(struct.pack(">BBIHHHH", length, 0, offset, 0,
                                 i + 1 if i + 1 < len(nodes) else 0,
                                 i - 1 if i else 0, 0))
        index.extend(raw)
        if len(raw) + 14 < length:
            index.append(0)
        offset += len(payload)
    index.extend(struct.pack(">BBIHHHH", 14, 255, offset, 0, 0, 0, 0))
    return b"HDOC" + struct.pack(">IHBB", len(index), len(nodes) + 1, 3, 2) + index + b"\0" * 4 + b"".join(payloads)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    nodes, names = read_docs(ROOT / "docs/modules.md")
    for path, data in (("HELP/REALTIM5.STG", stg(nodes, names).encode("cp437", errors="replace")),
                       ("HELP/REALTIM5.HYP", hyp(nodes, names))):
        target = ROOT / path
        if args.check:
            if not target.exists() or target.read_bytes() != data:
                raise SystemExit("out of date: " + path)
        else:
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(data)


if __name__ == "__main__":
    main()
