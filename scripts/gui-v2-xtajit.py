"""Build the owned GUI bridge DLL without changing Wine's build or prefix."""
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / ".runtime/ec-darwin-r1"
SOURCE_GLOB = "wine-macos-arm64-*/dlls/xtajit64/cpu.c"
BUILD = STAGE / "build"
OBJECT = "dlls/xtajit64/arm64ec-windows/cpu.o"
DLL = "dlls/xtajit64/aarch64-windows/xtajit64.dll"
RESERVE = 4 * 1024**3


def check_space(path):
    if shutil.disk_usage(path).free < RESERVE:
        raise SystemExit(f"4 GiB free space required on {path}")


def main():
    if len(sys.argv) != 1:
        raise SystemExit("Usage: python3 scripts/gui-v2-xtajit.py")
    sources = sorted(STAGE.glob(SOURCE_GLOB))
    if len(sources) > 1:
        raise SystemExit("Ambiguous Wine source trees; expected exactly one staged baseline")
    if not sources or not (BUILD / "Makefile").is_file():
        raise SystemExit("Prepare the private Darwin EC Wine baseline first")
    check_space(STAGE)
    check_space(Path(tempfile.gettempdir()))
    source_arg = "../" + sources[0].relative_to(STAGE).as_posix()
    compiler = "arm64ec-w64-mingw32-clang"
    env = dict(os.environ)
    toolchain = ROOT / ".runtime/armwine/llvm-mingw-20261215-ucrt-macos-universal/bin"
    if not (toolchain / compiler).is_file():
        raise SystemExit(f"Missing private compiler: {toolchain / compiler}")
    env["PATH"] = f"{toolchain}:/usr/bin:/bin"
    plan = subprocess.check_output(
        ["/usr/bin/make", "-n", "-W", source_arg, DLL], cwd=BUILD, env=env, text=True
    )
    commands = [shlex.split(line) for line in plan.replace("\\\n", " ").splitlines() if line.strip()]
    if (len(commands) != 2 or commands[0][:4] != [compiler, "-c", "-o", OBJECT]
            or commands[0].count(source_arg) != 1
            or commands[1][:3] != ["tools/winegcc/winegcc", "-o", DLL]
            or commands[1].count(OBJECT) != 1):
        raise SystemExit("Unexpected Wine build plan; no commands executed")
    scratch = Path(tempfile.mkdtemp(prefix="gui-v2-xtajit-", dir=STAGE))
    try:
        replacements = {source_arg: str(scratch / "cpu.c"), OBJECT: str(scratch / "cpu.o"),
                        DLL: str(scratch / "xtajit64.dll")}
        subprocess.run(
            [sys.executable, ROOT / "cpu/arm64ec/make_xtajit.py", STAGE / "stock-xtajit64.c",
             replacements[source_arg], ROOT / ".runtime/arm64ec-jit/profiles.inc"], check=True
        )
        env["TMPDIR"] = str(scratch)
        for command in commands:
            check_space(scratch)
            subprocess.run([replacements.get(arg, arg) for arg in command],
                           cwd=BUILD, env=env, check=True, stdout=sys.stderr)
        check_space(scratch)
        result = Path(replacements[DLL])
        if not result.is_file() or not result.stat().st_size:
            raise SystemExit("Linker did not emit the scratch DLL")
    except BaseException:
        shutil.rmtree(scratch)
        raise
    print(result)


if __name__ == "__main__":
    main()
