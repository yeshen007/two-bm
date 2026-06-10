#include "types.h"
#include "bmlog.h"
#include "memlib.h"


char *mem_heap;     /* 指向堆的第一个字节 */ 
char *mem_brk;      /* 指向当前堆的最后一个字节的后面一个字节 */
char *mem_max_addr; /* 指向最大堆的最后一个字节的后面一个字节 */

#define CPU0_START_HEAP 0x30000000	 	/* 0核堆的mem_heap */
#define CPU0_MAX_HEAP   0x40000000		/* 0核堆的mem_max_addr */

#define CPU1_START_HEAP 0x0E000000		/* 1核堆的mem_heap */
#define CPU1_MAX_HEAP   0x1E000000		/* 1核堆的mem_max_addr */

#define MAX_HEAP 0x10000000 		/* 256M，0核和1核的最大堆空间 */

#define CPU0			/* 这是0核 */

/* 
 * 初始化堆内存地址空间
 */
void mem_init(void)    
{
#ifdef CPU0
    mem_heap = (char *)CPU0_START_HEAP;
#endif
#ifdef CPU1
    mem_heap = (char *)CPU1_START_HEAP;
#endif 
    mem_brk = (char *)mem_heap;               
    mem_max_addr = (char *)(mem_heap + MAX_HEAP);     
}

/* 
* sbrk函数的替代品，延伸当前堆incr字节
* 即将mem_brk增加incr字节
* 返回之前的mem_brk,即新分配的堆空间的第一字节地址
*/       
void *mem_sbrk(int incr)
{
    char *old_brk = mem_brk;
    if ( (incr < 0) || ((mem_brk + incr) > mem_max_addr)) {
		uartprintf("ERROR: mem_sbrk failed. Ran out of memory...\n");
		return NULL;
    }
    mem_brk += incr;	
    return (void *)old_brk;    
}

