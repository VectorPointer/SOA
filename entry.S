/*
 * entry.S - Entry point to system mode from user mode
 */

#include <asm.h>
#include <segment.h>
#include <errno.h>


/**************************************************/
/**** Save & Restore ******************************/
/**                                              **/
/** When we change to privilege level 0 (kernel) **/
/** (through an interrupt, a system call, an     **/
/** exception ...) we must save the state of the **/
/** currently running task (save).               **/
/**                                              **/
/** Stack layout in 'systemCall':                **/
/**                                              **/
/**   0(%esp) - %ebx    \                        **/
/**   4(%esp) - %ecx     |                       **/
/**   8(%esp) - %edx     |                       **/
/**   C(%esp) - %esi     | Register saved        **/
/**  10(%esp) - %edi     |  by 'save'            **/
/**  14(%esp) - %ebp     |                       **/
/**  18(%esp) - %eax     |                       **/
/**  1C(%esp) - %ds      |                       **/
/**  20(%esp) - %es      |                       **/
/**  24(%esp) - %fs      |                       **/
/**  28(%esp) - %gs     /                        **/
/**  2C(%esp) - %eip    \                        **/
/**  30(%esp) - %cs      |                       **/
/**  34(%esp) - %eflags  |  Return context saved **/
/**  38(%esp) - %oldesp  |   by the processor.   **/
/**  3C(%esp) - %oldss  /                        **/
/**                                              **/
/**************************************************/

#define SAVE_ALL \
      pushl %gs; \
      pushl %fs; \
      pushl %es; \
      pushl %ds; \
      pushl %eax; \
      pushl %ebp; \
      pushl %edi; \
      pushl %esi; \
      pushl %edx; \
      pushl %ecx; \
      pushl %ebx; \
      movl $__KERNEL_DS, %edx;    \
      movl %edx, %ds;           \
      movl %edx, %es

#define RESTORE_ALL \
      popl %ebx;   \
      popl %ecx;   \
      popl %edx;   \
      popl %esi;   \
      popl %edi;   \
      popl %ebp;   \
      popl %eax;   \
      popl %ds;    \
      popl %es;    \
      popl %fs;    \
      popl %gs;

#define EOI \
      movb $0x20, %al; \
      outb %al, $0x20;

ENTRY(clock_handler)
      SAVE_ALL
      pushl %eax;
      call user_to_system;
      popl %eax;
      EOI
      call clock_routine;
      pushl %eax;
      call system_to_user;
      popl %eax;
      RESTORE_ALL
      iret;

ENTRY(keyboard_handler)
      SAVE_ALL
      pushl %eax;
      call user_to_system;
      popl %eax;
      EOI
      call keyboard_routine;
      pushl %eax;
      call system_to_user;
      popl %eax;
      RESTORE_ALL
      iret;

ENTRY(system_call_handler)
	push $__USER_DS
	push %ebp
	pushfl
	push $__USER_CS
	push 4(%ebp)
	SAVE_ALL	// What about arg 6?
	cmpl $0, %eax
	jl sysenter_err
	cmpl $MAX_SYSCALL, %eax
	jg sysenter_err
	call *sys_call_table(, %eax, 0x04)
	jmp sysenter_fin
sysenter_err:
	movl $-ENOSYS, %eax
sysenter_fin:
	movl %eax, 0x18(%esp)
	RESTORE_ALL
	movl (%esp), %edx // Return address
	movl 12(%esp), %ecx	      // User stack address
	sti
	sysexit

/* Punto de entrada genérico para saltar a usuario via iret */
/* Usado por threads nuevos y cualquier código que necesite iret */
ENTRY(iret_to_user)
	movl $__USER_DS, %eax
	movl %eax, %ds
	movl %eax, %es
	movl %eax, %fs
	movl %eax, %gs
	iret

ENTRY(pagefault_handler)
      call pagefault_routine;

ENTRY(get_cr2)
    movl %cr2, %eax
    ret

/* Handler para int 0x2b - retornar de keyboard event */
ENTRY(interrupt_2b_handler)
      /* Obtener current() directamente desde %esp */
      movl %esp, %eax
      andl $0xfffff000, %eax  /* %eax = current() */
      
      /* Acceder a in_kb_ev en offset 12 (68 bytes desde inicio de task_struct) */
      cmpl $0, 12(%eax)  /* Si current()->in_kb_ev == 0, no estamos en handler */
      je interrupt_2b_nop  /* Si es 0, no hacer nada */
      
      /* Estamos en keyboard event (in_kb_ev == 1) */
      movl $0, 12(%eax)  /* current()->in_kb_ev = 0 */
      
      /* Descartar el frame de int 0x2b (EIP, CS, EFLAGS, ESP, SS) */
      addl $20, %esp  /* 5 DWords = 20 bytes */
      
      /* Ahora ESP apunta al frame SAVE_ALL del keyboard_handler original */
      /* Restaurar ese contexto */
      RESTORE_ALL

interrupt_2b_nop:
      /* No estamos en keyboard handler, simplemente retornar */
      iret