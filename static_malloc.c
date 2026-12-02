#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/*
    Static Memory Allocator:
        - allocate size bytes from a static memory
            - take size bytes from user
            - if memory is availabe
            - return a pointer to size bytes to user
            - track the position of actual free memory
            - respect alignment of (max_align_t)
        - free size bytes of given memory
*/
#define MAX_SIZE_ (1024*1024UL)
static _Alignas(max_align_t) char mem[MAX_SIZE_];

struct block {
    size_t bsize;
    struct block* next;
};

#define HEADER_SIZE (sizeof(struct block)+\
        ((_Alignof(max_align_t) - ((sizeof(struct block)) % _Alignof(max_align_t)))\
          % _Alignof(max_align_t))\
        )

static struct block* free_list = NULL;

size_t align_up(size_t pos)
{
    size_t alignment = _Alignof(max_align_t);
    // compute needed padding to align the array
    size_t padding = ((alignment - (pos % alignment)) % alignment);
    return pos+padding;
}

void block_init(struct block* b, size_t size)
{
    b->bsize = size;
    b->next = NULL;
}

struct block *find_free_block(size_t size)
{
    // check if there is free memory in free list
    struct block *last_block = NULL;
    struct block *fr_block = NULL;
    for(fr_block = free_list; fr_block != NULL; fr_block = fr_block->next)
    {
        /*
            if a free block is found,
            if it is not at start delete him,
                and the one back him point to the one next him
        */
        
        if(size <= fr_block->bsize)
        {
            if(last_block != NULL)
                last_block->next = fr_block->next;
            else
                free_list = fr_block->next;

            fr_block->next = NULL;
            return fr_block;
            
        }
        last_block = fr_block;
    }
    
    // merge free adjacents block
    struct block* b = free_list;
    struct block* prev = NULL;
    while (b != NULL)
    {
        struct block* end = b;
        size_t total = b->bsize;
        // if size > total and they touch each other
        // continue, add their size and merge them until total >= size
        // if they dont touche each other, jump to next
        while(total < size && end->next != NULL && 
            (char*)end + HEADER_SIZE + end->bsize == (char*)end->next)
        {
            end = end->next;
            total += HEADER_SIZE + end->bsize;   
        }

        if(total >= size)
        {
            if(prev == NULL)
                free_list = end->next;
            else
                prev->next = end->next;
            b->bsize = total;
            b->next = NULL;
            return b; // freed merged memory
        }
        prev = end;
        b = end->next;
    }    
    return NULL;
}

void *static_malloc(size_t size)
{
    if(size == 0 || size > sizeof(mem))
        return NULL;

    static size_t available_mem_pos = 0UL;
    size = align_up(size);

    void* block = find_free_block(size);    


    if(block == NULL)
    {
        // check if we have enough of memory
        // size > total - actual
        size_t rem = sizeof(mem) - available_mem_pos;
        if(HEADER_SIZE > rem || size > rem - HEADER_SIZE)
        {
            fprintf(stderr, "we run out of memory\n");
            return NULL;
        }
        // put size and (ptr to next free block - used by free) in the header
        block = mem+available_mem_pos;
        block_init(block, size);
        // now adjust the position to the next block of memory
        //      - (have to align it to next alloc)
        available_mem_pos += (HEADER_SIZE + size);
    }

    return (char*)block+HEADER_SIZE; 
}

void static_free(void* ptr)
{
    if(ptr == NULL)
        return;
    
    struct block* block_start = (struct block*) ( (char*)ptr - HEADER_SIZE);
    
    struct block* cur = free_list;
    struct block* prev = NULL;
    while (cur != NULL && (char*)cur < (char*)block_start)
    {
        prev = cur;
        cur = cur->next;
    }
    
    if(block_start != cur)
    {
        block_start->next = cur;
    
        if(prev == NULL)
            free_list = block_start;
        else
            prev->next = block_start;
    } else
    {
        fprintf(stderr, "double free: %p\n", ptr);
        return;
    }

    // ------ my ugly way to do it ------
    // ----------------------------------
    // struct block* fr_list = free_list;
    // while(fr_list != NULL )//&& fr_list->next != NULL)
    // {
    //     if((char*)block_start < (char*)fr_list)
    //     {
    //         block_start->next = fr_list;
    //         free_list = block_start;
    //         return;
    //     } else if(((char*)block_start > (char*)fr_list))
    //     {
    //         if((fr_list->next != NULL) && ((char*)block_start < (char*)fr_list->next))
    //         {
    //             block_start->next = fr_list->next;
    //             fr_list->next = block_start;
    //             return;
    //         } else if(fr_list->next == NULL)
    //         {
    //             fr_list->next = block_start;
    //             block_start->next = NULL;
                
    //             return;
    //         }
    //     }
    //     fr_list = fr_list->next;
    // }
    
    // block_start->next = free_list;
    // free_list = block_start;
}

void show_free(void)
{
    struct block* bl = free_list;
    while(bl != NULL)
    {
        printf("Block: %p\n\tsize: %ld -- %p\n", (void*)bl, bl->bsize, (void*)bl->next);
        bl = bl->next;
    } 
}

int main(void)
{
    void *a = static_malloc(16), *b = static_malloc(16),
     *c = static_malloc(16), *d = static_malloc(16);
    static_free(c); static_free(a); 
    static_free(d); static_free(b);
    show_free();                        /* 4 blocks of 16 */

    void *big = static_malloc(112);     /* 16+16 + 2 headers of 16 = 64 */
    printf("%p\n", big);           /* 1 : fusion des 4 blocs */
    show_free();                        /* liste vide */
    return 0;
}