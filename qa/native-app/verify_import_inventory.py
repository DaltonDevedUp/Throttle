"""Check normal and delayed import totals per DLL against LLVM for both known binaries."""
import json, subprocess, re
from pathlib import Path
from import_inventory import root, inventory
llvm=next((root/".runtime/armwine").glob("llvm-mingw-*/bin/llvm-readobj"))
for suffix in (".runtime/cpu/x64-standard.exe",".runtime/vscode-win-test/app/Code.exe"):
    path=root/suffix
    obj=subprocess.check_output([str(llvm),"--coff-imports",str(path)],text=True)
    counts={"ordinary":{},"delay":{}}
    for kind,body in re.findall(r"^(Import|DelayImport) \{\n(.*?)^\}",obj,re.M|re.S):
        name=re.search(r"^  Name: (.+)$",body,re.M)[1]
        counts["ordinary" if kind=="Import" else "delay"][name]=len(re.findall(r"^ +Symbol: ",body,re.M))
    fetched=inventory(path)
    assert counts=={k:{s:len(v) for s,v in fetched[k].items()} for k in counts}
    print(f"{path.name}: LLVM cross-check passed, {fetched['ordinary_count']} normal and {fetched['delay_count']} delayed symbols")
