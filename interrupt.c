/*
 * interrupt.c -
 */
#include <types.h>
#include <interrupt.h>
#include <segment.h>
#include <hardware.h>
#include <io.h>

#include <sched.h>
#include <mm.h>

#include <zeos_interrupt.h>

Gate idt[IDT_ENTRIES];
Register    idtR;

// Habian invalidos y los he quitado para el warning
char char_map[] =
{
  '\0','\0','1','2','3','4','5','6',
  '7','8','9','0','\'','\0','\0','\0',
  'q','w','e','r','t','y','u','i',
  'o','p','`','+','\0','\0','a','s',
  'd','f','g','h','j','k','l','\0',
  '\0','\0','\0','\0','z','x','c','v',
  'b','n','m',',','.','-','\0','*',
  '\0','\0','\0','\0','\0','\0','\0','\0',
  '\0','\0','\0','\0','\0','\0','\0','7',
  '8','9','-','4','5','6','+','1',
  '2','3','0','\0','\0','\0','<','\0',
  '\0','\0','\0','\0','\0','\0','\0','\0',
  '\0','\0'
};

int zeos_ticks = 0;

void clock_routine()
{
  zeos_show_clock();
  zeos_ticks ++;
  
  schedule();
}

void keyboard_routine()
{
  unsigned char c = inb(0x60);
  
  // Si hay un handler registrado y no estamos ya en un keyboard event
  char key = char_map[c & 0x7f];
  int pressed = !(c & 0x80);

  if (current()->kb_ev == NULL) return;
  
  /* Preparar TLS en pila auxiliar */
  unsigned long tls_addr = ((current()->kb_ev->stack_base + STACK_SLOT_PAGES) << 12) - sizeof(struct tls);
  struct tls *tls_ptr = (struct tls*)tls_addr;
  tls_ptr->errno = 0;

  int *params = (int *)tls_ptr;
  
  /* Stack layout (creciendo hacia abajo desde TLS):
   * TLS
   * [pressed]     <- params[-1]
   * [key]         <- params[-2]
   * [func]        <- params[-3]
   * [ret addr=0]  <- params[-4]  (fake, wrapper hará int 0x2b)
   */
  params[-1] = pressed;
  params[-2] = (int)key;
  params[-3] = (int)current()->kb_ev->func;
  params[-4] = 0x11;  /* return address fake */
  
  /* ESP de la pila auxiliar apunta a donde está el ret addr fake */
  unsigned long user_esp = (unsigned long)&params[-4];

  /* Obtener union task_union del proceso actual para acceder a su kernel stack */
  union task_union *uc = (union task_union*)current();
  
  /* El contexto guardado por SAVE_ALL está en el kernel stack.
   * keyboard_handler hace: SAVE_ALL, pushl %eax, call user_to_system, 
   * popl %eax, EOI, call keyboard_routine
   * 
   * Cuando llegamos aquí, el stack frame de SAVE_ALL está intacto
   * pero está "escondido" por los push/pop y el call a keyboard_routine.
   * 
   * La forma correcta es modificar directamente los valores que RESTORE_ALL
   * y posteriormente iret usarán. Estos están en posiciones fijas desde
   * el tope del kernel stack del proceso actual.
   * 
   * Estrategia: calcular la dirección base del contexto guardado usando
   * la estructura del stack conocida.
   */
  
  /* El kernel stack de este proceso está en uc->stack[0..KERNEL_STACK_SIZE-1]
   * Después de la interrupción y SAVE_ALL, el contexto está guardado.
   * 
   * keyboard_handler:
   *   SAVE_ALL -> guarda registros en stack
   *   pushl %eax
   *   call user_to_system
   *   popl %eax
   *   EOI
   *   call keyboard_routine  <- estamos aquí
   * 
   * La posición actual del ESP es:
   * stack[KERNEL_STACK_SIZE - (tamaño_contexto_guardado + overhead)]
   * 
   * Pero es más seguro reconstruir el iret frame directamente en una
   * posición conocida del stack y hacer que keyboard_handler lo use.
   */
  
  /* SOLUCIÓN: Modificar el register_esp del proceso para que apunte
   * a un nuevo contexto que saltará a keyboard_event_wrapper.
   * Esto es similar a lo que hace ret_from_fork o thread_create.
   */
  
  /* Preparar stack de kernel para saltar a keyboard_event_wrapper via iret */
  /* Construir el frame de iret en el kernel stack */
  
  uc->stack[KERNEL_STACK_SIZE - 1] = __USER_DS;                              /* SS */
  uc->stack[KERNEL_STACK_SIZE - 2] = user_esp;                               /* ESP */
  uc->stack[KERNEL_STACK_SIZE - 3] = 0x200;                                  /* EFLAGS (IF=1) */
  uc->stack[KERNEL_STACK_SIZE - 4] = __USER_CS;                              /* CS */
  uc->stack[KERNEL_STACK_SIZE - 5] = (unsigned long)current()->kb_ev->wrapper; /* EIP */

  /* Preparar para que RESTORE_ALL funcione correctamente */
  /* Necesitamos valores dummy para los registros que RESTORE_ALL restaurará */
  uc->stack[KERNEL_STACK_SIZE - 6] = 0;  /* %gs */
  uc->stack[KERNEL_STACK_SIZE - 7] = 0;  /* %fs */
  uc->stack[KERNEL_STACK_SIZE - 8] = __USER_DS;  /* %es */
  uc->stack[KERNEL_STACK_SIZE - 9] = __USER_DS;  /* %ds */
  uc->stack[KERNEL_STACK_SIZE - 10] = 0; /* %eax */
  uc->stack[KERNEL_STACK_SIZE - 11] = 0; /* %ebp */
  uc->stack[KERNEL_STACK_SIZE - 12] = 0; /* %edi */
  uc->stack[KERNEL_STACK_SIZE - 13] = 0; /* %esi */
  uc->stack[KERNEL_STACK_SIZE - 14] = __KERNEL_DS; /* %edx */
  uc->stack[KERNEL_STACK_SIZE - 15] = 0; /* %ecx */
  uc->stack[KERNEL_STACK_SIZE - 16] = 0; /* %ebx */
  
  /* Hacer que keyboard_handler retorne usando este nuevo stack */
  /* Modificamos register_esp para que apunte al inicio de RESTORE_ALL */
  current()->register_esp = (unsigned long)&uc->stack[KERNEL_STACK_SIZE - 16];
  current()->in_kb_ev = 1;
}

extern unsigned long get_cr2();

void pagefault_routine(void) {
    unsigned long fault_addr = get_cr2();
    unsigned int fault_page = fault_addr >> 12;
    page_table_entry *PT = get_PT(current());
    
    // Verificar si el fault está en el slot de pila del thread actual
    int stack_base = current()->user_stack_base;
    if (stack_base >= 0) {
        int stack_top = stack_base + STACK_SLOT_PAGES;
        if (fault_page >= stack_base && fault_page < stack_top) {
            if (PT[fault_page].bits.present == 0) {
                int new_frame = alloc_frame();
                if (new_frame != -1) {
                    set_ss_pag(PT, fault_page, new_frame);
                    return;
                }
            }
        }
    }
    
    // Verificar si el fault está en la pila auxiliar de keyboard event
    if (current()->in_kb_ev) {
        int kb_stack_base = current()->kb_ev->stack_base;
        int kb_stack_top = kb_stack_base + STACK_SLOT_PAGES;
        
        if (fault_page >= kb_stack_base && fault_page < kb_stack_top) {
            if (PT[fault_page].bits.present == 0) {
                int new_frame = alloc_frame();
                if (new_frame != -1) {
                    set_ss_pag(PT, fault_page, new_frame);
                    return;
                }
            }
        }
    }
    
    // Page fault no recuperable
    printk("Page Fault Exception at address 0x");
    char hex[9];
    int i;
    for (i = 7; i >= 0; i--) {
      int digit = (fault_addr >> (i*4)) & 0xF;
      hex[7-i] = digit < 10 ? '0' + digit : 'A' + digit - 10;
    }
    hex[8] = '\0';
    printk(hex);
    printk("\n");
    while(1);
}


void setInterruptHandler(int vector, void (*handler)(), int maxAccessibleFromPL)
{
  /***********************************************************************/
  /* THE INTERRUPTION GATE FLAGS:                          R1: pg. 5-11  */
  /* ***************************                                         */
  /* flags = x xx 0x110 000 ?????                                        */
  /*         |  |  |                                                     */
  /*         |  |   \ D = Size of gate: 1 = 32 bits; 0 = 16 bits         */
  /*         |   \ DPL = Num. higher PL from which it is accessible      */
  /*          \ P = Segment Present bit                                  */
  /***********************************************************************/
  Word flags = (Word)(maxAccessibleFromPL << 13);
  flags |= 0x8E00;    /* P = 1, D = 1, Type = 1110 (Interrupt Gate) */

  idt[vector].lowOffset       = lowWord((DWord)handler);
  idt[vector].segmentSelector = __KERNEL_CS;
  idt[vector].flags           = flags;
  idt[vector].highOffset      = highWord((DWord)handler);
}

void setTrapHandler(int vector, void (*handler)(), int maxAccessibleFromPL)
{
  /***********************************************************************/
  /* THE TRAP GATE FLAGS:                                  R1: pg. 5-11  */
  /* ********************                                                */
  /* flags = x xx 0x111 000 ?????                                        */
  /*         |  |  |                                                     */
  /*         |  |   \ D = Size of gate: 1 = 32 bits; 0 = 16 bits         */
  /*         |   \ DPL = Num. higher PL from which it is accessible      */
  /*          \ P = Segment Present bit                                  */
  /***********************************************************************/
  Word flags = (Word)(maxAccessibleFromPL << 13);

  //flags |= 0x8F00;    /* P = 1, D = 1, Type = 1111 (Trap Gate) */
  /* Changed to 0x8e00 to convert it to an 'interrupt gate' and so
     the system calls will be thread-safe. */
  flags |= 0x8E00;    /* P = 1, D = 1, Type = 1110 (Interrupt Gate) */

  idt[vector].lowOffset       = lowWord((DWord)handler);
  idt[vector].segmentSelector = __KERNEL_CS;
  idt[vector].flags           = flags;
  idt[vector].highOffset      = highWord((DWord)handler);
}

void clock_handler();
void keyboard_handler();
void system_call_handler();
void pagefault_handler();
void interrupt_2b_handler();

void setMSR(unsigned long msr_number, unsigned long high, unsigned long low);

void setSysenter()
{
  setMSR(0x174, 0, __KERNEL_CS);
  setMSR(0x175, 0, INITIAL_ESP);
  setMSR(0x176, 0, (unsigned long)system_call_handler);
}

void setIdt()
{
  /* Program interrups/exception service routines */
  idtR.base  = (DWord)idt;
  idtR.limit = IDT_ENTRIES * sizeof(Gate) - 1;
  
  set_handlers();

  /* ADD INITIALIZATION CODE FOR INTERRUPT VECTOR */
  setInterruptHandler(32, clock_handler, 0);
  setInterruptHandler(33, keyboard_handler, 0);
  setInterruptHandler(14, pagefault_handler, 0);
  setInterruptHandler(0x2b, interrupt_2b_handler, 3);  /* Accesible desde user */

  setSysenter();

  set_idt_reg(&idtR);
}