"""Diagnose one private ARM64 Wine + Windows VS Code package. Never report a GUI PASS automatically."""
from pathlib import Path
import argparse, json, os, re, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[2]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('trial',type=Path,help='existing independent, disposable test directory within the local VS Code QA workspace')
    a=p.parse_args(); trial=a.trial.resolve()
    base=(ROOT/'.runtime/vscode-win-test').resolve()
    if trial.parent!=base or not trial.name.startswith('verification.'): p.error('not a private verification trial')
    loader=ROOT/'.runtime/ec-darwin-r1/build/loader/wine'
    if subprocess.check_output(['/usr/bin/lipo','-archs',loader],text=True).strip()!='arm64': p.error('loader must be pure ARM64')
    code=trial/'app/Code.exe'; prefix=trial/'prefix'
    if not (trial/'app/data').is_dir() or not (prefix/'drive_c').is_dir() or not code.is_file(): p.error('trial not prepared')
    log=Path(tempfile.mkdtemp(prefix='attempt.',dir=trial))
    env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','DYLD_'))}
    env.update(WINEPREFIX=str(prefix),WINEARM64ECEMU='1',WINEDEBUG='-all,err+all,+loaddll')
    with (log/'stdout').open('wb') as out,(log/'stderr').open('wb') as err:
        windows_code='Z:'+str(code).replace('/',chr(92))
        child=subprocess.Popen([str(loader),windows_code,'--new-window',r'C:\throttle-native-test.txt'],env=env,stdout=out,stderr=err)
        try: ret=child.wait(25)
        except subprocess.TimeoutExpired: ret=None
    txt=(log/'stderr').read_text(errors='replace')
    result={'host_pid':child.pid,'exit':ret,'log_directory':str(log.relative_to(ROOT)),'missing_dlls_including_importers':sorted(set(re.findall(r'Library ([^ ]+) .*? not found',txt,re.I))),'loader_status':re.findall(r'failed, status ([0-9a-f]+)',txt),'retained_live_child_for_manual_verification':ret is None,'gui_verified':False,'edit_save_verified':False,'translator_for_editor_verified':False}
    result['custom_translator_callbacks']=re.findall(r'Throttle ExitToX64 x9=([0-9a-fA-F]+)',txt)
    result['custom_translator_rejections']=re.findall(r'Throttle fixture dispatch stopped, status (0x[0-9a-fA-F]+)',txt)
    result['unresolved_forwarded_exports']=sorted(set(re.findall(r"module not found for forward '([^']+)'",txt)))
    (log/'result.json').write_text(json.dumps(result,indent=2)+'\n'); print(json.dumps(result))
if __name__=='__main__': main()
