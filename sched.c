/*
 * sched.c - initializes struct for task 0 anda task 1
 */

#include <sched.h>
#include <mm.h>
#include <io.h>

union task_union task[NR_TASKS]
  __attribute__((__section__(".data.task")));

struct task_struct *list_head_to_task_struct(struct list_head *l)
{
  return list_entry( l, struct task_struct, list);
}

extern struct list_head blocked;

struct list_head freequeue;
struct list_head readyqueue;
struct task_struct* idle_process;	// task 0

DWord* getEbp();
void setEsp(DWord* k_esp);
void writeMSR(int msr, DWord tss);

/* get_DIR - Returns the Page Directory address for task 't' */
page_table_entry * get_DIR (struct task_struct *t) 
{
	return t->dir_pages_baseAddr;
}

/* get_PT - Returns the Page Table address for task 't' */
page_table_entry * get_PT (struct task_struct *t) 
{
	return (page_table_entry *)(((unsigned int)(t->dir_pages_baseAddr->bits.pbase_addr))<<12);
}


int allocate_DIR(struct task_struct *t) 
{
	int pos;

	pos = ((int)t-(int)task)/sizeof(union task_union);

	t->dir_pages_baseAddr = (page_table_entry*) &dir_pages[pos]; 

	return 1;
}

void cpu_idle(void)
{
	__asm__ __volatile__("sti": : :"memory");

	while(1)
	{
	;
	}
}

void init_freequeue(void) {
	INIT_LIST_HEAD(&freequeue);
	for (int i = 0; i < NR_TASKS; ++i) {
		list_add_tail(&task[i].task.list, &freequeue);
	}
}

void init_readyqueue(void) {
	INIT_LIST_HEAD(&readyqueue);
}

void init_idle (void)
{
	// Eliminar de la freequeue el primer elemento para usarlo en el idle
	struct list_head * e = list_first( &freequeue );
	list_del(e);
	
	// Inicializa la primera task_struct a partir de la freequeue
	struct task_struct* re = list_head_to_task_struct(e);
	re->PID = 0;
	allocate_DIR(re);

	// Inserta @cpu_idle al final del stack
	union task_union* aux = (union task_union*)re;
	aux->stack[KERNEL_STACK_SIZE - 1] = (unsigned long int)cpu_idle;
	aux->stack[KERNEL_STACK_SIZE - 2] = 0;
	re->k_esp = &aux->stack[KERNEL_STACK_SIZE - 2];
	idle_process = re;
}

void init_task1(void)
{
	struct list_head * e = list_first( &freequeue );
	list_del(e);
	struct task_struct* re = list_head_to_task_struct(e);
	re->PID = 1;
	allocate_DIR(re);
	set_user_pages(re);
	union task_union* aux = (union task_union*)re;
	tss.esp0 = (unsigned long)&aux->stack[KERNEL_STACK_SIZE];
        set_cr3(re->dir_pages_baseAddr);	
}


void init_sched()
{
	init_freequeue();
	init_readyqueue();

}

struct task_struct* current()
{
  int ret_value;
  
  __asm__ __volatile__(
  	"movl %%esp, %0"
	: "=g" (ret_value)
  );
  return (struct task_struct*)(ret_value&0xfffff000);
}

void inner_task_switch(union task_union* new) {
	tss.esp0 = KERNEL_ESP(new);
	writeMSR(0x175, tss.esp0);
	set_cr3(new->task.dir_pages_baseAddr);
	current()->k_esp = getEbp();
	setEsp(new->task.k_esp);

}
