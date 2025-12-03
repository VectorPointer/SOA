#ifndef MM_ADDRESS_H
#define MM_ADDRESS_H

#define ENTRY_DIR_PAGES       0

#define TOTAL_PAGES 1024
#define NUM_PAG_KERNEL 256
#define PAG_LOG_INIT_CODE (L_USER_START>>12)
#define FRAME_INIT_CODE (PH_USER_START>>12)
#define NUM_PAG_CODE 8
#define PAG_LOG_INIT_DATA (PAG_LOG_INIT_CODE+NUM_PAG_CODE)
#define NUM_PAG_DATA 20
#define PAGE_SIZE 0x1000

/* Memory distribution */
/***********************/


#define KERNEL_START     0x10000
#define L_USER_START        0x100000
#define PH_USER_START       0x100000
#define USER_ESP	L_USER_START+(NUM_PAG_CODE+NUM_PAG_DATA)*0x1000-16

#define USER_FIRST_PAGE	(L_USER_START>>12)

/* User stack slots for threads */
#define STACK_SLOT_PAGES    8       /* 8 páginas por slot (32KB max) */
#define STACK_INITIAL_PAGES 2       /* 2 páginas iniciales (8KB) */
#define STACK_SLOT_TOP      0x400   /* Página lógica 1024 = 4MB, primera página no usable */
/* Slot N: páginas [STACK_SLOT_TOP - (N+1)*STACK_SLOT_PAGES, STACK_SLOT_TOP - N*STACK_SLOT_PAGES) */
#define STACK_SLOT_BASE(n)  (STACK_SLOT_TOP - ((n)+1)*STACK_SLOT_PAGES)

#define PH_PAGE(x) (x>>12)

#endif

