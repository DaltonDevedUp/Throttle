"""Opt the private Wine build's win32u font module into a locally built ARM64 FreeType.
Only substitute compiler feature flags for freetype.c; leave global config and
other Wine objects untouched. The original isolated runtime .so is preserved."""
from pathlib import Path
import os,sys,subprocess,shlex,shutil
r=Path(__file__).resolve().parents[2]; st=r/'.runtime/ec-darwin-r1'; b=st/'build'; work=st/'private/font-build'; ft=work/'ft'
lib=ft/'lib/libfreetype.dylib'; assert lib.is_file()
assert subprocess.check_output(['lipo','-archs',lib],text=True).strip()=='arm64'
def extract(target,when,match):
 lines=subprocess.check_output(['make','-n','-W',str(when),target],cwd=b,text=True).replace('\\\n',' ').splitlines()
 hits=[shlex.split(l) for l in lines if match in l and l.startswith('/usr/bin/clang ')]
 assert len(hits)==1,(target,lines[-4:])
 return hits[0]
obj='dlls/win32u/freetype.o'; target='dlls/win32u/win32u.so'
src='../'+next(st.glob('wine-macos-arm64-*')).name+'/dlls/win32u/freetype.c'
cmd=extract(obj,src,'-o '+obj+' ');cmd[cmd.index('-o')+1]=str(work/'freetype.o');cmd += ['-I'+str(ft/'include/freetype2'),'-DHAVE_FT2BUILD_H=1','-DSONAME_LIBFREETYPE="'+str(lib)+'"']
subprocess.run(cmd,cwd=b,check=True)
cmd=extract(target,obj,'-o '+target+' ');cmd[cmd.index('-o')+1]=str(work/'win32u.so');cmd[cmd.index(obj)]=str(work/'freetype.o');subprocess.run(cmd,cwd=b,check=True)
if not (work/'win32u-before.so').exists():shutil.copy2(b/target,work/'win32u-before.so')
shutil.copy2(work/'win32u.so',work/'win32u-staged.so');os.replace(work/'win32u-staged.so',b/target)
