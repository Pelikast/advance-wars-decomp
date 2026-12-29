#!/usr/bin/env python3
"""Turn config/*.csv into the files the build needs (written to build/).

config/functions.csv  every piece of code of the ROM, in address order
config/symbols.csv    every variable or data table used by the C code

layout.ld   linker script: puts each object at its original place
asm.s       hand-written assembly, taken from baserom.gba at build time
data.s      game data, taken from baserom.gba at build time
flags.mk    list of objects and special compiler options
"""
import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
ROM_BASE, ROM_END = 0x08000000, 0x08400000


def rows(name):
    with open(ROOT / "config" / name, newline="") as f:
        return list(csv.DictReader(f))


def write(name, text):
    """Only touch files that change, so that make does not rebuild for nothing."""
    p = BUILD / name
    if not p.exists() or p.read_text() != text:
        p.write_text(text)


def main():
    BUILD.mkdir(exist_ok=True)
    funcs, syms = rows("functions.csv"), rows("symbols.csv")
    asm = ["\t.syntax unified\n\t.text\n"]
    order, objs, flags, seen = [], [], [], set()
    end = ROM_BASE
    for f in funcs:
        addr, size, name, opts = int(f["address"], 16), int(f["size"], 16), f["name"], f["options"].split()
        if addr != end:
            sys.exit(f"functions.csv: {name} starts at {addr:08X}, expected {end:08X}")
        if name in seen:
            sys.exit(f"functions.csv: {name} is there twice")
        seen.add(name)
        end = addr + size
        if f["lang"] == "c":
            obj = "build/" + f["file"][:-2] + ".o"
            if objs and objs[-1] == obj:
                continue
            if obj in objs:
                sys.exit(f"functions.csv: the functions of {f['file']} do not follow each other")
            objs.append(obj)
            order.append(f"\t\t{obj}(.text);")
            if "agbcc" in opts:
                flags.append(f"{obj}: CC1 := $(AGBCC)")
            if "no-interwork" in opts:
                flags.append(f"{obj}: INTERWORK := -mno-thumb-interwork")
            if "-O0" in opts:
                flags.append(f"{obj}: OPT := -O2 -O0")
        else:
            mode = ".arm" if "arm" in opts else ".thumb\n\t.thumb_func"
            asm.append(f'\t.section .text.{name},"ax",%progbits\n\t{mode}\n\t.global {name}\n\t.type {name}, %function\n{name}:\n'
                       f'\t.incbin "baserom.gba", {addr - ROM_BASE:#x}, {size:#x}\n')
            order.append(f"\t\tbuild/asm.o(.text.{name});")
    data = [(int(s["address"], 16), s["name"]) for s in syms]
    rom = sorted(x for x in data if end <= x[0] < ROM_END)
    fixed = [x for x in data if not end <= x[0] < ROM_END]
    out = ['\t.section .data,"aw",%progbits\n']
    if not rom or rom[0][0] != end:
        rom.insert(0, (end, "gRomData"))
    for i, (addr, name) in enumerate(rom):
        nxt = rom[i + 1][0] if i + 1 < len(rom) else ROM_END
        out.append(f"\t.global {name}\n{name}:\n" + (f'\t.incbin "baserom.gba", {addr - ROM_BASE:#x}, {nxt - addr:#x}\n' if nxt > addr else ""))
    ld = ["OUTPUT_ARCH(arm)", "ENTRY(rom_header)", "", "/* RAM variables */"]
    ld += [f"{name} = {addr:#010x};" for addr, name in fixed]
    ld += ["", "/* constant of Nintendo's sound library */", "gMaxLines = 0;", "", "SECTIONS", "{", f"\t.text {ROM_BASE:#x} :", "\t{"]
    ld += order + ["\t}", f"\t.data {end:#x} : {{ build/data.o(.data); }}",
                   "\t/* agbcc leaves unused constants there */", "\t/DISCARD/ : { *(*); }", "}"]
    write("asm.s", "\n".join(asm))
    write("data.s", "\n".join(out))
    write("layout.ld", "\n".join(ld) + "\n")
    write("flags.mk", "OBJS := \\\n" + " \\\n".join("\t" + o for o in objs) + "\n\n" + "\n".join(flags) + "\n")


main()
