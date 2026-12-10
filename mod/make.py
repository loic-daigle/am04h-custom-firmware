#!/usr/bin/env python3
"""make.py - build our code on top of a base image (v7e):  asset pack + compile + inject.

    python mod/make.py BASE_full.bin OUT_full.bin      (OUT_gp_cardvr_upgrade.bin is written too)

The UI scale comes from mod/src/theme.h (SC_NUM / SC_DEN), so the asset pack always matches."""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hooks  # noqa: E402


def scale():
    t = open(os.path.join(HERE, "src", "theme.h")).read()
    n = int(re.search(r"#define SC_NUM (\d+)", t).group(1))
    d = int(re.search(r"#define SC_DEN (\d+)", t).group(1))
    return n, d


def make(base, out, work=None):
    work = work or os.path.dirname(os.path.abspath(out))
    n, d = scale()
    pack = os.path.join(work, "modpack.bin")
    subprocess.run([sys.executable, os.path.join(HERE, "assetpack.py"), pack, str(n / d)], check=True)
    args = subprocess.run([sys.executable, os.path.join(HERE, "hooks.py")], check=True,
                          capture_output=True, text=True).stdout.splitlines()[-1].split()
    ver = open(os.path.join(HERE, "VERSION")).read().strip()       # shown on the boot screen
    args += ["-D", f'MOD_VERSION="{ver}"']
    for d in os.environ.get("MOD_DEFINES", "").split():   # e.g. MOD_DEFINES=DEBUG_OVERLAY
        args += ["-D", d]
    subprocess.run([sys.executable, os.path.join(HERE, "inject.py"), base, out,
                    *[os.path.join(HERE, "src", s) for s in hooks.SOURCES], *args, "--assets", pack],
                   check=True, stdout=subprocess.DEVNULL if "-q" in sys.argv else None)


if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if x != "-q"]
    make(a[0], a[1])
