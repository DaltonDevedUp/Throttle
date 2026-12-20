/* Throttle shader bytecode cache for Wine 11.0. LGPL-2.1-or-later.
 * Only self-contained, unnamed shader model 5 inputs with no external state.
 * Each prefix gets 1024 replaceable slots of at most 64 KiB plus a header.
 */
#include "bcrypt.h"
#include <stdio.h>
#define CACHE_LIMIT 65536
struct shader_record { BYTE key[32], checksum[32]; };
struct shader_slot { char path[96]; struct shader_record record; };

static BOOL digest(const void *data, ULONG len, BYTE *out)
{
    return !BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (BYTE *)data, len, out, 32);
}

static BOOL identify_shader(struct shader_slot *slot, const void *data, SIZE_T len, const char *target, UINT flags)
{
    char setting[2];
    struct { BYTE source[32]; UINT flags, stage; } input;
    unsigned int id;
    if (GetEnvironmentVariableA("THROTTLE_HLSL_CACHE",setting,2)!=1 || setting[0]!='1') return FALSE;
    if (!data || !len || len > CACHE_LIMIT || !target || (strcmp(target,"ps_5_0") && strcmp(target,"vs_5_0")))
        return FALSE;
    if (memchr(data,'#',len)) return FALSE;
    if (!digest(data,len,input.source)) return FALSE;
    input.flags=flags;
    input.stage=target[0];
    if (!digest(&input,sizeof(input),slot->record.key)) return FALSE;
    id=(slot->record.key[0]<<2)|(slot->record.key[1]&3);
    sprintf(slot->path,"C:\\Throttle-HLSL-wine11-v1\\%03x.bin",id);
    return TRUE;
}

static BOOL load_shader(struct shader_slot *slot, ID3DBlob **out)
{
    struct shader_record record;
    BYTE checksum[32];
    DWORD len,n;
    ID3DBlob *blob=NULL;
    BOOL ok=FALSE;
    HANDLE file=CreateFileA(slot->path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return FALSE;
    len=GetFileSize(file,NULL)-sizeof(record);
    if (len>=32 && len<=CACHE_LIMIT && ReadFile(file,&record,sizeof(record),&n,NULL)
        && n==sizeof(record) && !memcmp(slot->record.key,record.key,32)
        && SUCCEEDED(D3DCreateBlob(len,&blob)))
    {
        void *bytes=ID3D10Blob_GetBufferPointer(blob);
        if (ReadFile(file,bytes,len,&n,NULL) && n==len && !memcmp(bytes,"DXBC",4)
            && digest(bytes,len,checksum) && !memcmp(checksum,record.checksum,32))
        {
            *out=blob;
            ok=TRUE;
        }
        else ID3D10Blob_Release(blob);
    }
    CloseHandle(file);
    return ok;
}

static void save_shader(struct shader_slot *slot, ID3DBlob *blob)
{
    HANDLE file;
    DWORD n;
    char tmp[128];
    BOOL ok;
    SIZE_T len=ID3D10Blob_GetBufferSize(blob);
    void *bytes=ID3D10Blob_GetBufferPointer(blob);
    if (len<32 || len>CACHE_LIMIT || memcmp(bytes,"DXBC",4) || !digest(bytes,len,slot->record.checksum)) return;
    CreateDirectoryA("C:\\Throttle-HLSL-wine11-v1",NULL);
    sprintf(tmp,"%s.%08lx.%08lx.tmp",slot->path,GetCurrentProcessId(),GetCurrentThreadId());
    file=CreateFileA(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return;
    ok=WriteFile(file,&slot->record,sizeof(slot->record),&n,NULL) && n==sizeof(slot->record)
        && WriteFile(file,bytes,len,&n,NULL) && n==len;
    CloseHandle(file);
    if (!ok || !MoveFileExA(tmp,slot->path,MOVEFILE_REPLACE_EXISTING)) DeleteFileA(tmp);
}
