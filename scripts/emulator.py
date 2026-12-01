#!/usr/bin/env python3
"""Desktop emulator: the multimeter and scope screens through the firmware's real views in an X11
window (tools/emulator/main.cpp). Needs gcc, g++ and libX11, nothing else; LVGL, the fonts, ArduinoJson
and CMSIS-DSP come from vendor/ and src/ as in scripts/test_ui_screens.py.

  python3 scripts/emulator.py                           # build and open the window
  python3 scripts/emulator.py --dump-theme my.json      # write the stock theme.json to start from
  python3 scripts/emulator.py --theme my.json           # use my.json, reloaded every time it is saved
  python3 scripts/emulator.py --script m,h --shot a.png # headless: apply keys, write the screen, no window

Keys: m scope/meter, F1-F4 (or 1-4) meter function, Up/Down value (scope: CH1 frequency), o OL,
h HOLD, d meter display, f digits face, b bar graph, a statistics (both off: large reading),
l language, t reload theme, s screenshot (build/emulator/shots), q quit.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import cmsis_dsp  # noqa: E402
import ui_sources  # noqa: E402

BUILD = ROOT / "build/emulator"
FLAGS = ["-O1", "-g", "-DLV_CONF_INCLUDE_SIMPLE=1", "-DOPENOSC_BOARD=703", "-DOPENOSC_TEXT_DIAGNOSTICS=1",
         "-Itest/support", "-Ivendor/lvgl", "-Iinclude", "-Ivendor/arduinojson/src", f"-I{cmsis_dsp.INCLUDE}",
         "-Ivendor/cmsis", *[f"-D{d}" for d in cmsis_dsp.DEFINES]]
CC = ["gcc", "-std=c99", *FLAGS]
CXX = ["g++", "-std=c++17", "-Wall", "-Wextra", *FLAGS]

# theme.json: the firmware's parser, encoder and migration, and the JSON helpers they use.
THEME = ["src/settings/theme_parser.cpp", "src/settings/theme_json.cpp", "src/settings/theme_migration.cpp",
         "src/settings/json_workspace.cpp", "src/settings/json_input.cpp", "src/settings/plot_json.cpp",
         "src/settings/plot_parser.cpp"]


def compile_one(command, source):
    """One object, rebuilt when the source, a header it includes (its -MMD file) or the command changed."""
    source = Path(source) if Path(source).is_absolute() else ROOT / source
    output = BUILD / "objects" / source.relative_to(ROOT).with_suffix(".o")
    depends, stamp = output.with_suffix(".d"), output.with_suffix(".cmd")
    digest = hashlib.sha256("\0".join(command).encode()).hexdigest()
    if output.exists() and depends.exists() and stamp.exists() and stamp.read_text() == digest:
        built = output.stat().st_mtime
        inputs = depends.read_text().replace("\\\n", " ").split(":", 1)[1].split()
        if all((ROOT / i).exists() and (ROOT / i).stat().st_mtime <= built for i in inputs):
            return output
    output.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([*command, "-MMD", "-MF", str(depends), "-c", str(source), "-o", str(output)], cwd=ROOT, check=True)
    stamp.write_text(digest)
    return output


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--theme", help="theme.json to use; reloaded whenever the file is saved")
    parser.add_argument("--dump-theme", help="write the stock theme.json to this path and exit")
    parser.add_argument("--script", help="comma-separated keys to apply headless")
    parser.add_argument("--shot", help="write the screen to this PNG after --script, without a window")
    args = parser.parse_args(argv)
    c_sources = ui_sources.lvgl(ROOT) + list(cmsis_dsp.SOURCES)
    cpp_sources = ([ROOT / "tools/emulator/main.cpp"] + ui_sources.ui(ROOT) + ui_sources.COMMON + ui_sources.RESULTS
                   + [s for s in THEME if s not in ui_sources.COMMON])
    with ThreadPoolExecutor() as pool:
        objects = list(pool.map(lambda s: compile_one(CC, s), c_sources))
        objects += list(pool.map(lambda s: compile_one(CXX, s), cpp_sources))
    binary = BUILD / "emulator"
    subprocess.run([*CXX, *map(str, objects), "-lX11", "-lm", "-o", str(binary)], cwd=ROOT, check=True)
    shots = BUILD / "shots"
    shots.mkdir(parents=True, exist_ok=True)
    command = [str(binary), "--shots", str(shots)]
    if args.dump_theme:
        command += ["--dump-theme", str(Path(args.dump_theme).resolve())]
    if args.theme:
        command += ["--theme", str(Path(args.theme).resolve())]
    if args.shot:
        command += ["--script", args.script or "", "--shot", str(Path(args.shot).resolve())]
    return subprocess.run(command, cwd=ROOT).returncode


if __name__ == "__main__":
    sys.exit(main())
