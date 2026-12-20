"""Apply the independent owned TLS tester against the approved scratch bridge."""
import argparse,importlib.util,json,shutil,sys,tempfile
from pathlib import Path
from verify import ROOT,BUILD,clone,disk,digest,require,scratch,REFERENCE_HASH
def main():
    ap=argparse.ArgumentParser(); ap.add_argument("--dll",type=Path); ap.add_argument("--dll-sha256",default=REFERENCE_HASH); a=ap.parse_args()
    v=importlib.util.spec_from_file_location('tls_regression_impl',ROOT/'qa/tls/verify.py')
    t=importlib.util.module_from_spec(v); v.loader.exec_module(t)
    with tempfile.TemporaryDirectory(prefix='throttle-gui-v2-tls-') as td:
        d=Path(td); disk(d); build=d/'build'; clone(BUILD,build)
        for src in BUILD.parent.glob('wine-macos-arm64-*'):
            if src.is_dir(): (d/src.name).symlink_to(src)
        dll=scratch(a.dll,a.dll_sha256)
        target=build/'dlls/xtajit64/aarch64-windows/xtajit64.dll'
        require(target.resolve().is_relative_to(build.resolve()),'outside clone'); shutil.copyfile(dll,target)
        t.STAGE=d; t.BUILD=build; t.LOADER=build/'loader/wine'
        t.FIX=ROOT/'cpu/tls-fixture-v2/tls-check.exe'; t.SHA='ba5673b6a282f91c5f82c3a60b45ed7e588b4329c31f1f19c751ad0144bab509'; t.MARKER=23
        disk(d); result=t.run('positive'); print(json.dumps(result,indent=2)); return result['pass_test']
if __name__=='__main__':sys.exit(0 if main() else 1)
