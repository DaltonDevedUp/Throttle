"""Build a private USER32 using normal eager linkage for its real IMM32 dependency.
Keep stock binaries intact. Wine's unresolved LLVM ARM64EC delay thunks otherwise
contain x64 helper instructions before genuine IMM32 APIs can be reached.
"""
from pathlib import Path
import os,subprocess,shlex
root=Path(__file__).resolve().parents[2]
stage=root/'.runtime/ec-darwin-r1'; build=stage/'build'
env=dict(os.environ,PATH=str(next((root/'.runtime/armwine').glob('llvm-mingw-*/bin')))+':'+os.environ['PATH'])
target='dlls/user32/aarch64-windows/user32.dll'
line=subprocess.check_output(['make','-n','-W','dlls/user32/arm64ec-windows/edit.o',target],cwd=build,env=env,text=True).replace('\\\n',' ')
cmd=shlex.split(line)
assert cmd[:3]==['tools/winegcc/winegcc','-o',target] and cmd.count('-Wl,-delayload,imm32.dll')==1 and 'dlls/imm32/aarch64-windows/libimm32.a' in cmd
cmd.remove('-Wl,-delayload,imm32.dll')
out=stage/'private/gui-eager/user32.dll';out.parent.mkdir(parents=True,exist_ok=True);cmd[2]=str(out)
subprocess.run(cmd,cwd=build,env=env,check=True)
print(out)
# Builtin search uses the isolated build tree ahead of the prefix. Replace only
# that private module, retaining the original for regression/rollback.
import shutil
before=out.with_name('user32-before.dll')
if not before.exists():shutil.copy2(build/target,before)
staged=out.with_name('user32-staged.dll')
shutil.copy2(out,staged);os.replace(staged,build/target)
