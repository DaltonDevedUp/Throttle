"""Independent bounded startup CALL oracle; never certifies guest application exit."""
from pathlib import Path
import hashlib,json,os,re,shutil,signal,struct,subprocess as sp,sys,tempfile,time
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'i386-direct'))
from check import B,PE,PIN,RUNTIME,HASH,guard,cpu_of
from step_oracle import base_of,extract
MODULE=RUNTIME/'owned-wow32-probe/continue/xtajit.dll'
NTDLL=B/'dlls/ntdll/i386-windows/ntdll.dll'
def need(b,why):
    if not b: raise ValueError(why)
def oracle(log):
    _,base=base_of(log)
    raw=NTDLL.read_bytes()
    fmt=r'THROTTLE_WOW32_RUN:state n=(\d+) ip=(\w{8}) sp=(\w{8}) bp=(\w{8}) ax=(\w{8}) si=(\w{8}) flags=(\w{8}) byte=(\w{2})'
    rows=[(int(a),*(int(x,16) for x in rest)) for a,*rest in re.findall(fmt,log)]
    call_rva=0x4de79; data=extract(raw,call_rva,5); need(data[0]==0xe8,'not near call')
    src=base+call_rva; dst=src+5+struct.unpack('<i',data[1:])[0]; after=src+5
    k=next((i for i,r in enumerate(rows) if r[1]==src),-1)
    need(k>=0 and len(rows)>k+2,'missing guest call or callee steps')
    pre,post,post2=rows[k:k+3]
    need(pre[0]==9 and pre[-1]==0xe8,'unexpected first call')
    need(post[0]==pre[0]+1 and post[1]==dst and post[2]==pre[2]-4 and pre[3:7]==post[3:7],'invalid call state')
    need(post[-1]==extract(raw,dst-base,1)[0] and post2[1]==dst+2 and post2[-1]==0x55,'callee not executed')
    m=re.search(r'THROTTLE_WOW32_RUN:call src=(\w{8}) dst=(\w{8}) sp=(\w{8}) stacked=(\w{8})',log)
    need(m and tuple(int(x,16) for x in m.groups())==(src,dst,post[2],after),'unproven saved return address')
    need(rows[0][0]==0 and rows[0][1]==base+0x4de60,'bad starting point')
    for i,r in enumerate(rows):
        need(r[0]==i and extract(raw,r[1]-base,1)[0]==r[-1],'nonsequential state or instruction mismatch')
    stop=re.search(r'THROTTLE_WOW32_RUN:stop n=(\d+) ip=([0-9a-f]{8}) status=(-?\d+)',log)
    budget=re.search(r'THROTTLE_WOW32_RUN:budget-stop n=(\d+) ip=([0-9a-f]{8})',log)
    gate=re.search(r'THROTTLE_WOW32_RUN:gateway-stop n=(\d+) ip=([0-9a-f]{8}) kind=([a-zA-Z0-9_-]+) id=([0-9a-f]{8}) sp=([0-9a-f]{8})',log)
    returns=[]
    for m in re.finditer(r'THROTTLE_WOW32_RUN:gateway-return n=(\d+) id=([0-9a-f]{8}) result=([0-9a-f]{8}) ip=([0-9a-f]{8}) sp=([0-9a-f]{8})',log):
        n=int(m[1]);svc,rc,ip,sp=(int(m[i],16) for i in range(2,6))
        need(4<=n<len(rows)-1 and svc==0x18,'unknown returned service')
        a,b=rows[n:n+2]; need(a[1:3]==(ip,sp) and a[4]==rc and ip==base+0x4c41c and a[-1]==0xc2,'wrong service return')
        need([r[1]-base for r in rows[n-4:n]]==[0x4c410,0x4c415,0x4c41a,0x4d370] and rows[n-1][2]+4==sp,'wrong service caller')
        need(extract(raw,ip-base,3)==bytes.fromhex('c21800') and b[2]==sp+28,'stdcall cleanup mismatch')
        lines=log[:m.start()].rsplit('THROTTLE_WOW32_RUN:allocation-args ',1)[-1]
        request=re.match(r'handle=ffffffff baseptr=([0-9a-f]{8}) base=([0-9a-f]{8}) zerobits=00000000 sizeptr=([0-9a-f]{8}) size=([0-9a-f]{8}) type=([0-9a-f]{8}) protect=00000004',lines)
        observed=re.search(r'THROTTLE_WOW32_RUN:ntalloc-wine status=([0-9a-f]{8}) base=([0-9a-f]{8}) size=([0-9a-f]{8}) type=([0-9a-f]{8})',lines)
        need(request and observed and int(observed[1],16)==rc and request[5]==observed[4],'missing or incorrect service result')
        ret_base=int(observed[2],16); size=int(observed[3],16)
        need(rc==0 and ret_base>=65536 and size>=int(request[4],16),'unsuccessful allocation')
        mapping=re.search(r'THROTTLE_WOW32_RUN:ntalloc-mapped host=([0-9a-fA-F]{16}) allocation=([0-9a-fA-F]{16}) state=([0-9a-f]{8}) protect=([0-9a-f]{8}) region=(\d+)',lines)
        observed_map=None
        if mapping:
            host,allocation,state,prot=(int(mapping[i],16) for i in range(1,5));region=int(mapping[5])
            reserve=int(request[5],16)==0x2000
            need(host==allocation==(1<<40)+ret_base and region>=size and state==(0x2000 if reserve else 0x1000) and (reserve or prot==4),'backing mapping mismatch')
            observed_map=dict(host=hex(host),region=region,state=hex(state),protect=hex(prot))
        if int(request[5],16)==0x1000:
            req_base=int(request[2],16)
            if req_base:
                need(observed_map and req_base==ret_base and any(r['type']=='0x2000' and r['base']==hex(ret_base) and r['size']>=size and r['backing'] for r in returns),'commit missing verified reserve')
            else:
                slot=int(request[1],16)
                need(observed_map and int(request[4],16)==0x50a0 and size==0x6000 and rows[n-5][1]==base+0x21a05 and b[1]==base+0x21a0a and any(r['type']=='0x1000' and r['size']==0x10000 and r['backing'] and slot-int(r['base'],16)==0x460 and ret_base>=int(r['base'],16)+r['size'] for r in returns),'unverified null-base heap allocation')
        returns.append(dict(backing=observed_map,n=n,service='NtAllocateVirtualMemory',base=hex(ret_base),size=size,type=hex(int(request[5],16)),returned_via_guest_ret24=True))
    need(sum(r[1]==base+0x4c41c for r in rows)==len(returns),'unverified allocation stub return')
    gateway={}
    if gate:
        trace_bop=re.search(r'BTCpuProcessInit bop=[0-9A-Fa-f]+ guest=([0-9a-f]{8})',log)
        need(trace_bop and int(gate[2],16)==int(trace_bop[1],16)+(2 if gate[3]=='unix' else 0),'not observed BOP')
        gateway=dict(kind=gate[3],id=hex(int(gate[4],16)),dispatched=False)
        if int(gate[4],16)==0x18 and int(gate[1])==420:
            stub=extract(raw,0x4c410,15)
            need(stub[:6]==bytes.fromhex('b818000000ba') and stub[10:]==bytes.fromhex('ffd2c21800'),'allocation stub mismatch')
            need([r[1]-base for r in rows[-4:]]==[0x4c410,0x4c415,0x4c41a,0x4d370] and extract(raw,0x4d370,2)==b'\xff\x25','allocation path mismatch')
            need(rows[-1][2]==int(gate[5],16) and rows[-1][2]==rows[-2][2]-4,'gateway frame shape')
            gateway.update(name='NtAllocateVirtualMemory',stub_rva='0x4c410')
        need(int(gate[1])==rows[-1][0]+1 and int(gate[4],16)==rows[-1][4],'bad gateway state')
    elif stop:
        need((int(stop[1]),int(stop[2],16))==rows[-1][:2] and int(stop[3])<0,'invalid stop')
    else:need(budget and int(budget[1])==rows[-1][0]+1,'invalid budget marker')
    return dict(service_returns=returns,gateway=gateway,stop_kind='undispatched-gateway' if gate else ('unsupported' if stop else 'budget'),stop_ip=hex(int((gate or stop or budget)[2],16)),completed=int((gate or stop or budget)[1]),call_rva=hex(call_rva),bytes=data.hex(),callee_rva=hex(dst-base),return_address=hex(after),stack_after=hex(post[2]),last_state=rows[-1],states=len(rows))
def run():
    guard(); need(HASH(PE)==PIN,'fixture pin')
    need(HASH(NTDLL)=='50c5d88be395f7594e0e4a10882988690c20ae95dafe532e2e16e3e6bfa6b4ba','guest ntdll pin')
    for fn in ('loader/wine','server/wineserver','dlls/ntdll/ntdll.so'):
        need(sp.check_output(['/usr/bin/lipo','-archs',B/fn],text=True).strip()=='arm64','not native binary')
    with tempfile.TemporaryDirectory(prefix='owned-call-',dir=RUNTIME) as tmp:
        t=Path(tmp); pfx=t/'prefix'; c=pfx/'drive_c'; windows=c/'windows'
        for arch,system,names in [('aarch64','system32','ntdll kernelbase kernel32 apisetschema wow64 wow64win win32u'),('i386','syswow64','ntdll kernelbase kernel32 apisetschema')]:
            d=windows/system;d.mkdir(parents=True)
            for name in names.split():
                f=B/f'dlls/{name}/{arch}-windows/{name}.dll'
                if f.is_file():shutil.copyfile(f,d/f.name)
        shutil.copyfile(MODULE,windows/'system32/xtajit.dll');shutil.copyfile(PE,c/PE.name)
        dos=pfx/'dosdevices';dos.mkdir();(dos/'c:').symlink_to('../drive_c')
        env=dict(HOME=tmp,PATH='/usr/bin:/bin',TMPDIR=tmp,WINEPREFIX=str(pfx),WINEWOW64EMU='1',WINEARCH='wow64',WINEDEBUG='-all,+module,+process,+debugstr,+loaddll,+wow,err+all')
        dest=t/'log'; cpus=set(); timeout=False
        try:
            with dest.open('wb') as err,(t/'out').open('wb') as out:
                p=sp.Popen([B/'loader/wine','C:\\'+PE.name],cwd=t,env=env,stdin=sp.DEVNULL,stderr=err,stdout=out,start_new_session=True); start=time.monotonic()
                while p.poll() is None:
                    v=cpu_of(p.pid)
                    if v: cpus.add(v)
                    if time.monotonic()-start>30 or dest.stat().st_size>16*1024*1024 or shutil.disk_usage(t).free<4*2**30:
                        timeout=True;os.killpg(p.pid,signal.SIGKILL);p.wait();break
                    time.sleep(.002)
        finally:
            for opt in ['-k','-w']:
                try:sp.run([B/'server/wineserver',opt],cwd=t,env=env,capture_output=True,timeout=4)
                except sp.TimeoutExpired:pass
        log=dest.read_text(errors='replace');(HERE/'continue.log').write_text(log)
        need(not timeout and cpus=={'0x100000c'},'timeout or nonnative')
        need(any('map_image_into_view mapping PE file' in s and PE.name.lower() in s.lower() for s in log.splitlines()),'no owned image mapping')
        need(not (t/'out').stat().st_size,'unexpected stdout')
        rec=oracle(log)
        need(p.returncode=={'unsupported':98,'budget':99,'undispatched-gateway':100}[rec['stop_kind']],'unexpected checkpoint exit')
        rec.update(native_cputypes=sorted(cpus),pid=p.pid,fixture_sha256=PIN,ntdll_sha256=HASH(NTDLL),module_sha256=HASH(windows/'system32/xtajit.dll'),exit=p.returncode,app_entry_proven=False,guest_syscall_exit_proven=False)
        (HERE/'continue.json').write_text(json.dumps(rec,indent=2)+'\n');print(json.dumps(rec))
if __name__=='__main__':run()
