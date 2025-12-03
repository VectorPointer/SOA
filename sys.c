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
  if (fd!=1) return -EBADF; 
  if (permissions!=ESCRIPTURA) return -EACCES; 
  return 0;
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
  /* Copy parent's DATA to child. We will use TOTAL_PAGES-1 as a temp logical page to map to */
  for (pag=NUM_PAG_KERNEL+NUM_PAG_CODE; pag<NUM_PAG_KERNEL+NUM_PAG_CODE+NUM_PAG_DATA; pag++)
  {
    /* Map one child page to parent's address space. */
    set_ss_pag(parent_PT, pag+NUM_PAG_DATA, get_frame(process_PT, pag));
    copy_data((void*)(pag<<12), (void*)((pag+NUM_PAG_DATA)<<12), PAGE_SIZE);
    del_ss_pag(parent_PT, pag+NUM_PAG_DATA);
  }
  /* Deny access to the child's memory space */
  set_cr3(get_DIR(current()));

  uchild->task.PID=++global_PID;
  uchild->task.TID=++global_TID;
  uchild->task.thread_count=0; // Nuevo proceso empieza con 0 threads adicionales
  uchild->task.state=ST_READY;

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

int sys_write(int fd, char *buffer, int nbytes) {
char localbuffer [TAM_BUFFER];
int bytes_left;
int ret;

    if ((ret = check_fd(fd, ESCRIPTURA)))
        return ret;
    if (nbytes < 0)
        return -EINVAL;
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
  return zeos_ticks;
}

void sys_exit()
{  
  int i;

  page_table_entry *process_PT = get_PT(current());

  // Deallocate all the propietary physical pages
  for (i=0; i<NUM_PAG_DATA; i++)
  {
    free_frame(get_frame(process_PT, PAG_LOG_INIT_DATA+i));
    del_ss_pag(process_PT, PAG_LOG_INIT_DATA+i);
  }
  
  /* Free task_struct */
  list_add_tail(&(current()->list), &freequeue);
  
  current()->PID=-1;
  current()->TID=-1;
  
  /* Restarts execution of the next process */
  sched_next_rr();
}

/* System call to force a task switch */
int sys_yield()
{
  force_task_switch();
  return 0;
}

extern int remaining_quantum;

int sys_get_stats(int pid, struct stats *st)
{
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
    if (list_empty(&freequeue)) return -ENOMEM;
    struct list_head *l = list_first(&freequeue);
    list_del(l);
    struct task_struct *c = list_head_to_task_struct(l);
    union task_union *uc = (union task_union*)c;

    // Copiar el task_union de current al nuevo thread
    copy_data(current(), uc, sizeof(union task_union));
    c->TID = ++global_TID;

    // Alocar frame para pila de usuario del thread
    int user_frame = alloc_frame();
    if (user_frame == -1) {
        list_add_tail(l, &freequeue);
        return -ENOMEM;
    }
    
    int thread_stack_page = PAG_LOG_INIT_DATA + NUM_PAG_DATA;
    
    // Mapear frame en tabla de páginas del thread
    page_table_entry *thread_PT = get_PT(c);
    set_ss_pag(thread_PT, thread_stack_page, user_frame);
    
    // Mapear temporalmente para escribir
    page_table_entry *current_PT = get_PT(current());
    set_ss_pag(current_PT, thread_stack_page + 1, user_frame);
    
   // Configurar el TLS  + el paso de parametros 
    int *page_top = (int*)(((thread_stack_page + 1) << 12) + PAGE_SIZE);
    
    // TLS en el tope de la página
    struct tls *tls_ptr = (struct tls*)(page_top) - 1;  // Justo antes del tope
    tls_ptr->errno = 0;
    
    // Parámetros para pthread_wrapper (debajo del TLS)
    int *params = (int*)tls_ptr;
    params[-1] = (int)parameter;     // arg2 para pthread_wrapper
    params[-2] = (int)function;      // arg1 para pthread_wrapper
    params[-3] = 0;                  // return address (fake)
    
    del_ss_pag(current_PT, thread_stack_page + 1);
    set_cr3(get_DIR(current()));

    // ESP apunta a ret addr (tope - sizeof(tls) - 12)
    unsigned long user_esp = (thread_stack_page << 12) + PAGE_SIZE - sizeof(struct tls) - 12;
    
    // CTX_HW para iret
    uc->stack[KERNEL_STACK_SIZE - 1] = __USER_DS;
    uc->stack[KERNEL_STACK_SIZE - 2] = user_esp;
    uc->stack[KERNEL_STACK_SIZE - 3] = 0x200;
    uc->stack[KERNEL_STACK_SIZE - 4] = __USER_CS;
    uc->stack[KERNEL_STACK_SIZE - 5] = (unsigned long)pthread_wrapper;
    
    // CTX_SW (SAVE_ALL)
    uc->stack[KERNEL_STACK_SIZE - 6]  = __USER_DS;
    uc->stack[KERNEL_STACK_SIZE - 7]  = __USER_DS;
    uc->stack[KERNEL_STACK_SIZE - 8]  = __USER_DS;
    uc->stack[KERNEL_STACK_SIZE - 9]  = __USER_DS;
    uc->stack[KERNEL_STACK_SIZE - 10] = 0;
    uc->stack[KERNEL_STACK_SIZE - 11] = 0;
    uc->stack[KERNEL_STACK_SIZE - 12] = 0;
    uc->stack[KERNEL_STACK_SIZE - 13] = 0;
    uc->stack[KERNEL_STACK_SIZE - 14] = 0;
    uc->stack[KERNEL_STACK_SIZE - 15] = 0;
    uc->stack[KERNEL_STACK_SIZE - 16] = 0;
    
    // switch_stack: pop ebp, ret -> ret_from_thread -> RESTORE_ALL + iret
    extern void ret_from_thread(void);
    uc->stack[KERNEL_STACK_SIZE - 17] = (unsigned long)&ret_from_thread;
    uc->stack[KERNEL_STACK_SIZE - 18] = 0;
    
    c->register_esp = (unsigned long)&uc->stack[KERNEL_STACK_SIZE - 18];

    c->state = ST_READY;
    c->thread_count = 0; // Los threads hijos no tienen su propio contador
    current()->thread_count++; // Incrementar contador del proceso padre
    list_add_tail(&(c->list), &readyqueue);

    return c->TID;
}

int sys_thread_exit(void) {
    // Buscar el thread principal (el que tiene thread_count > 0)
    int my_pid = current()->PID;
    struct task_struct *main_thread = NULL;
    int i;
    for (i = 0; i < NR_TASKS; i++) {
        if (task[i].task.PID == my_pid && task[i].task.thread_count > 0) {
            main_thread = &task[i].task;
            break;
        }
    }
    
    // Si soy el único thread (thread principal sin hijos), terminar proceso
    if (main_thread == NULL || (main_thread == current() && main_thread->thread_count == 0)) {
        sys_exit();
        return 0;
    }
    
    // Decrementar contador si existe thread principal
    if (main_thread != NULL && main_thread != current()) {
        main_thread->thread_count--;
    }
    
    // Liberar pila del thread
    page_table_entry *thread_PT = get_PT(current());
    int thread_stack_page = PAG_LOG_INIT_DATA + NUM_PAG_DATA;
    
    if (thread_PT[thread_stack_page].bits.present) {
        free_frame(get_frame(thread_PT, thread_stack_page));
        del_ss_pag(thread_PT, thread_stack_page);
    }
    
    list_add_tail(&(current()->list), &freequeue);
    current()->PID = -1;
    current()->TID = -1;
    
    sched_next_rr(); // nunca retorna
    return 0;
}