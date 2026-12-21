#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>

typedef struct arena_block_t arena_block_t;
typedef struct {
    arena_block_t *first,*current;
    size_t block_size;
}arena_t;

/* 初始化时不分配块。block_size 为 0 时使用默认大小。 */
int arena_init(arena_t *arena,size_t block_size);
/* 分配失败或大小为 0 返回 NULL。返回的地址在 reset/clear 前保持有效。 */
void *arena_alloc(arena_t *arena,size_t size);
void *arena_calloc(arena_t *arena,size_t count,size_t size);
char *arena_strdup(arena_t *arena,const char *text);
/* reset 保留所有块供下一批复用，clear 释放所有块，均不调用对象析构函数。 */
void arena_reset(arena_t *arena);
void arena_clear(arena_t *arena);

#ifdef ARENA_IMPLEMENTATION
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifdef ARENA_DEBUG_OUTPUT
#include <stdio.h>
#define arena_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define arena_log_err(...) ((void)0)
#endif

/* C99 没有 max_align_t，步长同时兼顾基础数值类型和指针的对齐。 */
typedef union {
    long double number;
    long long integer;
    void *pointer;
    void (*function)(void);
}arena_align_t;

struct arena_block_t {
    arena_block_t *next;
    size_t used,capacity;
};

int arena_init(arena_t *arena,size_t block_size){
    if(!arena){
        arena_log_err("arena_init: null arena\n");
        return 127;
    }
    *arena=(arena_t){.block_size=block_size?block_size:16384};
    return 0;
}

static void *arena_take(arena_t *arena,size_t size,size_t step){
    if(!arena||!arena->block_size||!size){
        arena_log_err("arena_take: invalid arena or size\n");
        return NULL;
    }
    size_t align=sizeof(arena_align_t);
    size_t header=(sizeof(arena_block_t)+align-1)/align*align;
    arena_block_t *block=arena->current;
    while(block){
        size_t padding=(step-block->used%step)%step;
        size_t room=block->capacity-block->used;
        if(padding<=room&&size<=room-padding){
            unsigned char *p=(unsigned char *)block+header+block->used+padding;
            block->used+=padding+size;
            arena->current=block;
            return p;
        }
        if(!block->next){
            break;
        }
        block=block->next;
    }

    size_t capacity=size>arena->block_size?size:arena->block_size;
    if(capacity>SIZE_MAX-header){
        arena_log_err("arena_take: size overflow\n");
        return NULL;
    }
    arena_block_t *next=malloc(header+capacity);
    if(!next){
        arena_log_err("arena_take: allocation failed\n");
        return NULL;
    }
    *next=(arena_block_t){.used=size,.capacity=capacity};
    if(block){
        block->next=next;
    }else{
        arena->first=next;
    }
    arena->current=next;
    return (unsigned char *)next+header;
}

void *arena_alloc(arena_t *arena,size_t size){
    return arena_take(arena,size,sizeof(arena_align_t));
}

void *arena_calloc(arena_t *arena,size_t count,size_t size){
    if(!size||count>SIZE_MAX/size){
        arena_log_err("arena_calloc: invalid size or overflow\n");
        return NULL;
    }
    void *data=arena_alloc(arena,count*size);
    if(data){
        memset(data,0,count*size);
    }
    return data;
}

char *arena_strdup(arena_t *arena,const char *text){
    if(!text){
        arena_log_err("arena_strdup: null string\n");
        return NULL;
    }
    size_t size=strlen(text)+1;
    char *copy=arena_take(arena,size,1);
    if(copy){
        memcpy(copy,text,size);
    }
    return copy;
}

void arena_reset(arena_t *arena){
    for(arena_block_t *block=arena->first;block;block=block->next){
        block->used=0;
    }
    arena->current=arena->first;
}

void arena_clear(arena_t *arena){
    while(arena->first){
        arena_block_t *block=arena->first;
        arena->first=block->next;
        free(block);
    }
    arena->current=NULL;
}

#undef arena_log_err
#endif
#endif
