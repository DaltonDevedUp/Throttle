from pathlib import Path
import tempfile,shutil,os,subprocess,time
p=Path.cwd();b=p/'.runtime/ec-darwin-r1/build';st=b.parent;t=Path(tempfile.mkdtemp(prefix='throttle-trace-'));pr=t/'prefix';subprocess.run(['cp','-cR',p/'.runtime/vscode-win-test/verification.Jy81KO/prefix',pr],check=True);s=pr/'drive_c/windows/system32'
for a,d in [('dlls/winemac.drv','winemac.drv'),('dlls/xtajit64','xtajit64.dll'),('dlls/imm32','imm32.dll'),('dlls/shlwapi','shlwapi.dll'),('dlls/shcore','shcore.dll'),('dlls/shell32','shell32.dll'),('programs/explorer','explorer.exe')]:shutil.copyfile(b/a/'aarch64-windows'/d,s/d)
shutil.copyfile(st/"private/gui-eager/user32.dll",s/"user32.dll")
fonts=pr/"drive_c/windows/fonts"; fonts.mkdir(exist_ok=True)
for font in next(st.glob("wine-macos-arm64-*")).joinpath("fonts").glob("*.ttf"): shutil.copyfile(font,fonts/font.name)
env=dict(os.environ,WINEPREFIX=str(pr),WINEDEBUG='-all,err+all,+explorer,+macdrv,+loaddll,+seh,+module',WINEARM64ECEMU='1')
with open(st/'gui-trace-font.log','wb') as f:
 proc=subprocess.Popen([b/'loader/wine',p/'cpu/gui-fixture/editor.exe'],env=env,stdout=f,stderr=f)
 try:
  proc.wait(timeout=15)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=3)
subprocess.run([b/'server/wineserver','-k'],env=env,timeout=6)
print(proc.returncode,repr((pr/'drive_c/ThrottleGuiFixtureOutput.txt').read_bytes()) if (pr/'drive_c/ThrottleGuiFixtureOutput.txt').is_file() else None);shutil.rmtree(t)
