#ifndef NUMBER_H
#define NUMBER_H

#include <stddef.h>
#include <stdint.h>


/* 低字在前的补码，空数组表示零。num_set 写入单字位模式，_u 接受无符号值。
 * 除法向零截断，右移按符号扩展。除零或缩短补齐长度返回 1，分配失败返回 127。
 * 在一个翻译单元定义 NUMBER_IMPLEMENTATION。与 darray.h 联用时先包含 darray.h，
 * 并在一个 .c 文件中定义 DARRAY_IMPLEMENTATION。未包含时使用内嵌数组操作。 */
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

typedef struct{
    uint64_t v[2];
}num128_t;

typedef struct{
    uint64_t v[4];
}num256_t;

typedef struct{
    uint64_t v[8];
}num512_t;

/* 固定宽度补码整数。加减乘按宽度取模，除法向零截断，右移按符号扩展。
 * 位移位数为 0 时不变；不小于宽度时左移得 0，右移得全 0 或全 1。
 * 除零返回 1 并保留被除数，其余运算返回 0。 */
int num128_add(num128_t *a,const num128_t *b);
int num128_sub(num128_t *a,const num128_t *b);
int num128_mul(num128_t *a,const num128_t *b);
int num128_div(num128_t *a,const num128_t *b);
int num128_left(num128_t *a,size_t n);
int num128_right(num128_t *a,size_t n);

int num256_add(num256_t *a,const num256_t *b);
int num256_sub(num256_t *a,const num256_t *b);
int num256_mul(num256_t *a,const num256_t *b);
int num256_div(num256_t *a,const num256_t *b);
int num256_left(num256_t *a,size_t n);
int num256_right(num256_t *a,size_t n);

int num512_add(num512_t *a,const num512_t *b);
int num512_sub(num512_t *a,const num512_t *b);
int num512_mul(num512_t *a,const num512_t *b);
int num512_div(num512_t *a,const num512_t *b);
int num512_left(num512_t *a,size_t n);
int num512_right(num512_t *a,size_t n);

/* 通用宽度接口：数组低位在前，n 为 64 位字个数，取 1..NUM_FIXED_MAX_WORDS。
 * 加减乘按 64*n 位取模，除法向零截断，右移按符号扩展；返回值约定同上面的
 * num128_* 等固定宽度接口。num_fixed_mul 不分配内存，因此没有返回值。 */
#define NUM_FIXED_MAX_WORDS 8
int num_fixed_zero(const uint64_t *a,size_t n);
int num_fixed_negative(const uint64_t *a,size_t n);
void num_fixed_negate(uint64_t *a,size_t n);
int num_fixed_add(uint64_t *a,const uint64_t *b,size_t n);
int num_fixed_sub(uint64_t *a,const uint64_t *b,size_t n);
void num_fixed_mul(uint64_t *a,const uint64_t *b,size_t n);
int num_fixed_div(uint64_t *a,const uint64_t *b,size_t n);
int num_fixed_left(uint64_t *a,size_t n,size_t shift);
int num_fixed_right(uint64_t *a,size_t n,size_t shift);

/* 低层辅助接口，调用者需满足各条注释中的前提。 */
/* 64x64 位乘法，结果拆成 128 位的 lo 和 hi；lo、hi 不能为 NULL。 */
void num_fixed_mul_word(uint64_t x,uint64_t y,uint64_t *lo,uint64_t *hi);
/* 把 128 位乘积 (hi,lo) 加到 a[pos..]（pos<n），超出 n 字的部分丢弃。 */
void num_fixed_add_product(uint64_t *a,size_t n,size_t pos,uint64_t lo,uint64_t hi);
/* a 有 n+1 字，b 有 n 字；ge 返回 a>=b，sub_ext 在 a>=b 时做 a-=b。 */
int num_fixed_ge(const uint64_t *a,const uint64_t *b,size_t n);
void num_fixed_sub_ext(uint64_t *a,const uint64_t *b,size_t n);
/* 整个 n 字数组左移一位，并把 bit（0 或 1）移入最低位。 */
void num_fixed_shift_in(uint64_t *a,size_t n,uint64_t bit);
/* 无符号 n 字除法，结果写入 q；q 需预先清零且不能与 x、y 重叠，y 不能为零。 */
void num_fixed_udiv(uint64_t *q,const uint64_t *x,const uint64_t *y,size_t n);
/* bits 必须在 1..63；scalar 版本不依赖 SIMD，bits 版本在 SSE2 下使用向量化。 */
void num_fixed_left_bits_scalar(uint64_t *a,size_t n,unsigned bits);
void num_fixed_right_bits_scalar(uint64_t *a,size_t n,unsigned bits);
void num_fixed_left_bits(uint64_t *a,size_t n,unsigned bits);
void num_fixed_right_bits(uint64_t *a,size_t n,unsigned bits);

/* 固定宽度 Montgomery 运算，内部低字在前，对外为大端字节。 */
typedef struct {
    uint32_t d[128];
}num_bn_t;

typedef struct {
    num_bn_t m,one,rr;
    unsigned w;
    uint32_t inv;
}num_mod_t;

/* 无符号大端读写最多 512 字节，写出低 n 字节。w 为低端 32 位字数，最多 128。
 * sub 返回借位，select 在 bit 为 1 时将 b 的低 w 字复制到 a。 */
num_bn_t num_bn_read_be(const unsigned char *p,size_t n);
void num_bn_write_be(unsigned char *p,size_t n,const num_bn_t *x);
uint32_t num_bn_sub(num_bn_t *r,const num_bn_t *a,const num_bn_t *b,unsigned w);
unsigned num_bn_is_zero(const num_bn_t *a,unsigned w);
void num_bn_select(num_bn_t *a,const num_bn_t *b,unsigned bit,unsigned w);

/* 模数使用无前导零、值大于 1 的大端奇数。init 成功返回 0，非法返回 1。
 * 其余操作要求已初始化的上下文。valid 检查 0<a<m。单次约减要求
 * high*R+a<2m，high 为进位，R=2^(32*w)。加减乘操作数须已小于 m。 */
void num_mod_reduce_once(const num_mod_t *f,num_bn_t *a,unsigned high);
void num_mod_add(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b);
void num_mod_sub(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b);
int num_mod_init(num_mod_t *f,const unsigned char *m,size_t n);

/* Montgomery 乘法得到 a*b/R mod m。与 rr 相乘进入 Montgomery 域，
 * decode 退出。pow 在域内使用普通指数的低 bits 位，素数域求逆时零映射为零。 */
void num_mont_mul(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b);
void num_mont_decode(const num_mod_t *f,num_bn_t *a);
void num_mont_pow(const num_mod_t *f,num_bn_t *a,const num_bn_t *e,unsigned bits);
int num_mod_valid(const num_mod_t *f,const num_bn_t *a);
void num_mont_inv_prime(const num_mod_t *f,num_bn_t *a);

#ifdef NUMBER_IMPLEMENTATION

#include <stdlib.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* SSE3/SSE4/AVX1 目标也会定义 __SSE2__。AVX1 没有 256 位整数
 * 加减和移位，所以这些目标统一走 SSE2 的 128 位路径。 */
#if defined(__SSE2__)
#include <emmintrin.h>
#endif

#ifdef NUMBER_DEBUG_OUTPUT
#define num_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define num_log_err(...) ((void)0)
#endif

#define NUM_BITS (sizeof(unsigned long)*CHAR_BIT)
#define NUM_SIGN (ULONG_MAX/2+1)

#ifndef DARRAY_H
/* 使用私有名称，避免与其他单头文件的内嵌实现冲突。 */
typedef num_t num_da_t;

static inline int num_da_init(num_da_t *a){
    *a=(num_da_t){0};
    return 0;
}

static inline int num_da_clear(num_da_t *a){
    free(a->arr);
    return num_da_init(a);
}

static inline int num_da_resize(size_t tp_size,num_da_t *a,size_t size){
    if(!size){
        return num_da_clear(a);
    }
    void *p=realloc(a->arr,size*tp_size);
    if(!p){
        num_log_err("num_da_resize: realloc %zu bytes failed\n",size*tp_size);
        return 127;
    }
    a->arr=p;
    a->real=size;
    if(a->size>size){
        a->size=size;
    }
    return 0;
}

#define da_init num_da_init
#define da_resize num_da_resize
#define da_clear num_da_clear
#else
typedef da_generic_t num_da_t;
#endif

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
    num_da_t array;
    memcpy(&array,a,sizeof(array));
    int rc=da_resize(sizeof(unsigned long),&array,n);
    if(rc){
        num_log_err("num_reserve: cannot allocate %zu words\n",n);
        return rc;
    }
    memcpy(a,&array,sizeof(array));
    return 0;
}

void num_init(num_t *n){
    num_da_t array;
    da_init(&array);
    memcpy(n,&array,sizeof(array));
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
    num_da_t array;
    memcpy(&array,n,sizeof(array));
    da_clear(&array);
    memcpy(n,&array,sizeof(array));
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

int num_fixed_zero(const uint64_t *a,size_t n){
    for(size_t i=0;i<n;i++){
        if(a[i]){
            return 0;
        }
    }
    return 1;
}

int num_fixed_negative(const uint64_t *a,size_t n){
    return (int)(a[n-1]>>63);
}

void num_fixed_negate(uint64_t *a,size_t n){
    uint64_t carry=1;
    for(size_t i=0;i<n;i++){
        uint64_t x=~a[i];
        uint64_t sum=x+carry;
        carry=sum<x;
        a[i]=sum;
    }
}

/* 加减法只在宽度内进位/借位，超出部分自然丢弃。 */
int num_fixed_add(uint64_t *a,const uint64_t *b,size_t n){
    uint64_t carry=0;
    for(size_t i=0;i<n;i++){
        uint64_t x=a[i],y=b[i];
        uint64_t sum=x+y;
        uint64_t c=sum<x;
        uint64_t sum2=sum+carry;
        c+=sum2<sum;
        a[i]=sum2;
        carry=c;
    }
    return 0;
}

int num_fixed_sub(uint64_t *a,const uint64_t *b,size_t n){
    uint64_t borrow=0;
    for(size_t i=0;i<n;i++){
        uint64_t x=a[i],y=b[i];
        uint64_t diff=x-y;
        uint64_t b1=x<y;
        uint64_t diff2=diff-borrow;
        uint64_t b2=diff<borrow;
        a[i]=diff2;
        borrow=b1+b2;
    }
    return 0;
}

void num_fixed_mul_word(uint64_t x,uint64_t y,uint64_t *lo,uint64_t *hi){
    uint64_t x0=(uint32_t)x,x1=x>>32;
    uint64_t y0=(uint32_t)y,y1=y>>32;
    uint64_t p00=x0*y0;
    uint64_t p01=x0*y1;
    uint64_t p10=x1*y0;
    uint64_t p11=x1*y1;
    uint64_t mid=(p00>>32)+(uint32_t)p01+(uint32_t)p10;
    *lo=(p00&0xffffffffU)|(mid<<32);
    *hi=p11+(p01>>32)+(p10>>32)+(mid>>32);
}

void num_fixed_add_product(uint64_t *a,size_t n,size_t pos,uint64_t lo,uint64_t hi){
    uint64_t sum=a[pos]+lo;
    uint64_t carry=sum<a[pos];
    a[pos]=sum;
    pos++;
    if(!hi&&!carry){
        return;
    }
    while(pos<n){
        uint64_t x=a[pos];
        uint64_t add=hi+carry;
        uint64_t c1=add<hi;
        uint64_t sum2=x+add;
        uint64_t c2=sum2<x;
        a[pos]=sum2;
        carry=c1+c2;
        hi=0;
        if(!carry){
            break;
        }
        pos++;
    }
}

void num_fixed_mul(uint64_t *a,const uint64_t *b,size_t n){
    uint64_t x[NUM_FIXED_MAX_WORDS],y[NUM_FIXED_MAX_WORDS],out[NUM_FIXED_MAX_WORDS];
    memcpy(x,a,n*sizeof(uint64_t));
    memcpy(y,b,n*sizeof(uint64_t));
    memset(out,0,n*sizeof(uint64_t));
    for(size_t i=0;i<n;i++){
        for(size_t j=0;i+j<n;j++){
            uint64_t lo,hi;
            num_fixed_mul_word(x[i],y[j],&lo,&hi);
            num_fixed_add_product(out,n,i+j,lo,hi);
        }
    }
    memcpy(a,out,n*sizeof(uint64_t));
}

/* rem 比除数多一字，比较和相减都按多出来的那一字处理。 */
int num_fixed_ge(const uint64_t *a,const uint64_t *b,size_t n){
    if(a[n]){
        return 1;
    }
    for(size_t i=n;i-->0;){
        if(a[i]!=b[i]){
            return a[i]>b[i];
        }
    }
    return 1;
}

void num_fixed_sub_ext(uint64_t *a,const uint64_t *b,size_t n){
    uint64_t borrow=0;
    for(size_t i=0;i<n;i++){
        uint64_t x=a[i],y=b[i];
        uint64_t diff=x-y;
        uint64_t b1=x<y;
        uint64_t diff2=diff-borrow;
        uint64_t b2=diff<borrow;
        a[i]=diff2;
        borrow=b1+b2;
    }
    a[n]-=borrow;
}

void num_fixed_shift_in(uint64_t *a,size_t n,uint64_t bit){
    for(size_t i=0;i<n;i++){
        uint64_t carry=a[i]>>63;
        a[i]=(a[i]<<1)|bit;
        bit=carry;
    }
}

void num_fixed_udiv(uint64_t *q,const uint64_t *x,const uint64_t *y,size_t n){
    uint64_t rem[NUM_FIXED_MAX_WORDS+1];
    memset(rem,0,(n+1)*sizeof(uint64_t));
    for(size_t i=n*64;i-->0;){
        num_fixed_shift_in(rem,n+1,(x[i/64]>>(i%64))&1);
        if(num_fixed_ge(rem,y,n)){
            num_fixed_sub_ext(rem,y,n);
            q[i/64]|=UINT64_C(1)<<(i%64);
        }
    }
}

int num_fixed_div(uint64_t *a,const uint64_t *b,size_t n){
    uint64_t x[NUM_FIXED_MAX_WORDS],y[NUM_FIXED_MAX_WORDS],q[NUM_FIXED_MAX_WORDS];
    if(num_fixed_zero(b,n)){
        num_log_err("num_fixed_div: division by zero\n");
        return 1;
    }
    memcpy(x,a,n*sizeof(uint64_t));
    memcpy(y,b,n*sizeof(uint64_t));
    int negative=num_fixed_negative(x,n)!=num_fixed_negative(y,n);
    if(num_fixed_negative(x,n)){
        num_fixed_negate(x,n);
    }
    if(num_fixed_negative(y,n)){
        num_fixed_negate(y,n);
    }
    memset(q,0,n*sizeof(uint64_t));
    num_fixed_udiv(q,x,y,n);
    if(negative){
        num_fixed_negate(q,n);
    }
    memcpy(a,q,n*sizeof(uint64_t));
    return 0;
}

void num_fixed_left_bits_scalar(uint64_t *a,size_t n,unsigned bits){
    for(size_t i=n;i-->1;){
        a[i]=(a[i]<<bits)|(a[i-1]>>(64-bits));
    }
    a[0]<<=bits;
}

void num_fixed_right_bits_scalar(uint64_t *a,size_t n,unsigned bits){
    uint64_t fill=num_fixed_negative(a,n)?UINT64_MAX:0;
    for(size_t i=0;i+1<n;i++){
        a[i]=(a[i]>>bits)|(a[i+1]<<(64-bits));
    }
    a[n-1]=(a[n-1]>>bits)|(fill<<(64-bits));
}

void num_fixed_left_bits(uint64_t *a,size_t n,unsigned bits){
#if defined(__SSE2__)
    if((n&1)==0){
        for(size_t i=n;i>0;i-=2){
            size_t base=i-2;
            __m128i v=_mm_loadu_si128((const __m128i *)(a+base));
            __m128i prev=base?
                _mm_loadu_si128((const __m128i *)(a+base-1)):
                _mm_slli_si128(v,8);
            __m128i hi=_mm_srli_epi64(prev,(int)(64-bits));
            _mm_storeu_si128(
                (__m128i *)(a+base),
                _mm_or_si128(_mm_slli_epi64(v,(int)bits),hi)
            );
        }
        return;
    }
#endif
    num_fixed_left_bits_scalar(a,n,bits);
}

void num_fixed_right_bits(uint64_t *a,size_t n,unsigned bits){
#if defined(__SSE2__)
    if((n&1)==0){
        uint64_t fill=num_fixed_negative(a,n)?UINT64_MAX:0;
        __m128i fillv=fill?_mm_set1_epi32(-1):_mm_setzero_si128();
        for(size_t base=0;base<n;base+=2){
            __m128i v=_mm_loadu_si128((const __m128i *)(a+base));
            __m128i next=base+2<n?
                _mm_loadu_si128((const __m128i *)(a+base+2)):
                fillv;
            __m128i hi=_mm_slli_epi64(
                _mm_unpacklo_epi64(_mm_srli_si128(v,8),next),
                (int)(64-bits)
            );
            _mm_storeu_si128(
                (__m128i *)(a+base),
                _mm_or_si128(_mm_srli_epi64(v,(int)bits),hi)
            );
        }
        return;
    }
#endif
    num_fixed_right_bits_scalar(a,n,bits);
}

int num_fixed_left(uint64_t *a,size_t n,size_t shift){
    size_t total=n*64;
    if(!shift){
        return 0;
    }
    if(shift>=total){
        memset(a,0,n*sizeof(uint64_t));
        return 0;
    }
    size_t words=shift/64;
    unsigned bits=(unsigned)(shift%64);
    if(words){
        memmove(a+words,a,(n-words)*sizeof(uint64_t));
        memset(a,0,words*sizeof(uint64_t));
    }
    if(bits){
        num_fixed_left_bits(a,n,bits);
    }
    return 0;
}

int num_fixed_right(uint64_t *a,size_t n,size_t shift){
    size_t total=n*64;
    if(!shift){
        return 0;
    }
    uint64_t fill=num_fixed_negative(a,n)?UINT64_MAX:0;
    if(shift>=total){
        memset(a,fill?0xff:0,n*sizeof(uint64_t));
        return 0;
    }
    size_t words=shift/64;
    unsigned bits=(unsigned)(shift%64);
    if(words){
        memmove(a,a+words,(n-words)*sizeof(uint64_t));
        for(size_t i=n-words;i<n;i++){
            a[i]=fill;
        }
    }
    if(bits){
        num_fixed_right_bits(a,n,bits);
    }
    return 0;
}

int num128_add(num128_t *a,const num128_t *b){
    return num_fixed_add(a->v,b->v,2);
}

int num128_sub(num128_t *a,const num128_t *b){
    return num_fixed_sub(a->v,b->v,2);
}

int num128_mul(num128_t *a,const num128_t *b){
    num_fixed_mul(a->v,b->v,2);
    return 0;
}

int num128_div(num128_t *a,const num128_t *b){
    return num_fixed_div(a->v,b->v,2);
}

int num128_left(num128_t *a,size_t n){
    return num_fixed_left(a->v,2,n);
}

int num128_right(num128_t *a,size_t n){
    return num_fixed_right(a->v,2,n);
}

int num256_add(num256_t *a,const num256_t *b){
    return num_fixed_add(a->v,b->v,4);
}

int num256_sub(num256_t *a,const num256_t *b){
    return num_fixed_sub(a->v,b->v,4);
}

int num256_mul(num256_t *a,const num256_t *b){
    num_fixed_mul(a->v,b->v,4);
    return 0;
}

int num256_div(num256_t *a,const num256_t *b){
    return num_fixed_div(a->v,b->v,4);
}

int num256_left(num256_t *a,size_t n){
    return num_fixed_left(a->v,4,n);
}

int num256_right(num256_t *a,size_t n){
    return num_fixed_right(a->v,4,n);
}

int num512_add(num512_t *a,const num512_t *b){
    return num_fixed_add(a->v,b->v,8);
}

int num512_sub(num512_t *a,const num512_t *b){
    return num_fixed_sub(a->v,b->v,8);
}

int num512_mul(num512_t *a,const num512_t *b){
    num_fixed_mul(a->v,b->v,8);
    return 0;
}

int num512_div(num512_t *a,const num512_t *b){
    return num_fixed_div(a->v,b->v,8);
}

int num512_left(num512_t *a,size_t n){
    return num_fixed_left(a->v,8,n);
}

int num512_right(num512_t *a,size_t n){
    return num_fixed_right(a->v,8,n);
}

num_bn_t num_bn_read_be(const unsigned char *p,size_t n){
    num_bn_t x={{0}};
    if(!p||n>sizeof x.d){
        num_log_err("num_bn_read_be: invalid input\n");
        return x;
    }
    for(unsigned i=0;i<n;i++){
        x.d[i/4]|=(uint32_t)p[n-1-i]<<(8*(i%4));
    }
    return x;
}

void num_bn_write_be(unsigned char *p,size_t n,const num_bn_t *x){
    if(!p||!x||n>sizeof x->d){
        num_log_err("num_bn_write_be: invalid output\n");
        return;
    }
    for(unsigned i=0;i<n;i++){
        p[n-1-i]=(unsigned char)(x->d[i/4]>>(8*(i%4)));
    }
}

uint32_t num_bn_sub(num_bn_t *r,const num_bn_t *a,const num_bn_t *b,unsigned w){
    if(!r||!a||!b||w>128){
        num_log_err("num_bn_sub: invalid input\n");
        return 0;
    }
    uint64_t borrow=0;
    for(unsigned i=0;i<w;i++){
        uint64_t v=(uint64_t)a->d[i]-b->d[i]-borrow;
        r->d[i]=(uint32_t)v;
        borrow=v>>63;
    }
    memset(r->d+w,0,(128-w)*sizeof *r->d);
    return (uint32_t)borrow;
}

unsigned num_bn_is_zero(const num_bn_t *a,unsigned w){
    if(!a||w>128){
        num_log_err("num_bn_is_zero: invalid input\n");
        return 0;
    }
    uint32_t v=0;
    for(unsigned i=0;i<w;i++){
        v|=a->d[i];
    }
    return v==0;
}

void num_bn_select(num_bn_t *a,const num_bn_t *b,unsigned bit,unsigned w){
    if(!a||!b||bit>1||w>128){
        num_log_err("num_bn_select: invalid input\n");
        return;
    }
    for(unsigned i=0;i<w;i++){
        a->d[i]^=(a->d[i]^b->d[i])&(0U-bit);
    }
}

void num_mod_reduce_once(const num_mod_t *f,num_bn_t *a,unsigned high){
    num_bn_t t;
    unsigned borrow=num_bn_sub(&t,a,&f->m,f->w);
    num_bn_select(a,&t,high|(borrow^1),f->w);
}

void num_mod_add(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b){
    uint64_t c=0;
    for(unsigned i=0;i<f->w;i++){
        c+=(uint64_t)a->d[i]+b->d[i];
        r->d[i]=(uint32_t)c;
        c>>=32;
    }
    memset(r->d+f->w,0,(128-f->w)*sizeof *r->d);
    num_mod_reduce_once(f,r,(unsigned)c);
}

void num_mod_sub(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b){
    uint32_t mask=0U-num_bn_sub(r,a,b,f->w);
    uint64_t c=0;
    for(unsigned i=0;i<f->w;i++){
        c+=(uint64_t)r->d[i]+(mask&f->m.d[i]);
        r->d[i]=(uint32_t)c;
        c>>=32;
    }
}

int num_mod_init(num_mod_t *f,const unsigned char *m,size_t n){
    if(!f||!m||!n||n>sizeof f->m.d||!m[0]||!(m[n-1]&1)||(n==1&&m[0]==1)){
        num_log_err("num_mod_init: invalid odd modulus\n");
        return 1;
    }
    f->m=num_bn_read_be(m,n);
    f->w=(unsigned)((n+3)/4);
    uint32_t x=1;
    for(unsigned i=0;i<5;i++){
        x*=2-f->m.d[0]*x;
    }
    f->inv=0U-x;
    f->one=(num_bn_t){{1}};
    for(unsigned i=0;i<f->w*32;i++){
        num_mod_add(f,&f->one,&f->one,&f->one);
    }
    f->rr=f->one;
    for(unsigned i=0;i<f->w*32;i++){
        num_mod_add(f,&f->rr,&f->rr,&f->rr);
    }
    return 0;
}

void num_mont_mul(const num_mod_t *f,num_bn_t *r,const num_bn_t *a,const num_bn_t *b){
    uint32_t t[130]={0};
    unsigned w=f->w;
    for(unsigned i=0;i<w;i++){
        uint64_t c=0;
        for(unsigned j=0;j<w;j++){
            c+=(uint64_t)a->d[i]*b->d[j]+t[j];
            t[j]=(uint32_t)c;
            c>>=32;
        }
        c+=t[w];
        t[w]=(uint32_t)c;
        t[w+1]=(uint32_t)(c>>32);
        uint32_t q=t[0]*f->inv;
        c=0;
        for(unsigned j=0;j<w;j++){
            c+=(uint64_t)q*f->m.d[j]+t[j];
            if(j){
                t[j-1]=(uint32_t)c;
            }
            c>>=32;
        }
        c+=t[w];
        t[w-1]=(uint32_t)c;
        t[w]=t[w+1]+(uint32_t)(c>>32);
    }
    memcpy(r->d,t,w*sizeof *t);
    memset(r->d+w,0,(128-w)*sizeof *r->d);
    num_mod_reduce_once(f,r,t[w]);
}

void num_mont_decode(const num_mod_t *f,num_bn_t *a){
    const num_bn_t one={{1}};
    num_mont_mul(f,a,a,&one);
}

void num_mont_pow(const num_mod_t *f,num_bn_t *a,const num_bn_t *e,unsigned bits){
    if(bits>4096){
        num_log_err("num_mont_pow: exponent too long\n");
        return;
    }
    num_bn_t r=f->one,t;
    while(bits--){
        num_mont_mul(f,&r,&r,&r);
        num_mont_mul(f,&t,&r,a);
        num_bn_select(&r,&t,(e->d[bits/32]>>(bits%32))&1,f->w);
    }
    *a=r;
}

int num_mod_valid(const num_mod_t *f,const num_bn_t *a){
    num_bn_t t;
    return num_bn_sub(&t,a,&f->m,128)&(1^num_bn_is_zero(a,128));
}

void num_mont_inv_prime(const num_mod_t *f,num_bn_t *a){
    const num_bn_t two={{2}};
    num_bn_t e;
    num_bn_sub(&e,&f->m,&two,f->w);
    num_mont_pow(f,a,&e,f->w*32);
}

#ifndef DARRAY_H
#undef da_init
#undef da_resize
#undef da_clear
#endif
#undef NUM_SIGN
#undef NUM_BITS
#undef num_log_err
#endif
#endif
