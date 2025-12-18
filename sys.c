/*
 * sys.c - Syscalls implementation
 */
#include <devices.h>

#include <utils.h>

#include <io.h>

#include <mm.h>

#include <mm_address.h>

#include <sched.h>

#include <p_stats.h>

#include <segment.h>

#include <errno.h>

#define LECTURA 0
#define ESCRIPTURA 1

void * get_ebp();

int check_fd(int fd, int permissions)
{
  if (permissions!=ESCRIPTURA) return -EACCES; 
  if (fd==1 || fd==10) return 0;
  return -EBADF; 
}

void user_to_system(void)
{
  update_stats(&(current()->p_stats.user_ticks), &(current()->p_stats.elapsed_total_ticks));
}

void system_to_user(void)
{
  update_stats(&(current()->p_stats.system_ticks), &(current()->p_stats.elapsed_total_ticks));
}

int sys_ni_syscall()
{
    return -ENOSYS; 
}

int sys_getpid()
{
    if (current()->in_kb_ev) return -EINPROGRESS; 
    return current()->PID;
}

int global_PID=1000;
int global_TID=1000;

int ret_from_fork()
{
  return 0;
}

int sys_fork(void)
{
  if (current()->in_kb_ev) return -EINPROGRESS; 
  struct list_head *lhcurrent = NULL;
  union task_union *uchild;
  
  /* Any free task_struct? */
  if (list_empty(&freequeue)) return -ENOMEM;

  lhcurrent=list_first(&freequeue);
  
  list_del(lhcurrent);
  
  uchild=(union task_union*)list_head_to_task_struct(lhcurrent);
  
  /* Copy the parent's task struct to child's */
  copy_data(current(), uchild, sizeof(union task_union));
  
  /* new pages dir */
  allocate_DIR((struct task_struct*)uchild);
  
  /* Allocate pages for DATA+STACK */
  int new_ph_pag, pag, i;
  page_table_entry *process_PT = get_PT(&uchild->task);
  for (pag=0; pag<NUM_PAG_DATA; pag++)
  {
    new_ph_pag=alloc_frame();
    if (new_ph_pag!=-1) /* One page allocated */
    {
      set_ss_pag(process_PT, PAG_LOG_INIT_DATA+pag, new_ph_pag);
    }
    else /* No more free pages left. Deallocate everything */
    {
      /* Deallocate allocated pages. Up to pag. */
      for (i=0; i<pag; i++)
      {
        free_frame(get_frame(process_PT, PAG_LOG_INIT_DATA+i));
        del_ss_pag(process_PT, PAG_LOG_INIT_DATA+i);
      }
      /* Deallocate task_struct */
      list_add_tail(lhcurrent, &freequeue);
      
      /* Return error */
      return -EAGAIN; 
    }
  }

  /* Copy parent's SYSTEM and CODE to child. */
  page_table_entry *parent_PT = get_PT(current());
  for (pag=0; pag<NUM_PAG_KERNEL; pag++)
  {
    set_ss_pag(process_PT, pag, get_frame(parent_PT, pag));
  }
  for (pag=0; pag<NUM_PAG_CODE; pag++)
  {
    set_ss_pag(process_PT, PAG_LOG_INIT_CODE+pag, get_frame(parent_PT, PAG_LOG_INIT_CODE+pag));
  }

  /* Copy parent's DATA to child. Use a scratch logical page outside stacks */
  int temp_page_scratch = TOTAL_PAGES - STACK_SLOT_PAGES*NR_TASKS - 1; /* 1024 - 80 - 1 = 943 */
  for (pag=NUM_PAG_KERNEL+NUM_PAG_CODE; pag<NUM_PAG_KERNEL+NUM_PAG_CODE+NUM_PAG_DATA; pag++)
  {
    /* Map one child page to parent's address space. */
    set_ss_pag(parent_PT, temp_page_scratch, get_frame(process_PT, pag));
    copy_data((void*)(pag<<12), (void*)(temp_page_scratch<<12), PAGE_SIZE);
    del_ss_pag(parent_PT, temp_page_scratch);
    /* Flush TLB for the temp mapping */
    set_cr3(get_DIR(current()));
  }

  /* Fork: el hijo debe tener la pila en las mismas direcciones lógicas que el padre */
  int slot_base = current()->user_stack_base;
  if (slot_base < 0) {
    /* Padre sin pila de usuario: error inesperado */
    list_add_tail(lhcurrent, &freequeue);
    return -EFAULT;
  }

  uchild->task.user_stack_base = slot_base;

  /* Limpia posibles restos previos en el PT del hijo para el slot de pila */
  for (pag = 0; pag < STACK_SLOT_PAGES; pag++) {
    del_ss_pag(process_PT, slot_base + pag);
  }

  /* Replicate parent's mapped stack pages (top-down inside same slot) */
  int temp_page = temp_page_scratch;  /* Scratch mapping outside stack slots */
  int slot_top = slot_base + STACK_SLOT_PAGES;

  for (pag = 0; pag < STACK_SLOT_PAGES; pag++) {
    int parent_page = slot_top - 1 - pag;
    int child_page = parent_page; /* Misma VA para el hijo */

    if (parent_PT[parent_page].bits.present == 0)
      continue; /* Page not present in parent stack slot */

    new_ph_pag = alloc_frame();
    if (new_ph_pag == -1) {
      /* Cleanup already allocated stack pages */
      for (i = 0; i < pag; i++) {
        int allocated_page = slot_top - 1 - i;
        if (process_PT[allocated_page].bits.present) {
          free_frame(get_frame(process_PT, allocated_page));
          del_ss_pag(process_PT, allocated_page);
        }
      }
      list_add_tail(lhcurrent, &freequeue);
      return -EAGAIN;
    }

    set_ss_pag(process_PT, child_page, new_ph_pag);

    /* Map child page into parent PT to copy contents */
    set_ss_pag(parent_PT, temp_page, new_ph_pag);
    copy_data((void*)(parent_page<<12), (void*)(temp_page<<12), PAGE_SIZE);
    del_ss_pag(parent_PT, temp_page);
    /* Flush TLB for the temp mapping */
    set_cr3(get_DIR(current()));
  }

  /* Final TLB flush after stack copy */
  set_cr3(get_DIR(current()));

  uchild->task.PID=++global_PID;
  uchild->task.TID=++global_TID;
  uchild->task.state=ST_READY;
  uchild->task.in_kb_ev=0;

  int register_ebp;		/* frame pointer */
  /* Map Parent's ebp to child's stack */
  register_ebp = (int) get_ebp();
  register_ebp=(register_ebp - (int)current()) + (int)(uchild);

  uchild->task.register_esp=register_ebp + sizeof(DWord);

  DWord temp_ebp=*(DWord*)register_ebp;
  /* Prepare child stack for context switch */
  uchild->task.register_esp-=sizeof(DWord);
  *(DWord*)(uchild->task.register_esp)=(DWord)&ret_from_fork;
  uchild->task.register_esp-=sizeof(DWord);
  *(DWord*)(uchild->task.register_esp)=temp_ebp;

  /* Set stats to 0 */
  init_stats(&(uchild->task.p_stats));

  /* Queue child process into readyqueue */
  uchild->task.state=ST_READY;
  list_add_tail(&(uchild->task.list), &readyqueue);
  
  return uchild->task.PID;
}

#define TAM_BUFFER 512
#define SCREEN_SIZE (80 * 25 * 2)

int sys_write(int fd, char *buffer, int nbytes) {
    if (current()->in_kb_ev) return -EINPROGRESS; 
    char localbuffer [TAM_BUFFER];
    int bytes_left;
    int ret;

    if ((ret = check_fd(fd, ESCRIPTURA)))
        return ret;
    if (nbytes < 0)
        return -EINVAL;
    if (fd == 10) {
        if (nbytes != SCREEN_SIZE)
            return -EINVAL;
        if (!access_ok(VERIFY_READ, buffer, SCREEN_SIZE))
            return -EFAULT;
        return sys_write_screen(buffer, nbytes);
    }
    if (!access_ok(VERIFY_READ, buffer, nbytes))
        return -EFAULT;
    
    bytes_left = nbytes;
    while (bytes_left > TAM_BUFFER) {
        copy_from_user(buffer, localbuffer, TAM_BUFFER);
        ret = sys_write_console(localbuffer, TAM_BUFFER);
        bytes_left-=ret;
        buffer+=ret;
    }
    if (bytes_left > 0) {
        copy_from_user(buffer, localbuffer,bytes_left);
        ret = sys_write_console(localbuffer, bytes_left);
        bytes_left-=ret;
    }
    return (nbytes-bytes_left);
}


extern int zeos_ticks;

int sys_gettime()
{
  if (current()->in_kb_ev) return -EINPROGRESS; 
  return zeos_ticks;
}

void sys_exit()
{  
  if (current()->in_kb_ev) return;
  int i;
  int pid = current()->PID;

  /* Disable interrupts during teardown to avoid scheduling threads we are killing */
  unsigned long flags;
  asm volatile("pushf; pop %0; cli" : "=r"(flags));

  page_table_entry *process_PT = get_PT(current());

  /* Terminate all threads of this process: free their user stacks and recycle task_struct */
  for (i = 0; i < NR_TASKS; i++) {
    struct task_struct *t = &task[i].task;
    if (t->PID != pid) continue;

    /* Free user stack pages for this thread (if any) */
    if (t->user_stack_base >= 0) {
      int page;
      for (page = 0; page < STACK_SLOT_PAGES; page++) {
        int logical = t->user_stack_base + page;
        if (process_PT[logical].bits.present) {
          free_frame(get_frame(process_PT, logical));
          del_ss_pag(process_PT, logical);
        }
      }
    }
    t->user_stack_base = -1;

    /* Remove from any ready/blocked queue (RUN is the current task) */
    if (t->state != ST_RUN) list_del(&(t->list));

    /* Recycle the descriptor */
    t->PID = -1;
    t->TID = -1;
    list_add_tail(&(t->list), &freequeue);
  }

  /* Free shared DATA pages of the process */
  for (i = 0; i < NUM_PAG_DATA; i++) {
    free_frame(get_frame(process_PT, PAG_LOG_INIT_DATA + i));
    del_ss_pag(process_PT, PAG_LOG_INIT_DATA + i);
  }

  /* Restore interrupt flag if it was set */
  if (flags & 0x200) asm volatile("sti");

  /* Switch to next runnable task */
  sched_next_rr();
}

/* System call to force a task switch */
int sys_yield()
{
  if (current()->in_kb_ev) return -EINPROGRESS; 
  force_task_switch();
  return 0;
}

extern int remaining_quantum;

int sys_get_stats(int pid, struct stats *st)
{
  if (current()->in_kb_ev) return -EINPROGRESS; 
  int i;
  
  if (!access_ok(VERIFY_WRITE, st, sizeof(struct stats))) return -EFAULT; 
  
  if (pid<0) return -EINVAL;
  // Revisar funcionamiento pq deja de haber PIDs unicos, solo se devuelve el primero
  for (i=0; i<NR_TASKS; i++)
  {
    if (task[i].task.PID==pid)
    {
      task[i].task.p_stats.remaining_ticks=remaining_quantum;
      copy_to_user(&(task[i].task.p_stats), st, sizeof(struct stats));
      return 0;
    }
  }
  return -ESRCH; /*ESRCH */
}

int sys_thread_create(void (*function)(void* arg), void* parameter, void* pthread_wrapper) {
    if (current()->in_kb_ev) return -EINPROGRESS; 
    if (list_empty(&freequeue)) return -ENOMEM;
    struct list_head *l = list_first(&freequeue);
    list_del(l);
    struct task_struct *c = list_head_to_task_struct(l);
    union task_union *uc = (union task_union*)c;

    // Copiar el task_union de current al nuevo thread
    copy_data(current(), uc, sizeof(union task_union));
    c->TID = ++global_TID;

    // Buscar espacio libre para pila de usuario (8 páginas alineadas)
    page_table_entry *PT = get_PT(c);
    c->user_stack_base = search_free_page(PT, STACK_SLOT_PAGES);
    if (c->user_stack_base < 0) {
        // No hay espacio para la pila del thread
        list_add_tail(l, &freequeue);
        return -ENOMEM;
    }
    
    // Alocar frames para pila de usuario del thread (STACK_INITIAL_PAGES páginas)
    int frames[STACK_INITIAL_PAGES];
    int i;
    for (i = 0; i < STACK_INITIAL_PAGES; i++) {
        frames[i] = alloc_frame();
        if (frames[i] == -1) {
            // Liberar frames ya alocados
            int j;
            for (j = 0; j < i; j++) free_frame(frames[j]);
            list_add_tail(l, &freequeue);
            return -ENOMEM;
        }
    }
    
    // Mapear frames en la tabla de páginas (compartida con el proceso)
    // Las páginas van en el tope del slot
    for (i = 0; i < STACK_INITIAL_PAGES; i++) {
        int page = c->user_stack_base + STACK_SLOT_PAGES - 1 - i;
        set_ss_pag(PT, page, frames[i]);
    }
    
    // Mapear temporalmente la página del tope para escribir TLS y parámetros
    page_table_entry *current_PT = get_PT(current());
    int temp_page = TOTAL_PAGES - STACK_SLOT_PAGES * NR_TASKS - 1;  // scratch fuera de slots (como en fork)
    set_ss_pag(current_PT, temp_page, frames[0]);  // frames[0] es el tope
    set_cr3(get_DIR(current())); /* flush TLB after temp mapping */
    
    // Configurar el TLS + el paso de parámetros
    // TLS está en el tope fijo del SLOT (no de la página actual)
    int *slot_top = (int*)((temp_page << 12) + PAGE_SIZE);
    
    // TLS en el tope del slot
    struct tls *tls_ptr = (struct tls*)(slot_top) - 1;
    tls_ptr->errno = 0;
    
    // Parámetros para pthread_wrapper (debajo del TLS)
    int *params = (int*)tls_ptr;
    params[-1] = (int)parameter;     // arg2 para pthread_wrapper
    params[-2] = (int)function;      // arg1 para pthread_wrapper
    params[-3] = 0;                  // return address (fake)
    
    del_ss_pag(current_PT, temp_page);
    set_cr3(get_DIR(current())); /* flush TLB after unmap */

    // ESP apunta a ret addr: tope del slot - sizeof(tls) - 12
    unsigned long user_esp = ((c->user_stack_base + STACK_SLOT_PAGES) << 12) - sizeof(struct tls) - 12;
    
    // CTX_HW para iret (el thread salta directamente a usuario)
    uc->stack[KERNEL_STACK_SIZE - 1] = __USER_DS;                        // SS
    uc->stack[KERNEL_STACK_SIZE - 2] = user_esp;                         // ESP
    uc->stack[KERNEL_STACK_SIZE - 3] = 0x200;                            // EFLAGS (IF=1)
    uc->stack[KERNEL_STACK_SIZE - 4] = __USER_CS;                        // CS
    uc->stack[KERNEL_STACK_SIZE - 5] = (unsigned long)pthread_wrapper;   // EIP
    
    // switch_stack: pop ebp, ret -> iret_to_user -> iret a pthread_wrapper
    extern void iret_to_user(void);
    uc->stack[KERNEL_STACK_SIZE - 6] = (unsigned long)&iret_to_user;     // ret addr
    uc->stack[KERNEL_STACK_SIZE - 7] = 0;                                // fake ebp
    
    c->register_esp = (unsigned long)&uc->stack[KERNEL_STACK_SIZE - 7];

    c->state = ST_READY;
    list_add_tail(&(c->list), &readyqueue);

    return c->TID;
}

int sys_thread_exit(void) {
    if (current()->in_kb_ev) return -EINPROGRESS; 
    int my_pid = current()->PID;
    int i;
    
    // Contar cuántos threads del mismo proceso existen (incluyéndome)
    int thread_count = 0;
    for (i = 0; i < NR_TASKS; i++) {
        if (task[i].task.PID == my_pid) {
            thread_count++;
        }
    }
    
    // Si soy el único thread del proceso, terminar el proceso completo
    if (thread_count <= 1) {
        sys_exit();
        return 0;  // nunca llega aquí
    }
    
    // Hay más threads, solo terminar este thread
    // Liberar todas las páginas de la pila del thread
    page_table_entry *PT = get_PT(current());
    int stack_base = current()->user_stack_base;
    
    if (stack_base >= 0) {
        for (i = 0; i < STACK_SLOT_PAGES; i++) {
            int page = stack_base + i;
            if (PT[page].bits.present) {
                free_frame(get_frame(PT, page));
                del_ss_pag(PT, page);
            }
        }
    }
    
    current()->user_stack_base = -1;
    list_add_tail(&(current()->list), &freequeue);
    current()->PID = -1;
    current()->TID = -1;
    
    sched_next_rr(); // nunca retorna
    return 0;
}

int sys_keyboard_event(void (*func)(char key, int pressed), void (*keyboard_event_wrapper)(void (*func)(char key, int pressed))) {
    if (current()->in_kb_ev) return -EINPROGRESS; 
    // Validar puntero NULL
    if (func == NULL) return -EINVAL;
    
    // No asignar memoria si ya la tiene
    if (current()->kb_ev == NULL) {
        page_table_entry *PT = get_PT(current());
        // Asignar memoria para el contenido del puntero kb_ev
        int kb_ev_base = search_free_page(PT, 1);
        if (kb_ev_base < 0) return -ENOMEM;

        int frame = alloc_frame();
        if (frame < 0) return -ENOMEM;

        set_ss_pag(PT, kb_ev_base, frame);
        
        // Asignar memoria a la pila auxiliar (STACK_INITIAL_PAGES páginas)
        int aux_stack_base = search_free_page(PT, STACK_SLOT_PAGES);
        if (aux_stack_base < 0) {
            // Liberar el frame del struct antes de retornar error
            del_ss_pag(PT, kb_ev_base);
            free_frame(frame);
            return -ENOMEM;
        }
        
        int frames[STACK_INITIAL_PAGES];
        int i;
        for (i = 0; i < STACK_INITIAL_PAGES; i++) {
            frames[i] = alloc_frame();
            if (frames[i] == -1) {
                // Liberar frames ya alocados de la pila auxiliar
                int j;
                for (j = 0; j < i; j++) free_frame(frames[j]);
                // Liberar también el frame del struct
                del_ss_pag(PT, kb_ev_base);
                free_frame(frame);
                return -ENOMEM;
            }
        }
        
        // Mapear frames en la tabla de páginas
        // Las páginas van en el tope del slot
        for (i = 0; i < STACK_INITIAL_PAGES; i++) {
            int page = aux_stack_base + STACK_SLOT_PAGES - 1 - i;
            set_ss_pag(PT, page, frames[i]);
        }
        current()->kb_ev = (struct keyboard_event*)(kb_ev_base << 12);
        current()->kb_ev->stack_base = aux_stack_base;
    }
    
    // Registrar la función
    current()->kb_ev->func = func;
    current()->kb_ev->wrapper = keyboard_event_wrapper;
    
    return 0;
}

int sys_wait_for_tick() {
    if (current()->in_kb_ev) return -EINPROGRESS;
    
    update_process_state_rr(current(), &clkqueue);
    
    /* Force a context switch to another thread */
    sched_next_rr();
    
    /* This will return after being unblocked by the clock interrupt */
    return 0;
}