#!/usr/bin/env python3
"""Builds and runs tests/*.cpp with the SDK's zig (native). Exit code = the test's."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
TESTS = ["dsp_test", "plugin_test", "seq_test"]
GROUPS = ["voices", "sound", "chars", "safety", "programs"]   # independent: run side by side; "speed" runs alone


def compiler():
    if os.environ.get("ZIG"):
        return [os.environ["ZIG"], "c++"]
    for py in (os.path.join(SDK, ".sdk-tools", "zigenv", "Scripts", "python.exe"),
               os.path.join(SDK, ".sdk-tools", "zigenv", "bin", "python")):
        if os.path.isfile(py):
            return [py, "-m", "ziglang", "c++"]
    sys.exit("No zig in %s/.sdk-tools." % SDK)


def main():
    cxx = compiler()
    os.makedirs(os.path.join(PROJ, "build"), exist_ok=True)
    # the two programs compile side by side, then every group runs side by side, then the speed figure alone
    exes, comp = {}, []
    for name in TESTS:
        exes[name] = os.path.join(PROJ, "build", name + (".exe" if os.name == "nt" else ""))
        warn = ["-Wno-macro-redefined"] if name != "dsp_test" else ["-Wall", "-Wextra", "-Wshadow", "-Werror"]
        comp.append(subprocess.Popen(cxx + ["-std=c++17", "-O2"] + warn +
                                     ["-I" + os.path.join(PROJ, "src"), "-isystem", os.path.join(SDK, "framework"),
                                      os.path.join(PROJ, "tests", name + ".cpp"), "-o", exes[name]]))
    if any([c.wait() for c in comp]):
        sys.exit("The tests do not compile.")
    cmds = [[exes["dsp_test"], g] for g in GROUPS] + [[exes["plugin_test"]], [exes["seq_test"]]]
    jobs = [subprocess.Popen(c, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for c in cmds]
    bad = 0
    for j in jobs:
        print(j.communicate()[0], end="", flush=True)
        bad |= j.returncode
    bad |= subprocess.call([exes["dsp_test"], "speed"])
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()
