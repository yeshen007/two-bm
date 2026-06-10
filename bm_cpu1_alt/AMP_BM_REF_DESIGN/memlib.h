#ifndef MEM_INCLUDED
#define MEM_INCLUDED

extern char *mem_heap;     
extern char *mem_brk;     
extern char *mem_max_addr; 

void mem_init(void);               
void *mem_sbrk(int incr);


#endif
