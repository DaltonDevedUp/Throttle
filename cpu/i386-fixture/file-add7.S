.intel_syntax noprefix
.section .text
.global _start
_start:
    push 0
    push 128
    push 3
    push 0
    push 0
    push 0x80000000
    push OFFSET FLAT:input_name
    call DWORD PTR [__imp__CreateFileA@28]
    cmp eax,-1
    je failed
    mov esi,eax
    push 0
    push OFFSET FLAT:count
    push 4
    push OFFSET FLAT:value
    push esi
    call DWORD PTR [__imp__ReadFile@20]
    test eax,eax
    je failed
    cmp DWORD PTR [count],4
    jne failed
    push esi
    call DWORD PTR [__imp__CloseHandle@4]
    test eax,eax
    je failed
    add DWORD PTR [value],7
    push 0
    push 128
    push 2
    push 0
    push 0
    push 0x40000000
    push OFFSET FLAT:output_name
    call DWORD PTR [__imp__CreateFileA@28]
    cmp eax,-1
    je failed
    mov esi,eax
    push 0
    push OFFSET FLAT:count
    push 4
    push OFFSET FLAT:value
    push esi
    call DWORD PTR [__imp__WriteFile@20]
    test eax,eax
    je failed
    cmp DWORD PTR [count],4
    jne failed
    push esi
    call DWORD PTR [__imp__CloseHandle@4]
    test eax,eax
    je failed
    push 0
    call DWORD PTR [__imp__ExitProcess@4]
failed:
    push 1
    call DWORD PTR [__imp__ExitProcess@4]
.section .rdata,"dr"
input_name: .asciz "throttle-in.bin"
output_name: .asciz "throttle-out.bin"
.section .data
value: .long 0
count: .long 0
