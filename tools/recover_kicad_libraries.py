"""Recover project-local libraries from saved design caches without saving the PCB.

Run with KiCad's Python (pcbnew module), from any directory.
Generated libraries are recovered design data, not newly certified footprints.
"""
import hashlib
import json
import argparse
from pathlib import Path
import re

import pcbnew

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--write-missing", action="store_true",
                    help="Create missing recovered files only; never overwrite different existing files")
args = parser.parse_args()

root = Path(__file__).resolve().parents[1]
electronics = root / "hardware/electronics"


def children(text):
    depth, quoted, escaped, start = 0, False, False, None
    for i, c in enumerate(text):
        if quoted:
            if escaped:
                escaped = False
            elif c == "\\":
                escaped = True
            elif c == '"':
                quoted = False
        elif c == '"':
            quoted = True
        elif c == "(":
            if depth == 1:
                start = i
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 1 and start is not None:
                yield text[start:i + 1]
                start = None
    assert depth == 0 and not quoted, "Unbalanced KiCad S-expression"


def pad_signature(footprint):
    return sorted((p.GetNumber(), p.GetPosition().x, p.GetPosition().y,
                   p.GetSize().x, p.GetSize().y, int(p.GetShape()),
                   round(p.GetOrientationDegrees(), 5)) for p in footprint.Pads())


before = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
          for p in electronics.iterdir() if p.suffix in (".kicad_pcb", ".kicad_sch")}
board = pcbnew.LoadBoard(str(electronics / "nordic.kicad_pcb"))
plugin = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)
custom = {"MDBT53", "footprints_TPS61023", "footprints_NPM1300", "footprints_BMI270"}
recovered = []
for footprint in board.GetFootprints():
    fid = footprint.GetFPIDAsString()
    library, name = fid.split(":", 1)
    if library not in custom:
        continue
    destination = electronics / (library + ".pretty")
    # All recovered libraries use the usual component-side view and origin.
    # KiCad, not hand-edited coordinates, performs the back/front conversion.
    footprint.SetLayerAndFlip(pcbnew.F_Cu)
    footprint.SetOrientationDegrees(0)
    footprint.SetPosition(pcbnew.VECTOR2I(0, 0))
    footprint.SetLocked(False)
    footprint.SetReference("REF**")
    expected = pad_signature(footprint)
    if not (destination / (name + ".kicad_mod")).exists():
        if not args.write_missing:
            raise SystemExit("Missing footprint; use --write-missing to create it: " + fid)
        destination.mkdir(exist_ok=True)
        plugin.FootprintSave(str(destination), footprint)
    loaded = plugin.FootprintLoad(str(destination), name)
    assert loaded and pad_signature(loaded) == expected, "Pad round trip failed: " + fid
    recovered.append({"id": fid, "pads": len(expected), "source": "nordic.kicad_pcb"})
assert {r["id"].split(":")[0] for r in recovered} == custom

symbols = {}
footprint_defaults = {"TPS61023DRLR": "footprints_TPS61023:DRL0006A",
                      "NPM1300-QEAA-R7": "footprints_NPM1300:QFN32_5X5_NOR",
                      "BMI270": "footprints_BMI270:BMI270_BOS"}
for schematic in ("nordic.kicad_sch", "top.kicad_sch"):
    text = (electronics / schematic).read_text()
    cache = next(block for block in children(text) if block.startswith("(lib_symbols"))
    for symbol in children(cache):
        match = re.match(r'\(symbol "([^":]+):([^"/]+)"', symbol)
        if not match or not match[1].startswith("2026-"):
            continue
        library, name = match.groups()
        symbol = symbol.replace(match[0], '(symbol "' + name + '"', 1)
        symbol = re.sub(r'\(property "Footprint" "[^"]*"',
                        '(property "Footprint" "' + footprint_defaults[name] + '"', symbol, count=1)
        symbols.setdefault(library, {})[name] = symbol
for library, entries in symbols.items():
    text = '(kicad_symbol_lib (version 20251024) (generator "case_library_recovery")\n'
    text += "\n".join(entries.values()) + "\n)\n"
    destination = electronics / (library + ".kicad_sym")
    if destination.exists() and destination.read_text() != text:
        raise SystemExit("Refusing to overwrite a different existing library: " + str(destination))
    if not destination.exists():
        if not args.write_missing:
            raise SystemExit("Missing symbol library; use --write-missing to create it: " + library)
        destination.write_text(text)

after = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
         for p in electronics.iterdir() if p.suffix in (".kicad_pcb", ".kicad_sch")}
assert before == after, "Source design changed unexpectedly"
print(json.dumps({"kicad": pcbnew.GetBuildVersion(), "footprints": recovered,
                  "symbol_libraries": {k: list(v) for k, v in symbols.items()},
                  "source_design_sha256": before}, indent=2))
