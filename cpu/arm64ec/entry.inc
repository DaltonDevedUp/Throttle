/* Native Wine emulation dispatch for ONE audited AMD64 console fixture. */
static HMODULE ec_instance;
static void ec_run(const U64 *snapshot)
{
    struct ec_packet p={0};
    TEB *t=NtCurrentTeb(); PPEB peb=t->Peb;
    CHPE_V2_CPU_AREA_INFO *area=t->ChpeV2CpuAreaInfo;
    AMD64_CONTEXT *c;
    void *base=peb->ImageBaseAddress;
    unsigned long long unix_handle=0;
    unsigned i;
    NTSTATUS status=STATUS_NOT_SUPPORTED;
    IO_STATUS_BLOCK io;
    const struct ec_profile *profile=NULL;
    unsigned callback=0,j,k;
    p.base=(ULONG_PTR)base;
    if(snapshot){
        for(i=0;i<16;i++) p.regs[i]=snapshot[i];
        p.base=(ULONG_PTR)base; p.rip=snapshot[16];
        ERR("Throttle ExitToX64 x9=%p guestSP=%p LR=%p primary=%p\n",(void*)p.rip,(void*)p.regs[4],(void*)snapshot[17],base);
        if((p.regs[4]&15) || p.regs[4]<8) goto fail;
        p.regs[4]-=8; p.returnPC=snapshot[17]; /* CALL links into LR on ARM; materialize x64 return slot only in shadow memory. */
    } else {
    if(!area || !area->InSimulation || !area->ContextAmd64) goto fail;
    c=&area->ContextAmd64->AMD64_Context;
    p.base=(ULONG_PTR)base; p.rip=c->Rip;

    p.regs[0]=c->Rax;p.regs[1]=c->Rcx;p.regs[2]=c->Rdx;p.regs[3]=c->Rbx;
    p.regs[4]=c->Rsp;p.regs[5]=c->Rbp;p.regs[6]=c->Rsi;p.regs[7]=c->Rdi;
    p.regs[8]=c->R8;p.regs[9]=c->R9;p.regs[10]=c->R10;p.regs[11]=c->R11;
    p.regs[12]=c->R12;p.regs[13]=c->R13;p.regs[14]=c->R14;p.regs[15]=c->R15;
    }
    for(j=0;j<EC_PROFILE_COUNT;j++){
        const struct ec_profile *candidate=&ec_profiles[j];
        unsigned is_callback=0;
        for(k=0;k<candidate->callback_count;k++) if(p.rip==p.base+candidate->callbacks[k]) is_callback=1;
        if((!snapshot || !is_callback) && p.rip!=p.base+candidate->entry) continue;
        if(NtReadVirtualMemory(GetCurrentProcess(),(char*)base+candidate->text,p.code,candidate->length,NULL) ||
           memcmp(p.code,candidate->code,candidate->length)) continue;
        profile=candidate; p.profile=j; callback=is_callback; break;
    }
    if(!profile || NtReadVirtualMemory(GetCurrentProcess(),(char*)base+profile->iat,p.iat,sizeof(p.iat),NULL)) goto fail;
    if(profile->marker && NtReadVirtualMemory(GetCurrentProcess(),(char*)base+profile->marker,&p.marker,sizeof(p.marker),NULL)) goto fail;
    status=NtQueryVirtualMemory(GetCurrentProcess(),ec_instance,(MEMORY_INFORMATION_CLASS)1000,&unix_handle,sizeof(unix_handle),NULL);
    if(status || !unix_handle){
        static WCHAR name[]=L"xtajit64.so";
        UNICODE_STRING lib={sizeof(name)-sizeof(WCHAR),sizeof(name),name};
        U64 res[2]={0,0};
        status=NtQueryVirtualMemory(GetCurrentProcess(),&lib,(MEMORY_INFORMATION_CLASS)1002,res,sizeof(res),NULL);
        if(status || !res[1]) goto fail;
        unix_handle=res[1];
    }
    for(i=0;i<7;i++){
        struct gate_request *r=&p.call;
        HANDLE handle;
        if((status=__wine_unix_call_dispatcher(unix_handle,0,&p))) goto fail;
        if(r->operation==5){
            if(!callback || !profile->marker || !snapshot || !snapshot[17]) goto fail;
            if((status=NtWriteVirtualMemory(GetCurrentProcess(),(char*)base+profile->marker,&p.marker,sizeof p.marker,NULL))) goto fail;
            ERR("owned callback returned to Wine, reason=%lu marker=%u\n",(unsigned long)(DWORD)p.regs[2],p.marker);
            return;
        }
        if(r->operation==EXIT_PROCESS) { NtTerminateProcess(GetCurrentProcess(),r->count); break; }
        if(r->operation==GET_STD_HANDLE){
            if(r->count!=(DWORD)-10 && r->count!=(DWORD)-11) goto fail;
            r->result=(ULONG_PTR)(r->count==(DWORD)-10?peb->ProcessParameters->hStdInput:peb->ProcessParameters->hStdOutput);
            continue;
        }
        if(r->count>sizeof(r->bytes) || (r->operation!=READ_FILE && r->operation!=WRITE_FILE)) goto fail;
        handle=r->operation==READ_FILE?peb->ProcessParameters->hStdInput:peb->ProcessParameters->hStdOutput;
        if((ULONG_PTR)handle!=r->handle) goto fail;
        io.Information=0;
        if(r->operation==READ_FILE) status=NtReadFile(handle,NULL,NULL,NULL,&io,r->bytes,r->count,NULL,NULL);
        else status=NtWriteFile(handle,NULL,NULL,NULL,&io,r->bytes,r->count,NULL,NULL);
        if(status==STATUS_PENDING){ if(NtWaitForSingleObject(handle,FALSE,NULL)) goto fail; status=io.Status; }
        r->result=!status; r->transferred=status?0:io.Information;
    }
fail:
    ERR("Throttle fixture dispatch stopped, status %#lx\n",status);
    NtTerminateProcess(GetCurrentProcess(),87);
}

static void __attribute__((used)) ec_exit(const U64 *snapshot){ ec_run(snapshot); }
