#ifndef NUMBER_H
#define NUMBER_H

#include <stddef.h>


/* 低字在前的补码，空数组表示零。num_set 写入单字位模式，_u 接受无符号值。
 * 除法向零截断，右移按符号扩展。除零或缩短补齐长度返回 1，分配失败返回 127。
 * 在一个翻译单元定义 NUMBER_IMPLEMENTATION。 */
typedef struct {
    unsigned long *arr;
    size_t size,real;
}num_t;

void num_init(num_t *n);
void num_set(num_t *n,unsigned long num);
/* 深复制 b 到 a，分配失败时保留 a。 */
int num_assign(num_t *a,const num_t *b);
void num_copy(num_t *n,const num_t *src);
void num_clear(num_t *n);

int num_negative(num_t *a);
int num_complete(num_t *a,size_t n);
int num_align(num_t *a,num_t *b);

/* sub 为零时 a+=b，非零时 a-=b。 */
int num_sum(num_t *a,const num_t *b,int sub);
int num_add(num_t *a,const num_t *b);
int num_add_u(num_t *a,unsigned long b);
int num_sub(num_t *a,const num_t *b);
int num_sub_u(num_t *a,unsigned long b);
/* divide 为零时 a*=b，非零时 a/=b，商向零截断。 */
int num_mul_div(num_t *a,const num_t *b,int divide);
int num_mul(num_t *a,const num_t *b);
int num_mul_u(num_t *a,unsigned long b);
int num_div(num_t *a,const num_t *b);
int num_div_u(num_t *a,unsigned long b);

int num_left(num_t *a,size_t n);
int num_right(num_t *a,size_t n);

int num_and(num_t *a,const num_t *b);
int num_or(num_t *a,const num_t *b);
int num_not(num_t *a);
int num_xor(num_t *a,const num_t *b);

#ifdef NUMBER_IMPLEMENTATION

#include <stdlib.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#ifdef NUMBER_DEBUG_OUTPUT
#define num_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define num_log_err(...) ((void)0)
#endif

#define NUM_BITS (sizeof(unsigned long)*CHAR_BIT)
#define NUM_SIGN (ULONG_MAX/2+1)

static unsigned long num_fill(const num_t *a){
    return a->size&&a->arr[a->size-1]>=NUM_SIGN?ULONG_MAX:0;
}

static unsigned long num_word(const num_t *a,size_t i){
    return i<a->size?a->arr[i]:num_fill(a);
}

static void num_trim(num_t *a){
    while(a->size>1){
        unsigned long fill=a->arr[a->size-2]>=NUM_SIGN?ULONG_MAX:0;
        if(a->arr[a->size-1]!=fill){
            break;
        }
        a->size--;
    }
}

static int num_reserve(num_t *a,size_t n){
    if(n<=a->real){
        return 0;
    }
    if(n>(size_t)-1/sizeof(unsigned long)){
        num_log_err("num_reserve: capacity overflow\n");
        return 127;
    }
    unsigned long *arr=realloc(a->arr,n*sizeof(unsigned long));
    if(!arr){
        num_log_err("num_reserve: cannot allocate %zu words\n",n);
        return 127;
    }
    a->arr=arr;
    a->real=n;
    return 0;
}

void num_init(num_t *n){
    *n=(num_t){0};
}

void num_set(num_t *n,unsigned long num){
    if(num_reserve(n,1)){
        num_log_err("num_set: allocation failed\n");
        return;
    }
    n->arr[0]=num;
    n->size=1;
}

int num_assign(num_t *a,const num_t *b){
    if(a==b){
        return 0;
    }
    if(num_reserve(a,b->size)){
        return 127;
    }
    if(b->size){
        memcpy(a->arr,b->arr,b->size*sizeof(unsigned long));
    }
    a->size=b->size;
    return 0;
}

void num_copy(num_t *n,const num_t *src){
    if(num_assign(n,src)){
        num_log_err("num_copy: allocation failed\n");
    }
}

void num_clear(num_t *n){
    free(n->arr);
    num_init(n);
}

int num_negative(num_t *a){
    size_t i=0;
    while(i<a->size&&!a->arr[i]){
        i++;
    }
    if(i==a->size){
        return 0;
    }
    /* 最小负数的绝对值需要额外的正号位。 */
    if(i==a->size-1&&a->arr[i]==NUM_SIGN){
        if(num_reserve(a,a->size+1)){
            return 127;
        }
        a->arr[a->size++]=0;
        return 0;
    }
    a->arr[i]=0UL-a->arr[i];
    for(i++;i<a->size;i++){
        a->arr[i]=~a->arr[i];
    }
    return 0;
}

int num_complete(num_t *a,size_t n){
    if(n<a->size){
        num_log_err("num_complete: cannot shorten operand\n");
        return 1;
    }
    if(num_reserve(a,n)){
        return 127;
    }
    unsigned long fill=num_fill(a);
    while(a->size<n){
        a->arr[a->size++]=fill;
    }
    return 0;
}

int num_align(num_t *a,num_t *b){
    return a->size<b->size?num_complete(a,b->size):num_complete(b,a->size);
}

/* 减法用反码加一。固定宽度也用于乘除法的临时缓冲区。 */
static void num_accumulate(num_t *a,const num_t *b,int sub){
    unsigned long carry=sub!=0;
    for(size_t i=0;i<a->size;i++){
        unsigned long x=a->arr[i],y=num_word(b,i);
        if(sub){
            y=~y;
        }
        unsigned long sum=x+y;
        a->arr[i]=sum+carry;
        carry=sum<x||a->arr[i]<sum;
    }
}

int num_sum(num_t *a,const num_t *b,int sub){
    size_t n=a->size>b->size?a->size:b->size;
    if(num_complete(a,n+1)){
        return 127;
    }
    num_accumulate(a,b,sub);
    num_trim(a);
    return 0;
}

int num_add(num_t *a,const num_t *b){
    return num_sum(a,b,0);
}

int num_sub(num_t *a,const num_t *b){
    return num_sum(a,b,1);
}

int num_left(num_t *a,size_t n){
    size_t words=n/NUM_BITS,bits=n%NUM_BITS;
    size_t size=a->size;
    if(!n||!size){
        return 0;
    }
    /* 零左移任意位都不需要分配空间。 */
    size_t used=size;
    while(used&&!a->arr[used-1]){
        used--;
    }
    if(!used){
        return 0;
    }
    if(num_reserve(a,size+words+1)){
        return 127;
    }
    /* 从高到低写入，避免覆盖尚未读取的低字。 */
    for(size_t i=size+1;i-->0;){
        unsigned long x=num_word(a,i)<<bits;
        if(bits&&i){
            x|=a->arr[i-1]>>(NUM_BITS-bits);
        }
        a->arr[i+words]=x;
    }
    memset(a->arr,0,words*sizeof(unsigned long));
    a->size=size+words+1;
    num_trim(a);
    return 0;
}

int num_right(num_t *a,size_t n){
    size_t words=n/NUM_BITS,bits=n%NUM_BITS;
    if(!n||!a->size){
        return 0;
    }
    if(words>=a->size){
        a->arr[0]=num_fill(a);
        a->size=1;
        return 0;
    }
    for(size_t i=words;i<a->size;i++){
        unsigned long x=a->arr[i]>>bits;
        if(bits){
            x|=num_word(a,i+1)<<(NUM_BITS-bits);
        }
        a->arr[i-words]=x;
    }
    a->size-=words;
    num_trim(a);
    return 0;
}

static int num_bitwise(num_t *a,const num_t *b,char op){
    if(a->size<b->size&&num_complete(a,b->size)){
        return 127;
    }
    for(size_t i=0;i<a->size;i++){
        unsigned long y=num_word(b,i);
        switch(op){
        case '&':
            a->arr[i]&=y;
            break;
        case '|':
            a->arr[i]|=y;
            break;
        case '^':
            a->arr[i]^=y;
            break;
        }
    }
    return 0;
}

int num_and(num_t *a,const num_t *b){
    return num_bitwise(a,b,'&');
}

int num_or(num_t *a,const num_t *b){
    return num_bitwise(a,b,'|');
}

int num_xor(num_t *a,const num_t *b){
    return num_bitwise(a,b,'^');
}

int num_not(num_t *a){
    if(!a->size&&num_complete(a,1)){
        return 127;
    }
    for(size_t i=0;i<a->size;i++){
        a->arr[i]=~a->arr[i];
    }
    return 0;
}

static int num_magnitude(num_t *dst,const num_t *src){
    if(num_assign(dst,src)){
        return 127;
    }
    if(num_fill(dst)&&num_negative(dst)){
        return 127;
    }
    num_trim(dst);
    return 0;
}

static void num_shift_in(num_t *a,unsigned long bit){
    for(size_t i=0;i<a->size;i++){
        unsigned long x=a->arr[i];
        a->arr[i]=(x<<1)|bit;
        bit=x>=NUM_SIGN;
    }
}

static int num_at_least(const num_t *a,const num_t *b){
    for(size_t i=a->size;i-->0;){
        unsigned long y=num_word(b,i);
        if(a->arr[i]!=y){
            return a->arr[i]>y;
        }
    }
    return 1;
}

static int num_product(num_t *out,const num_t *x,const num_t *y){
    if(num_complete(out,x->size+y->size)){
        return 127;
    }
    for(size_t i=x->size;i-->0;){
        for(unsigned long bit=NUM_SIGN;bit;bit>>=1){
            num_shift_in(out,0);
            if(x->arr[i]&bit){
                num_accumulate(out,y,0);
            }
        }
    }
    return 0;
}

static int num_quotient(num_t *out,const num_t *x,const num_t *y){
    if(!y->size||(y->size==1&&!y->arr[0])){
        num_log_err("num_quotient: division by zero\n");
        return 1;
    }
    /* 每一步余数小于除数，移入一位后最多需要一个额外字。 */
    num_t rem={0};
    if(num_complete(out,x->size)||num_complete(&rem,y->size+1)){
        return 127;
    }
    for(size_t i=x->size;i-->0;){
        for(unsigned long bit=NUM_SIGN;bit;bit>>=1){
            num_shift_in(&rem,(x->arr[i]&bit)!=0);
            if(num_at_least(&rem,y)){
                num_accumulate(&rem,y,1);
                out->arr[i]|=bit;
            }
        }
    }
    num_clear(&rem);
    return 0;
}

int num_mul_div(num_t *a,const num_t *b,int divide){
    num_t x={0},y={0},out={0};
    int rc=127;
    if(num_magnitude(&x,a)||num_magnitude(&y,b)){
        goto done;
    }
    rc=divide?num_quotient(&out,&x,&y):num_product(&out,&x,&y);
    if(rc){
        goto done;
    }
    if(num_fill(a)!=num_fill(b)){
        rc=num_negative(&out);
        if(rc){
            goto done;
        }
    }
    num_trim(&out);
    num_clear(a);
    *a=out;
    num_init(&out);
done:
    num_clear(&out);
    num_clear(&x);
    num_clear(&y);
    return rc;
}

int num_mul(num_t *a,const num_t *b){
    return num_mul_div(a,b,0);
}

int num_div(num_t *a,const num_t *b){
    return num_mul_div(a,b,1);
}

/* 高位为一的无符号参数需要补零，避免被当作负数。 */
static int num_unsigned(num_t *a,unsigned long b,int (*op)(num_t *,const num_t *)){
    unsigned long words[2]={b,0};
    num_t value={words,b>=NUM_SIGN?2:1,2};
    return op(a,&value);
}

int num_add_u(num_t *a,unsigned long b){
    return num_unsigned(a,b,num_add);
}

int num_sub_u(num_t *a,unsigned long b){
    return num_unsigned(a,b,num_sub);
}

int num_mul_u(num_t *a,unsigned long b){
    return num_unsigned(a,b,num_mul);
}

int num_div_u(num_t *a,unsigned long b){
    return num_unsigned(a,b,num_div);
}

#undef NUM_SIGN
#undef NUM_BITS
#undef num_log_err
#endif
#endif
