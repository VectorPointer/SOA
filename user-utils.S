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
	/* Calcular dirección del TLS (mismo cálculo que __get_errno_location) */
	movl %esp, %ecx
	shrl $12, %ecx          // ecx = página actual
	andl $0xFFFFFFF8, %ecx  // ecx = slot_base_page
	addl $8, %ecx           // ecx = slot_base_page + STACK_SLOT_PAGES
	shll $12, %ecx          // ecx = slot_top_addr
	subl $8, %ecx           // ecx = tls_addr
	movl %eax, (%ecx)       // Guarda en tls->errno (primer campo)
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
    /* Calcular dirección del TLS basándose en el slot de pila
     * STACK_SLOT_PAGES = 8, slots alineados a 8 páginas
     * slot_base_page = (ESP >> 12) & ~(STACK_SLOT_PAGES - 1)
     * slot_top_addr = (slot_base_page + STACK_SLOT_PAGES) << 12
     * tls_addr = slot_top_addr - sizeof(struct tls)
     * sizeof(struct tls) = 8 (errno + self)
     */
    movl %esp, %eax
    shrl $12, %eax          // eax = página actual
    andl $0xFFFFFFF8, %eax  // eax = slot_base_page (alinear a 8)
    addl $8, %eax           // eax = slot_base_page + STACK_SLOT_PAGES
    shll $12, %eax          // eax = slot_top_addr
    subl $8, %eax           // eax = tls_addr (errno está al inicio del struct)
    ret