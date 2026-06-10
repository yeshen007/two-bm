#include <string.h>
#include "memlib.h"
#include "mm.h"
#include "types.h"
#include "bmlog.h"

#define WSIZE       4       /* 一个字包含4字节，每个块的头部和尾部都是一个字 */ 
#define DSIZE       8       /* 双字包含8字节 */
#define CHUNKSIZE  (1<<12)  /* 4KB,拓展堆时默认使用的长度，单位字节 */ 

#define MAX(x, y) ((x) > (y) ? (x) : (y))  

/* 将块长度和分配位打包进一个字 */
#define PACK(size, alloc)  ((size) | (alloc)) 

/* 读和写地址p的一个字 */
#define GET(p)       (*(unsigned int *)(p))           
#define PUT(p, val)  (*(unsigned int *)(p) = (val))    

/* 读取块头部或尾部地址p处额的块长度和分配位 */
#define GET_SIZE(p)  (GET(p) & ~0x7)                  
#define GET_ALLOC(p) (GET(p) & 0x1)                   

/* 给出块的负载首地址bp, 分别计算出块头部和尾部地址 */
#define HDRP(bp)       ((char *)(bp) - WSIZE)                      
#define FTRP(bp)       ((char *)(bp) + GET_SIZE(HDRP(bp)) - DSIZE) 

/* 给出块的负载首地址bp, 分别计算出下一块和前一块的负载首地址 */
#define NEXT_BLKP(bp)  ((char *)(bp) + GET_SIZE(((char *)(bp) - WSIZE)))    
#define PREV_BLKP(bp)  ((char *)(bp) - GET_SIZE(((char *)(bp) - DSIZE))) 

#define NEXT_FIT


static char *heap_listp = NULL;  /* 指向预言块 */  
#ifdef NEXT_FIT
static char *rover = NULL;           /* 下一次适配的追踪指针 */
#endif


static void *extend_heap(size_t words);
static void *find_fit(size_t asize);
static void place(void *bp, size_t asize);
static void *coalesce(void *bp);




/* 
 * 创建并初始化堆
 */    
int mm_init(void) 
{
	/* 首先初始化堆内存地址空间 */
	mem_init();

    /* 创建一个空堆 */
	heap_listp = mem_heap;
    PUT(heap_listp, 0);                          // 堆头块初始化 
    PUT(heap_listp + (1*WSIZE), PACK(DSIZE, 1)); // 预言块头部初始化 
    PUT(heap_listp + (2*WSIZE), PACK(DSIZE, 1)); // 预言块尾部初始化 
    PUT(heap_listp + (3*WSIZE), PACK(0, 1));     // 堆尾块初始化 
    heap_listp += (2*WSIZE);                     // list_listp初始化指向预言块
	mem_brk = heap_listp + (2*WSIZE);			 // mem_brk初始化指向当前堆的
												 // 最后一个字节的后面一个字节

#ifdef NEXT_FIT
    rover = heap_listp;							 // rover初始化 
#endif

    /* 给空堆增加一个CHUNKSIZE字节的空闲块 */
    if (extend_heap(CHUNKSIZE/WSIZE) == NULL) 
        return -1;

    return 0;
}



/* 
 * 分配一个负载至少为size字节的内存块，返回分配到的块的负载首地址 
 */
void *mm_malloc(size_t size) 
{
    size_t asize;      // 将size调整后的整个块的字节数，包括头部和尾部，而size只是负载 
    size_t extendsize; // 如果没找到合适的空闲块则新分配extendsize字节的堆 
    char *bp;      	   // 块指针，指向负载的首地址 

    /* 如果用户没有初始化堆，则初始化堆 */
    if (heap_listp == NULL) {
        mm_init();
    }

    /* 忽略非法申请 */
    if (size == 0)
        return NULL;

     /* 将size加上块头和块尾后并对齐得到最小16字节，8字节对齐的块大小asize字节 */
    if (size <= DSIZE)                                          
        asize = 2*DSIZE;                                        
    else
        asize = DSIZE * ((size + DSIZE-1) / DSIZE) + DSIZE; 

    /* 在空闲链表中利用下一次适配算法搜索到第一个负载至少为asize的空闲块 */
    if ((bp = find_fit(asize)) != NULL) {  
        place(bp, asize);   	 //以bp为负载首地址，asize为块大小放置分配块                
        return bp;				 //返回bp给用户使用
    }


    /* 如果没找到合适的空闲块，那就申请一块额外的堆并放置asize的分配块 */
    extendsize = MAX(asize,CHUNKSIZE);     // 额外申请的堆大小           
    if ((bp = extend_heap(extendsize/WSIZE)) == NULL) 
        return NULL;                                 
  
    place(bp, asize);       	//以bp为负载首地址，asize为块大小放置分配块   

    return bp;					//返回bp给用户使用
} 



void *mm_calloc (size_t count, size_t nbytes)
{
	size_t csize;
	void *newptr;
	
	csize = count * nbytes;

	/* 8字节对齐 */
	csize = DSIZE * ((csize + DSIZE - 1) / DSIZE);

	newptr = mm_malloc(csize);
	if (newptr == NULL)
		return NULL;

	memset(newptr, 0, csize);
	return newptr;
}

void *mm_realloc(void *ptr, size_t size)
{
    size_t oldsize;
    void *newptr;

    /* If size == 0 then this is just free, and we return NULL. */
    if(size == 0) {
        mm_free(ptr);
        return 0;
    }

    /* If oldptr is NULL, then this is just malloc. */
    if(ptr == NULL) {
        return mm_malloc(size);
    }

    newptr = mm_malloc(size);

    /* If realloc() fails the original block is left untouched  */
    if(!newptr) {
        return NULL;
    }

    /* Copy the old data. */
    oldsize = GET_SIZE(HDRP(ptr));
    if (size < oldsize) 
		oldsize = size;
    memcpy(newptr, ptr, oldsize);

    /* Free the old block. */
    mm_free(ptr);

    return newptr;	

}



/* 
 * 释放一个bp指定负载的内存块， 
 * 这个要释放的块必须是通过mm_malloc或者
 * mm_malloc的包装函数调用得到的，否则会破坏内存数据
 */
void mm_free(void *bp)
{
    size_t size = GET_SIZE(HDRP(bp));	//获取所要释放的块的大小
    PUT(HDRP(bp), PACK(size, 0));		//将块头部分配位置0
    PUT(FTRP(bp), PACK(size, 0));		//将块尾部分配位置0
    coalesce(bp);						//将释放得到的空闲块与可能存在的相邻空闲块合并
}


/* 
 * 导出给用户使用的extend_heap封装
 */
void *mm_sbrk(size_t bytes)
{	
	char *bp = NULL;
	size_t words;
	words = (bytes + WSIZE - 1) / WSIZE; 
	
	bp = (char *)extend_heap(words);
	return (void *)bp;
}



/* 
 * 延长堆并返回新空闲块地址,可能是经过合并后的
 */
static void *extend_heap(size_t words) 
{
    char *bp;
    size_t size;

    /* 分配一个双字对齐的新堆空间 */
    size = (words % 2) ? (words+1) * WSIZE : words * WSIZE; 
    if ((bp = mem_sbrk(size)) == NULL)  
        return NULL;                                       

    /* 初始化新的空闲块的头部和尾部以及新堆尾块 */
    PUT(HDRP(bp), PACK(size, 0));         // 初始化新空闲块头部  
    PUT(FTRP(bp), PACK(size, 0));         // 初始化新空闲块尾部 
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0, 1)); // 新堆尾块 

    /* 如果新空闲块的前一块是空闲块则合并 */
    return coalesce(bp);  

}



/* 
 * 找到一个至少为asize字节大小的空闲块 
 */
static void *find_fit(size_t asize)
{
#ifdef NEXT_FIT 	/* 下一次适配搜索 */
    /* 
     * 获取上次rover停留的地址，即可能是上一次搜索到的空闲块用来
     * 放置分配块的负载首地址，也可能是后文调用mm_free释放后得到
     * 空闲块再经过合并后的最终空闲块的负载首地址
     * 也就是说rover根据mm_malloc和mm_free而移动
     */
    char *oldrover = rover;

    /* 从oldrover搜索到链表结尾来找到第一个满足要求的空闲块 */
    for ( ; GET_SIZE(HDRP(rover)) > 0; rover = NEXT_BLKP(rover))
        if (!GET_ALLOC(HDRP(rover)) && (asize <= GET_SIZE(HDRP(rover))))
            return rover;  //返回找到的空闲块负载首地址

    /* 如果上一步没有找到，则再从链表开头搜索到oldrover来找到第一个满足要求的空闲块 */
    for (rover = heap_listp; rover < oldrover; rover = NEXT_BLKP(rover))
        if (!GET_ALLOC(HDRP(rover)) && (asize <= GET_SIZE(HDRP(rover))))
            return rover;  //返回找到的空闲块负载首地址

    return NULL;  // 没有找到合适空闲块
#else 	/* 第一次适配搜索 */
    void *bp;

    for (bp = heap_listp; GET_SIZE(HDRP(bp)) > 0; bp = NEXT_BLKP(bp)) {
        if (!GET_ALLOC(HDRP(bp)) && (asize <= GET_SIZE(HDRP(bp)))) {
            return bp;
        }
    }
    return NULL; 
#endif

}



/* 
 * 将整块大小为asize的分配块放置到bp为负载首地址的空闲块中 
 * 然后分割余下的空闲块,此时传进来的asize一定小于等于bp空闲块负载
 */
static void place(void *bp, size_t asize)
{
    size_t csize = GET_SIZE(HDRP(bp));   //获取空闲块长度

    /* 如果余下的空闲块至少有16字节则分割成一个独立的新空闲块，否则全部用来放置分配块 */
    if ((csize - asize) >= (2*DSIZE)) {  /* 还可以分割 */
        PUT(HDRP(bp), PACK(asize, 1));			//初始化新分配块头部 
        PUT(FTRP(bp), PACK(asize, 1));			//初始化新分配块尾部
        bp = NEXT_BLKP(bp);						//余下的新空闲块负载首地址
        PUT(HDRP(bp), PACK(csize-asize, 0));	//初始化分割出的新空闲块头部
        PUT(FTRP(bp), PACK(csize-asize, 0));	//初始化分割出的新空闲块头部
    } else { 		 /* 不可以分割 */
        PUT(HDRP(bp), PACK(csize, 1));			//初始化新分配块头部
        PUT(FTRP(bp), PACK(csize, 1));			//初始化新分配块尾部
    }
}



/*
 * 将bp指定负载的空闲块与相邻空闲块合并，
 * 返回合并得到的空闲块的负载首地址
 */
static void *coalesce(void *bp) 
{
    size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp)));	//前一块的分配状态
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp))); //后一块的分配状态
    size_t size = GET_SIZE(HDRP(bp));					//当前空闲块的大小

    if (prev_alloc && next_alloc) {           	 /* 情况 1 */
        return bp;
    } else if (prev_alloc && !next_alloc) {      /* 情况 2 */
        size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
        PUT(HDRP(bp), PACK(size, 0));
        PUT(FTRP(bp), PACK(size,0));
    } else if (!prev_alloc && next_alloc) {      /* 情况 3 */
        size += GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(FTRP(bp), PACK(size, 0));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp);
    } else {                                     /* 情况 4 */
        size += GET_SIZE(HDRP(PREV_BLKP(bp))) + 
            GET_SIZE(FTRP(NEXT_BLKP(bp)));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp);
    }
   
#ifdef NEXT_FIT
    /* 如果rover指向合并后的空闲块内部，则需要移动到合并后的空闲块负载首地址 */
    if ((rover > (char *)bp) && (rover < NEXT_BLKP(bp))) 
        rover = bp;
#endif
    
    return bp;
}


