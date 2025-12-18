/*
 * sched.h - Estructures i macros pel tractament de processos
 */

#ifndef __SCHED_H__
#define __SCHED_H__

#include <list.h>
#include <types.h>
#include <mm_address.h>
#include <stats.h>


#define NR_TASKS      10
#define KERNEL_STACK_SIZE	1024

enum state_t { ST_RUN, ST_READY, ST_BLOCKED };

struct keyboard_event {
  int stack_base;
  void (*wrapper)(void (*func)(char key, int pressed));
  void (*func)(char key, int pressed);
  unsigned long saved_regs[11];  /* gs, fs, es, ds, eax, ebp, edi, esi, edx, ecx, ebx */
};

struct task_struct {
  int PID;			/* Process ID. This MUST be the first field of the struct. */
  int TID;          /* Thread ID. Único para cada thread. */
  page_table_entry * dir_pages_baseAddr;
  int user_stack_base;  /* Página lógica base del slot de pila de usuario */
  struct list_head list;	/* Task struct enqueuing */
  int register_esp;		/* position in the stack */
  enum state_t state;		/* State of the process */
  int total_quantum;		/* Total quantum of the process */
  struct stats p_stats;		/* Process stats */
  struct keyboard_event* kb_ev;
  int in_kb_ev;     // booleano que indica si esta en el keyboard_event
  int user_esp;
  int user_eip;     // eip que sobreescribimos en keyboard_routine
};

struct tls {
  int errno;
};

union task_union {
  struct task_struct task;
  unsigned long stack[KERNEL_STACK_SIZE];    /* pila de sistema, per procés */
};

extern union task_union protected_tasks[NR_TASKS+2];
extern union task_union *task; /* Vector de tasques */
extern struct task_struct *idle_task;
extern unsigned long task1_user_esp;  /* ESP inicial de task1 en su slot de pila */


#define KERNEL_ESP(t)       	(DWord) &(t)->stack[KERNEL_STACK_SIZE]

#define INITIAL_ESP       	KERNEL_ESP(&task[1])

#define DEFAULT_QUANTUM 10

extern struct list_head freequeue;
extern struct list_head readyqueue;
extern struct list_head clkqueue;

/* Inicialitza les dades del proces inicial */
void init_task1(void);

void init_idle(void);

void init_sched(void);

void schedule(void);

void handle_clkqueue(void);

struct task_struct * current();

void task_switch(union task_union*t);
void switch_stack(int * save_sp, int new_sp);

void sched_next_rr(void);

void force_task_switch(void);

struct task_struct *list_head_to_task_struct(struct list_head *l);

int allocate_DIR(struct task_struct *t);

page_table_entry * get_PT (struct task_struct *t) ;

page_table_entry * get_DIR (struct task_struct *t) ;

void setMSR(unsigned long msr_number, unsigned long high, unsigned long low);

/* Headers for the scheduling policy */
void sched_next_rr();
void update_process_state_rr(struct task_struct *t, struct list_head *dest);
int needs_sched_rr();
void update_sched_data_rr();

void init_stats(struct stats *s);

#endif  /* __SCHED_H__ */
