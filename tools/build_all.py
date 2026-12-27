#!/usr/bin/env python3
"""Magmaz: test, skin, build and check everything with Akai's MPC Plugin SDK.

    python tools/build_all.py          DSP tests, native build, 3D skin, logo check, Sounds tile,
                                       native + arm32 + arm64 + validate, host_sim, preset report,
                                       SDK previews, zip
    python tools/build_all.py test     DSP tests only

The panel plates in tools/chassis/ are baked once with Blender (tools/panel_paint.py, then
tools/render_plates.py -- --page ALL); this normal build never runs Blender.
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
PROJ = HERE.parent
SDK = Path(os.environ.get("MPC_SDK") or PROJ.parents[1]).resolve()
HAND = Path(os.environ.get("GC_HANDBOOK") or (SDK / "plugins" / "GreasyCratez-Handbook"))
NAME = "Magmaz"
SLUG = "magmaz"


def step(title, cmd, cwd=None):
    print("== " + title, flush=True)
    r = subprocess.call([str(x) for x in cmd], cwd=str(cwd) if cwd else None)
    if r != 0:
        sys.exit("FAILED: " + title)


def main():
    if not (SDK / "tools" / "build.py").is_file():
        sys.exit("No MPC Plugin SDK at %s: put this folder in <sdk>/plugins/ or set MPC_SDK." % SDK)
    tests = [sys.executable, HERE / "run_tests.py"]
    if len(sys.argv) > 1 and sys.argv[1] == "test":
        step("tests", tests)
        return

    (PROJ / "build").mkdir(exist_ok=True)
    print("== tests (in the background, while the libraries build)", flush=True)
    log = open(PROJ / "build" / "tests.log", "w+", encoding="utf-8")
    running = subprocess.Popen([str(x) for x in tests], stdout=log, stderr=log)

    build = [sys.executable, SDK / "tools" / "build.py", PROJ]
    # 1. Native build first so build/params.json is current for the skin
    shutil.rmtree(PROJ / "skins", ignore_errors=True)
    step("native build (parameter list)", build + ["--target", "native"])

    # Saved projects: every state, program and knob of 0.1.0 must still read the same, with the sequencer Off
    step("projects of 0.1.0 open unchanged", [sys.executable, PROJ / "tests" / "compat.py"])

    # 2. Generate skins/ (TUI.json, Q-Links.json, live PNGs) and offline previews
    step("skin (live parts on 3D plates)", [
        sys.executable, HERE / "make_skin.py",
        PROJ / "build" / "params.json",
        PROJ / "skins",
        "--preview", PROJ / "docs" / "skin-preview",
    ])

    # 3. Verify Greasy.wtf logo mark (no typed brand text)
    logo_check = HAND / "tools" / "logo_check.py"
    if logo_check.is_file():
        step("logo check", [sys.executable, logo_check, PROJ])

    # 4. Sounds mode tile + Track Edit icon
    step("Sounds mode tile + Track Edit icon", [
        sys.executable, SDK / "tools" / "make_tile.py", PROJ,
        "--background", PROJ / "build" / "tile_art.png",
        "--dim", "0.14", "--blur", "0", "--accent", "#ff762a",
        "--preview", PROJ / "build" / "tile-grid.png",
    ])

    # 5. Full standalone build (native + arm32 + arm64 + MPE page + validate)
    step("native + arm32 + arm64, validate", build)

    ext = ".dll" if os.name == "nt" else (".dylib" if sys.platform == "darwin" else ".so")
    host = SDK / ".sdk-tools" / ("host_sim" + (".exe" if os.name == "nt" else ""))
    step("host_sim (the MPC host's load sequence)", [
        host, PROJ / "build" / "native" / (SLUG + ext), "test",
        "--wav", PROJ / "build" / "test.wav", "--notes", "48,55,60,64",
    ])
    check = SDK / ".sdk-tools" / ("preset_report_check.exe" if os.name == "nt" else "preset_report_check")
    if check.is_file():
        step("preset report (knobs follow a program pick)", [
            check, PROJ / "build" / "native" / (SLUG + ext),
        ])

    # 6. SDK preview render of every TUI page (including MPE)
    step("SDK preview_ui", [sys.executable, SDK / "tools" / "preview_ui.py", PROJ])
    sdk_prev = PROJ / "docs" / "skin-preview" / "sdk"
    shutil.rmtree(sdk_prev, ignore_errors=True)
    sdk_prev.mkdir(parents=True, exist_ok=True)
    for p in (PROJ / "build" / "preview").glob("TUI*.png"):
        shutil.copy(p, sdk_prev / p.name)

    code = running.wait()
    log.seek(0)
    print("== tests\n" + log.read(), flush=True)
    log.close()
    if code:
        sys.exit("FAILED: tests")

    shutil.rmtree(PROJ / "dist", ignore_errors=True)
    step("package (dist/)", [sys.executable, SDK / "tools" / "package.py", PROJ, "--out", PROJ / "dist"])
    print("\nOutput: " + str(PROJ / "build" / ("GreasyCratez - VST - " + NAME)))


if __name__ == "__main__":
    main()
