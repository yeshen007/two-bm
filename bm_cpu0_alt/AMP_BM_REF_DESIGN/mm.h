#ifndef MM_INCLUDED
#define MM_INCLUDED


typedef unsigned int size_t;

#define malloc mm_malloc
#define calloc mm_calloc
#define realloc mm_realloc
#define free mm_free
#define sbrk mm_sbrk


int mm_init(void);
void *mm_malloc (size_t size);
void *mm_calloc (size_t count, size_t nbytes);
void *mm_realloc(void *ptr, size_t size);
void mm_free (void *ptr);
void *mm_sbrk(size_t bytes);


#endif

