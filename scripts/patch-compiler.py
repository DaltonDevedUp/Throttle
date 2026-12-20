from pathlib import Path
import sys
root=Path(sys.argv[1])
p=Path('dlls/d3dcompiler_43/compiler.c')
s=p.read_text()
include=p.with_name('throttle-cache.h')
include.write_bytes((root/'patches/throttle-cache.h').read_bytes())
if 'throttle-cache.h' not in s:
    start=s.index('HRESULT WINAPI D3DCompile(')
    end=s.index('    return D3DCompile2(',start)
    s=s[:start]+'''#if D3D_COMPILER_VERSION == 47
#include "throttle-cache.h"
#endif
'''+s[start:end]+'''#if D3D_COMPILER_VERSION == 47
    if (!filename && !defines && !include && entrypoint && !strcmp(entrypoint,"main")
        && !eflags && shader && error_messages && shader!=error_messages && !(sflags & ~D3DCOMPILE_OPTIMIZATION_LEVEL2))
    {
        struct shader_slot slot;
        if (identify_shader(&slot,data,data_size,target,sflags))
        {
            HRESULT hr;
            *error_messages=NULL;
            if (load_shader(&slot,shader))
            {
                TRACE("Throttle HLSL hit %s.\\n",slot.path);
                return S_OK;
            }
            hr=D3DCompile2(data,data_size,filename,defines,include,entrypoint,target,sflags,
                    eflags,0,NULL,0,shader,error_messages);
            if (hr==S_OK && *shader && !*error_messages) save_shader(&slot,*shader);
            return hr;
        }
    }
#endif
'''+s[end:]
    p.write_text(s)
m=Path('dlls/d3dcompiler_47/Makefile.in')
if 'wined3d bcrypt' not in m.read_text():
    m.write_text(m.read_text().replace('IMPORTS   = wined3d','IMPORTS   = wined3d bcrypt'))
