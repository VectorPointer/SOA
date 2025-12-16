#include <asm.h>

ENTRY(syscall_sysenter)
	push %ecx
	push %edx
	push $SYSENTER_RETURN
	push %ebp
	mov %esp, %ebp
	sysenter
ENTRY(SYSENTER_RETURN)
	pop %ebp
	pop %edx
	pop %edx
	pop %ecx
	ret

/* int write(int fd, char *buffer, int size) */
ENTRY(write)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx;  // Save EBX, ESI and EDI if modified
	movl $4, %eax
	movl 0x8(%ebp), %ebx;	//fd
	movl 0xC(%ebp), %ecx;	//buffer
	movl 0x10(%ebp), %edx;	//size
	call syscall_sysenter
	popl %ebx
	test %eax, %eax
	js nok	// if (eax < 0) -> 
	popl %ebp
	ret

/* Common code for negative return */
nok:
	neg %eax
	pushl %ecx
	pushl %edx
	/* Calcular dirección del TLS: tope del slot - 4 */
	movl %esp, %ecx
	shrl $12, %ecx
	andl $0xFFFFFFF8, %ecx
	addl $8, %ecx
	shll $12, %ecx
	subl $4, %ecx
	movl %eax, (%ecx)
	popl %edx
	popl %ecx
	mov $-1, %eax
	popl %ebp
	ret

/* int gettime() */
ENTRY(gettime)
	pushl %ebp
	movl %esp, %ebp
	movl $10, %eax
	call syscall_sysenter
	popl %ebp
	ret

/* int getpid() */
ENTRY(getpid)
	pushl %ebp
	movl %esp, %ebp
	movl $20, %eax
	call syscall_sysenter
	popl %ebp
	ret

/* int fork() */
ENTRY(fork)
	pushl %ebp
	movl %esp, %ebp
	movl $2, %eax
	call syscall_sysenter
	test %eax, %eax
	js nok	// if (eax < 0) -->
	popl %ebp
	ret

/* void exit() */
ENTRY(exit)
	pushl %ebp
	movl %esp, %ebp
	movl $1, %eax
	call syscall_sysenter
	popl %ebp
	ret

/* int yield() */
ENTRY(yield)
	pushl %ebp
	movl %esp, %ebp
	movl $13, %eax
	call syscall_sysenter
	popl %ebp
	ret

/* int get_stats(int pid, struct stats *st) */
ENTRY(get_stats)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx;  // Save EBX, ESI and EDI if modified
	movl $35, %eax
	movl 0x8(%ebp), %ebx;	//pid
	movl 0xC(%ebp), %ecx;	//st
	call syscall_sysenter
	popl %ebx
	test %eax, %eax
	js nok	// if (eax < 0) -->
	popl %ebp
	ret


/* int ThreadCreate(void (*function)(void* arg), void* parameter); */
ENTRY(ThreadCreate)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx;  // Save EBX, ESI and EDI if modified
	movl $32, %eax
	movl 0x8(%ebp), %ebx	//arg
	movl 0xC(%ebp), %ecx	//parameter
	movl $pthread_wrapper, %edx	//pthread_wrapper
	call syscall_sysenter
	popl %ebx
	test %eax, %eax
	js nok	// if (eax < 0) -> 
	popl %ebp
	ret

/* int ThreadExit(void) */
ENTRY(ThreadExit)
	pushl %ebp
	movl %esp, %ebp
	movl $33, %eax
	call syscall_sysenter
	test %eax, %eax
	js nok	// if (eax < 0) -> 
	popl %ebp
	ret

ENTRY(__get_errno_location)
    /* Calcular la dirección del TLS en el tope del slot de pila */
    movl %esp, %eax
    shrl $12, %eax          /* número de página actual */
    andl $0xFFFFFFF8, %eax  /* base del slot (8 páginas) */
    addl $8, %eax           /* página superior del slot */
    shll $12, %eax          /* dirección base de la página superior */
    subl $4, %eax           /* TLS está en el tope del slot -4 */
    ret

/* int KeyboardEvent(void (*func)(char key, int pressed)); */
ENTRY(KeyboardEvent)
    pushl %ebp
    movl %esp, %ebp
    pushl %ebx
    movl $16, %eax
    movl 0x8(%ebp), %ebx	//func
    movl $keyboard_event_wrapper, %ecx  //keyboard_event_wrapper
    call syscall_sysenter
    popl %ebx
    test %eax, %eax
    js nok
    popl %ebp
    ret

ENTRY(interrupt_2b)
    int $0x2b
    ret
