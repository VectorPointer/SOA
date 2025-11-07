#include <asm.h>

ENTRY(write)
        pushl %ebp
        movl  %esp, %ebp

        pushl %ebx              
        movl  $4, %eax           # syscall number = 4 (write)

        movl  8(%ebp), %edx      # fd
        movl 12(%ebp), %ecx      # buf
        movl 16(%ebp), %ebx      # count

        # preparar falso frame para sysenter
        pushl %ecx
        pushl %edx
        pushl $sysenter_return   # return address para sysexit
        pushl %ebp
        movl  %esp, %ebp
        sysenter

    # Rutina de retorno compartida
sysenter_return:
        popl  %ebp               
	addl $4, %esp
        popl  %edx               
        popl  %ecx               
        popl  %ebx               

        cmpl $0, %eax
        jns   .ok
        negl  %eax
        movl  %eax, errno 
        movl  $-1, %eax
.ok:
        popl %ebp
        ret

ENTRY(gettime)
        pushl %ebp
        movl  %esp, %ebp

        movl  $10, %eax          # syscall number = 10 (gettimeofday)

	pushl %ebx
        pushl %ecx
        pushl %edx
        pushl $sysenter_return   # mismo return que write
        pushl %ebp
        movl  %esp, %ebp
        sysenter


ENTRY(getpid)
        pushl %ebp
        movl  %esp, %ebp

        movl  $20, %eax          # syscall number = 20 (getpid)

	pushl %ebx
        pushl %ecx
        pushl %edx
        pushl $sysenter_return   # mismo return que write
        pushl %ebp
        movl  %esp, %ebp
        sysenter

ENTRY(fork)
        pushl %ebp
        movl  %esp, %ebp

        movl  $2, %eax          # syscall number = 2 (fork)

	pushl %ebx
        pushl %ecx
        pushl %edx
        pushl $sysenter_return   # mismo return que write
        pushl %ebp
        movl  %esp, %ebp
        sysenter

ENTRY(exit)
	push %ebp
	movl %esp, %ebp
	
	movl $1, %eax		# syscall number = 1 (exit)

	pushl %ebx
        pushl %ecx
        pushl %edx
        pushl $sysenter_return   # mismo return que write
        pushl %ebp
        movl  %esp, %ebp
        sysenter

ENTRY(block)
    pushl %ebp 
    movl %esp, %ebp 

    pushl %ebx 
    pushl %esi 
    pushl %edi 

    movl $0x12, %eax 

    pushl %ecx 
    pushl %edx 
    pushl $sysenter_return

    push %ebp 
    movl %esp, %ebp 
    sysenter

ENTRY(unblock)
    pushl %ebp 
    movl %esp, %ebp 

    pushl %ebx 
    pushl %esi 
    pushl %edi 

    movl 0x8(%ebp), %edx   # PID Parameter 
    movl $0x13, %eax 

    pushl %ecx 
    pushl %edx 
    pushl $sysenter_return

    push %ebp 
    movl %esp, %ebp 
    sysenter
