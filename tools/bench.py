#!/usr/bin/env python3
"""Performance benchmark: record + play on an emulated Atari TT, CPU-profiled.

Scenario (fixed, so numbers stay comparable across runs):
  boot at fast-forward -> normal speed -> record on (Ctrl+R) -> play
  (Ctrl+Space) -> 5 s settle -> profile a fixed 4200-VBL window (~59 s at
  the TT mono 71 Hz frame rate; TT colour is about 61 Hz) -> dump profiler
  data -> report.

Hatari quirks this works around:
  - Profiler data is only processed on a *real* debugger entry; control
    socket commands don't count and reset the sample buffer on resume.
    The window is therefore closed by a one-shot breakpoint (VBL > target)
    armed *before* "profile on"; on hit, Hatari runs build/bench_dump.ini
    (profile stats + a full per-address cycles table, then continue)
    inside a genuine debugger entry.
  - "symbols prg" doesn't work for this program ("no program loaded"), so
    the program's symbols are generated with nm and relocated by the TEXT
    base from "info basepage" (runtime address = TEXT base + ELF vaddr,
    verified by disassembly comparison), then loaded as an absolute
    nm-style file.
  - "profile save" writes no per-address data lines on this build, so the
    report instead parses the "profile cycles" table from the log and
    aggregates per function offline (program symbols via nm, EmuTOS ROM
    symbols via the etos1024k.sym file next to the TOS image).

Usage: tools/bench.py [TAG] [--open a3d cmo puf ed4] [--nvdi]
       (TAG names the result files; --open adds modules before measurement;
       --nvdi retains the saved SCSI boot disk and mounts an isolated G: copy)

Results:
  build/bench-TAG.log       full Hatari log incl. the per-address table
  build/profile-TAG.txt     raw "profile save" (call-graph; reference only)
  build/hatari-shots/bench-TAG.png
  and a top-functions-by-cycles report on stdout.

By default the SCSI image is detached and GEMDOS forced to C:. With --nvdi,
the saved SCSI disk is cloned, GEMDOS is G:, and Hatari autostarts G:\\REALTIM5.PRG.
"""

import argparse
import bisect
import configparser
import glob
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import time
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hatari_control as hc

VBL_WINDOW = int(os.environ.get("BENCH_VBL_WINDOW", "4200"))  # ~59 s TT mono
BOOT_SECS = 25               # EmuTOS boot + program start, at fast-forward
SETTLE_SECS = 5              # transport running before measurement starts
NM = next((p for p in ("/opt/cross-mint/bin/m68k-atari-mintelf-nm",
                       os.path.join(hc.DEFAULT_SDK, "opt/cross-mint/bin/m68k-atari-mintelf-nm"))
           if os.path.exists(p)), "m68k-atari-mintelf-nm")

DUMP_INI = """\
profile stats
profile symbols 30
profile cycles 20000
profile save {profile_raw}
c
"""

def log_since(path, pos):
    with open(path, "rb") as f:
        f.seek(pos)
        data = f.read()
    return data.decode("utf-8", "replace"), pos + len(data)


def read_elf_symbols(prg):
    """[(vaddr, name)] for all code symbols in the ELF, sorted."""
    out = subprocess.run([NM, "-n", prg], capture_output=True, text=True,
                         check=True).stdout
    syms = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1] in ("T", "t"):
            syms.append((int(parts[0], 16), parts[2]))
    return syms


def read_sym_file(path):
    """[(addr, name)] from an nm-style symbol file (e.g. EmuTOS .sym)."""
    syms = []
    if not os.path.exists(path):
        return syms
    for line in open(path, encoding="utf-8", errors="replace"):
        parts = line.split()
        if len(parts) == 3 and parts[1] in ("T", "t"):
            try:
                syms.append((int(parts[0], 16), parts[2]))
            except ValueError:
                pass
    return syms


def module_open_at_start(workspace, module):
    for path in glob.glob(os.path.join(workspace, "INFOS", module.upper() + "_*.INF")):
        with open(path, encoding="ascii", errors="replace") as info:
            lines = info.read().splitlines()
        if lines and lines[-1].strip() == "1":
            return True
    return False


def saved_open_windows(workspace):
    count = 0
    for path in glob.glob(os.path.join(workspace, "INFOS", "*_*.INF")):
        with open(path, encoding="ascii", errors="replace") as info:
            lines = info.read().splitlines()
        if lines and lines[-1].strip() == "1":
            count += 1
    return count


def prepare_runtime(workspace, directory):
    """Create an isolated G: drive, keeping the saved setup selection and layout."""
    for name in ("realtim5.prg", "realtim5.rsc", "realtim5.err", "INTRFACE.INF",
                 "TRA_MOD.RSC", "VAR_MOD.RSC"):
        shutil.copy2(os.path.join(workspace, name), directory)
    for name in ("SETUPS", "INFOS", "CLIPBRD"):
        shutil.copytree(os.path.join(workspace, name), os.path.join(directory, name))


def clone_saved_scsi(directory):
    """Clone the boot disk so an interactive Hatari can keep it open."""
    config = os.path.expanduser("~/Library/Application Support/Hatari/hatari.cfg")
    settings = configparser.ConfigParser(interpolation=None)
    settings.optionxform = str
    with open(config, encoding="utf-8") as f:
        settings.read_file(f)
    if not settings.getboolean("SCSI", "bUseDevice0", fallback=False):
        sys.exit("bench: --nvdi requires SCSI device 0 in " + config)
    source = settings.get("SCSI", "sDeviceFile0", fallback="")
    if not source or not os.path.isfile(source):
        sys.exit("bench: saved SCSI boot disk not found: " + source)
    destination = os.path.join(directory, "scsi0.img")
    if sys.platform == "darwin":
        result = subprocess.run(["cp", "-c", source, destination], capture_output=True)
        if result.returncode == 0:
            return destination
    shutil.copy2(source, destination)
    return destination


def report(log_path, prog_syms, text_base, text_size, rom_syms, window_seconds):
    """Aggregate the log's "profile cycles" per-address table per function."""
    table = sorted([(a, n, "program") for a, n in prog_syms] +
                   [(a, n, "rom") for a, n in rom_syms])
    addrs = [t[0] for t in table]
    text_end = text_base + text_size

    def lookup(addr):
        if text_base <= addr < text_end or 0xe00000 <= addr < 0xf00000:
            i = bisect.bisect_right(addrs, addr) - 1
            if i >= 0:
                return table[i][1], table[i][2]
        return ("<other RAM: NVDI / MidiShare kernel etc.>", "ram")

    in_table = False
    secs = None
    funcs = {}
    entries = {addr: name for addr, name in prog_syms
               if name in ("timeline_update", "timeline_display_updated", "draw_dispobjs")}
    updates = {}
    for line in open(log_path, encoding="utf-8", errors="replace"):
        m = re.match(r"^= ([0-9.]+)s$", line.strip())
        if m:
            secs = max(secs or 0, float(m.group(1)))
        if line.startswith("addr:") and "cycles:" in line:
            in_table = True
            continue
        if not in_table:
            continue
        m = re.match(r"^0x([0-9a-f]+)\t\s*[\d.]+%\t(\d+)\t.*\((\d+),", line)
        if not m:
            if line.strip().endswith("CPU addresses listed."):
                in_table = False
            continue
        addr, cycles, instr = int(m.group(1), 16), int(m.group(2)), int(m.group(3))
        if addr in entries:
            updates[entries[addr]] = updates.get(entries[addr], 0) + instr
        name, where = lookup(addr)
        r = funcs.setdefault((name, where), [0, 0])
        r[0] += cycles
        r[1] += instr
    total = sum(r[0] for r in funcs.values())
    if not total:
        print("report: no 'profile cycles' table found in", log_path)
        return
    print("\nmeasured: %.2fs CPU time attributed over the window" % (secs or 0))
    for name, label in (("timeline_update", "PUF timeline callbacks"),
                        ("timeline_display_updated", "PUF rendered"),
                        ("draw_dispobjs", "Display-object")):
        if any(symbol == name for _, symbol in prog_syms):
            count = updates.get(name, 0)
            print("%s updates/s: %.2f (%d in %.2fs)" %
                  (label, count / window_seconds, count, window_seconds))
    print("%-8s %6s %12s %12s  %s" %
          ("where", "cyc-%", "cycles", "instructions", "function"))
    ranked = sorted(funcs.items(), key=lambda kv: -kv[1][0])
    for (name, where), (cycles, instr) in ranked[:30]:
        print("%-8s %5.1f%% %12d %12d  %s" %
              (where, 100.0 * cycles / total, cycles, instr, name))
    selected = re.compile(r"DrawSpace|DrawTopSpace|VolSpace|space_markers|signal_color|"
                          r"receive_evts_cmo|wi_timer_mod|Midi.*(Send|Exec|Task)|update_dispobjs",
                          re.I)
    for (name, where), (cycles, instr) in ranked:
        if selected.search(name) and (name, where) not in [key for key, _ in ranked[:30]]:
            print("%-8s %5.1f%% %12d %12d  %s" %
                  (where, 100.0 * cycles / total, cycles, instr, name))
    for area in ("program", "rom", "ram"):
        sub = sum(r[0] for (n, w), r in funcs.items() if w == area)
        print("%-8s %5.1f%% %12d" % (area + ":", 100.0 * sub / total, sub))
    print("total attributed cycles: %d" % total)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", nargs="?", default="baseline")
    parser.add_argument("--open", nargs="+", choices=("a3d", "cmo", "puf", "ed4"), default=[],
                        help="open these module windows before measurement")
    parser.add_argument("--nvdi", action="store_true",
                        help="keep the saved SCSI boot disk (NVDI) and mount an isolated G: copy")
    parser.add_argument("--color", action="store_true",
                        help="use a colour TT screen to measure the colour redraw path")
    options = parser.parse_args()
    tag = options.tag
    vbl_hz = 61 if options.color else 71
    workspace = hc.WORKSPACE
    runtime = tempfile.TemporaryDirectory(prefix="realtimer-bench-nvdi-") if options.nvdi else None
    scsi = None
    if runtime:
        prepare_runtime(workspace, runtime.name)
        scsi = clone_saved_scsi(runtime.name)
        workspace = runtime.name
    build = os.path.join(hc.WORKSPACE, "build")
    os.makedirs(build, exist_ok=True)
    profile_raw = os.path.join(build, "profile-raw.txt")
    dump_ini = os.path.join(build, "bench_dump.ini")
    sym_file = os.path.join(build, "rt5abs.sym")
    if os.path.exists(profile_raw):
        os.remove(profile_raw)
    with open(dump_ini, "w") as f:
        f.write(DUMP_INI.format(profile_raw=profile_raw))

    prg = os.path.join(workspace, "realtim5.prg")
    elf_syms = read_elf_symbols(prg)
    with open(prg, "rb") as f:
        expected_text_size = struct.unpack(">I", f.read(6)[2:6])[0]
    rom_syms = read_sym_file(os.path.splitext(hc.TT_TOS)[0] + ".sym")
    print("bench: %d program / %d EmuTOS code symbols" %
          (len(elf_syms), len(rom_syms)))

    args = argparse.Namespace(
        prg=prg, sdk=hc.DEFAULT_SDK, hatari=None, tos=None,
        machine="tt", color=options.color, zoom=None, fast=True, debugger=False,
        midi_in="", midi_out="",
        hatari_opts=("--fpu 68882 --gemdos-drive G --memsize 4 --harddrive %s --auto %s --scsi 0=%s" %
                     (shlex.quote(workspace), shlex.quote("G:\\REALTIM5.PRG"), shlex.quote(scsi))
                     if options.nvdi else
                     "--fpu 68882 --gemdos-drive C --scsi 0=none"),
        screenshot_dir=os.path.join(build, "hatari-shots"),
        log=os.path.join(build, "hatari.log"),
        socket="/tmp/realtimer-bench-%d.sock" % os.getpid(),
        connect_timeout=30, verbose=False)
    if options.nvdi:
        args.prg = None

    s = hc.Session(args)
    s.start()
    try:
        print("bench: booting (%ds at fast-forward)" % BOOT_SECS)
        time.sleep(BOOT_SECS)
        if saved_open_windows(workspace) > 8:
            s.run_command("key return")
            time.sleep(1)
        if options.nvdi:
            s.run_command("screenshot bench-%s-boot" % tag)

        # Program TEXT base -> absolute symbol file -> load into Hatari.
        for attempt in range(12):
            pos = os.path.getsize(args.log)
            s.run_command("debug info basepage")
            time.sleep(0.5)
            text, pos = log_since(args.log, pos)
            m = re.search(r"Text segment\s*:\s*0x([0-9a-f]+)", text)
            ms = re.search(r"Text size\s*:\s*0x([0-9a-f]+)", text)
            if m and ms and int(ms.group(1), 16) == expected_text_size:
                break
            if attempt < 11:
                time.sleep(3)
        else:
            sys.exit("bench: Realtimer did not start (expected text size 0x%x):\n%s" %
                     (expected_text_size, text))
        text_base, text_size = int(m.group(1), 16), int(ms.group(1), 16)
        prog_syms = [(text_base + v, n) for v, n in elf_syms]
        with open(sym_file, "w") as f:
            for addr, name in prog_syms:
                f.write("%08x T %s\n" % (addr, name))
        s.run_command("debug symbols %s" % sym_file)
        print("bench: TEXT at 0x%x (size 0x%x), symbols loaded"
              % (text_base, text_size))

        s.run_command("option --fast-forward no")
        time.sleep(5)
        for module in options.open:
            if module_open_at_start(workspace, module):
                print("bench: %s already open at startup" % module.upper())
                continue
            if module == "cmo":
                # ED4 owns Alt+Y; PUF's menu does not, so top it first.
                s.run_command("keydown alt")
                time.sleep(0.5)
                s.run_command("key p")
                time.sleep(0.5)
                s.run_command("keyup alt")
                time.sleep(1)
            print("bench: opening %s" % module.upper())
            if module == "a3d":
                s.run_command("key f5")
            elif module == "puf":
                s.run_command("key alt+p")
            elif module == "ed4":
                s.run_command("key ctrl+j")
            else:
                s.run_command("keydown alt")
                time.sleep(0.5)
                s.run_command("key y")
                time.sleep(0.5)
                s.run_command("keyup alt")
            time.sleep(1)
            s.run_command("screenshot bench-%s-%s" % (tag, module))
        if options.open:
            s.run_command("screenshot bench-%s-open" % tag)
        print("bench: starting record + play")
        s.run_command("key alt+t")
        time.sleep(1)
        s.run_command("key ctrl+r")
        time.sleep(1)
        s.run_command("key ctrl+space")
        s.run_command("screenshot bench-%s-transport" % tag)
        if "puf" in options.open:
            # A quick alt+p is often lost once playback loads the CPU.
            time.sleep(1)
            s.run_command("keydown alt")
            time.sleep(0.5)
            s.run_command("key p")
            time.sleep(0.5)
            s.run_command("keyup alt")
        time.sleep(SETTLE_SECS)

        # Read the current VBL count to position the end-of-window breakpoint.
        pos = os.path.getsize(args.log)
        s.run_command("debug evaluate VBL")
        time.sleep(0.5)
        text, pos = log_since(args.log, pos)
        m = None
        for m in re.finditer(r"#(\d+) \(dec\)", text):
            pass
        if not m:
            sys.exit("bench: could not read VBL counter from log:\n" + text)
        vbl = int(m.group(1))
        target = vbl + VBL_WINDOW
        print("bench: VBL now %d, breakpoint at %d (%d frames)"
              % (vbl, target, VBL_WINDOW))

        s.run_command('debug b VBL > %d :once :quiet :file %s'
                      % (target, dump_ini))
        s.run_command("debug profile on")
        print("bench: measuring ~%ds at normal speed..." % (VBL_WINDOW // vbl_hz))
        time.sleep(VBL_WINDOW / float(vbl_hz))
        # The emulator may lag behind real time under load and the dump
        # itself takes a while: poll for the save file instead of guessing.
        waited = 0
        while not os.path.exists(profile_raw) and waited < 180:
            time.sleep(2)
            waited += 2
        if os.path.exists(profile_raw):
            print("bench: dump complete %ds after the nominal window" % waited)
        else:
            print("bench: WARNING: no profile dump after %ds" % waited)
        time.sleep(2)
        s.run_command("screenshot bench-%s" % tag)
        s.run_command("key ctrl+space")
        time.sleep(1)
        s.run_command("quit")
        if s.hatari:
            try:
                s.hatari.wait(timeout=15)
            except subprocess.TimeoutExpired:
                s.hatari.terminate()
    finally:
        if s.alive():
            s.run_command("quit")
            try:
                s.hatari.wait(timeout=10)
            except subprocess.TimeoutExpired:
                s.hatari.terminate()
                s.hatari.wait(timeout=10)
        s.close()
        if runtime:
            runtime.cleanup()

    log_copy = os.path.join(build, "bench-%s.log" % tag)
    shutil.copy(args.log, log_copy)
    out = os.path.join(build, "profile-%s.txt" % tag)
    if os.path.exists(profile_raw):
        os.replace(profile_raw, out)
    else:
        print("bench: WARNING: no profile save file (call-graph reference)")

    print("\n=== bench '%s' done ===" % tag)
    print("log:     build/bench-%s.log" % tag)
    print("profile: build/profile-%s.txt" % tag)
    report(log_copy, prog_syms, text_base, text_size, rom_syms, VBL_WINDOW / float(vbl_hz))


if __name__ == "__main__":
    main()
