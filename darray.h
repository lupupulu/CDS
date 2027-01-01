#ifndef DARRAY_H
#define DARRAY_H

#include <stddef.h>

#define darray_t(Tp) \
struct{\
    Tp *arr;\
    size_t size,real;\
}

/* 不同元素类型的数组头布局一致，用 memcpy 避免结构体别名冲突。 */
typedef struct {
    void *arr;
    size_t size;
    size_t real;
} da_generic_t;

int da_init(void *array);
int da_add(size_t tp_size,void *array,const void *buf);
int da_add_range(size_t tp_size,void *array,const void *buf,size_t n);
int da_add_loc(size_t tp_size,void *array,const void *buf,size_t i);
int da_add_loc_range(size_t tp_size,void *array,const void *buf,size_t n,size_t i);
int da_del(size_t tp_size,void *array,size_t i);
int da_resize(size_t tp_size,void *array,size_t size);
/* reserve 只增容量，shrink_to_fit 收缩到 size，reset 保留容量清空元素。 */
int da_reserve(size_t tp_size,void *array,size_t capacity);
int da_shrink_to_fit(size_t tp_size,void *array);
int da_reset(void *array);
int da_fake_pop(size_t tp_size,void *array);
int da_pop(size_t tp_size,void *array);
int da_fake_clear(void *array);
int da_clear(void *array);

#ifdef DARRAY_IMPLEMENTATION

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#ifdef DARRAY_DEBUG_OUTPUT
#include <errno.h>
#define da_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define da_log_err(...) ((void)0)
#endif

int da_init(void *array){
    memset(array,0,sizeof(da_generic_t));
    return 0;
}

int da_add(size_t tp_size,void *array,const void *buf){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(a.size>=a.real){
        size_t real=a.real+a.real/2+1;
        if(!tp_size||real<=a.real||real>~(size_t)0/tp_size){
            da_log_err("da_add: capacity overflow\n");
            return 127;
        }
        void *p=realloc(a.arr,real*tp_size);
        if(!p){
            da_log_err("da_add: realloc %zu bytes failed: %s\n",real*tp_size,strerror(errno));
            return 127;
        }
        a.arr=p;
        a.real=real;
    }
    memcpy((char *)a.arr+a.size*tp_size,buf,tp_size);
    a.size++;
    memcpy(array,&a,sizeof(a));
    return 0;
}

int da_add_range(size_t tp_size,void *array,const void *buf,size_t n){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(n==0){
        return 0;
    }
    if(n>~(size_t)0-a.size){
        da_log_err("da_add_range: size overflow\n");
        return 127;
    }
    if(a.size+n>a.real){
        if(da_resize(tp_size,array,a.size+n)!=0){
            return 127;
        }
        memcpy(&a,array,sizeof(a));
    }
    memcpy((char *)a.arr+a.size*tp_size,buf,n*tp_size);
    a.size+=n;
    memcpy(array,&a,sizeof(a));
    return 0;
}

int da_add_loc(size_t tp_size,void *array,const void *buf,size_t i){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(i>a.size){
        da_log_err("da_add_loc: index %zu > size %zu\n",i,a.size);
        return 127;
    }
    if(i==a.size){
        return da_add(tp_size,array,buf);
    }
    if(da_add(tp_size,array,buf)!=0){
        return 127;
    }
    memcpy(&a,array,sizeof(a));
    memmove((char *)a.arr+tp_size*(i+1),(char *)a.arr+tp_size*i,tp_size*(a.size-i-1));
    memcpy((char *)a.arr+tp_size*i,buf,tp_size);
    return 0;
}

int da_add_loc_range(size_t tp_size,void *array,const void *buf,size_t n,size_t i){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(i>a.size){
        da_log_err("da_add_loc_range: index %zu > size %zu\n",i,a.size);
        return 127;
    }
    if(n==0){
        return 0;
    }
    if(n>~(size_t)0-a.size){
        da_log_err("da_add_loc_range: size overflow\n");
        return 127;
    }
    if(i==a.size){
        return da_add_range(tp_size,array,buf,n);
    }
    if(a.size+n>a.real){
        if(da_resize(tp_size,array,a.size+n)!=0){
            return 127;
        }
        memcpy(&a,array,sizeof(a));
    }
    memmove((char *)a.arr+tp_size*(i+n),(char *)a.arr+tp_size*i,tp_size*(a.size-i));
    memcpy((char *)a.arr+tp_size*i,buf,tp_size*n);
    a.size+=n;
    memcpy(array,&a,sizeof(a));
    return 0;
}

int da_del(size_t tp_size,void *array,size_t i){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(!a.size||i>=a.size){
        return 0;
    }else if(a.size-1==i){
        return da_pop(tp_size,array);
    }
    memmove((char *)a.arr+tp_size*i,(char *)a.arr+tp_size*(i+1),tp_size*(a.size-i-1));
    a.size--;
    memcpy(array,&a,sizeof(a));
    return da_fake_pop(tp_size,array);
}

int da_resize(size_t tp_size,void *array,size_t size){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(size==0){
        free(a.arr);
        memset(array,0,sizeof(da_generic_t));
        return 0;
    }
    if(!tp_size||size>~(size_t)0/tp_size){
        da_log_err("da_resize: capacity overflow\n");
        return 127;
    }
    void *p=realloc(a.arr,size*tp_size);
    if(!p){
        da_log_err("da_resize: realloc %zu bytes failed: %s\n",size*tp_size,strerror(errno));
        return 127;
    }
    a.arr=p;
    a.real=size;
    if(a.real<a.size){
        a.size=a.real;
    }
    memcpy(array,&a,sizeof(a));
    return 0;
}

int da_fake_pop(size_t tp_size,void *array){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(a.size<a.real/2){
        void *p=realloc(a.arr,a.real/2*tp_size);
        if(p){
            a.arr=p;
            a.real/=2;
            memcpy(array,&a,sizeof(a));
        }else{
            da_log_err("da_fake_pop: realloc %zu bytes failed: %s\n",a.real/2*tp_size,strerror(errno));
        }
    }
    return 0;
}

int da_pop(size_t tp_size,void *array){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    if(!a.size){
        return 0;
    }
    a.size--;
    memcpy(array,&a,sizeof(a));
    return da_fake_pop(tp_size,array);
}

int da_reserve(size_t tp_size,void *array,size_t capacity){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    return capacity>a.real?da_resize(tp_size,array,capacity):0;
}

int da_shrink_to_fit(size_t tp_size,void *array){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    return a.real==a.size?0:da_resize(tp_size,array,a.size);
}

int da_fake_clear(void *array){
    return da_reset(array);
}

int da_reset(void *array){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    a.size=0;
    memcpy(array,&a,sizeof(a));
    return 0;
}

int da_clear(void *array){
    da_generic_t a;
    memcpy(&a,array,sizeof(a));
    free(a.arr);
    memset(array,0,sizeof(da_generic_t));
    return 0;
}

#undef da_log_err

#endif

#endif