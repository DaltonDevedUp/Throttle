.text
.globl _throttle_entry
_throttle_entry:
  movl $37, %eax
  addl $36, %eax
  pushl %eax
  pushl $-1
  call *__imp__NtTerminateProcess@8
  # Unexpected syscall return is a failure, never an alternative success.
  movl $19, %eax
  ret
