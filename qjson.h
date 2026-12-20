#ifndef QJSON_H
#define QJSON_H

#include <stddef.h>

typedef enum {
    QJSON_NULL,
    QJSON_STRING,
    QJSON_INTEGER,
    QJSON_FLOAT,
    QJSON_BOOLEAN,
    QJSON_ARRAY,
    QJSON_OBJECT
}qjson_type_t;

typedef struct {
    char *key;
    qjson_type_t *value;
    size_t key_size;
}qjson_pair_t;

typedef struct {
    qjson_type_t tp;
    char *str;
    size_t size;   /* 解码后的字节数，不含末尾终止符 */
}qjson_string_t;

typedef struct {
    qjson_type_t tp;
    long v;
}qjson_integer_t;

typedef struct {
    qjson_type_t tp;
    double v;
}qjson_float_t;

typedef struct {
    qjson_type_t tp;
    int v;
}qjson_boolean_t;

typedef struct {
    qjson_type_t tp;
    qjson_type_t **items;
    size_t size;
}qjson_array_t;

typedef struct {
    qjson_type_t tp;
    qjson_pair_t *pairs;
    size_t size;
}qjson_object_t;

typedef struct {
    qjson_type_t *root;
}qjson_t;

/* 原地解码，即使失败也可能修改 file。键和字符串借用缓冲区，卸载前须保持有效。
   对象保留输入顺序和重复键，路径查找（如 a.b[0]）取最后一个匹配项。 */
qjson_t qjson_load(char *file);
qjson_type_t *qjson_find(qjson_type_t *root,const char *key);
void qjson_unload(qjson_t *doc);

#ifdef RBTREE_H
typedef struct {
    rbtree_t tree;
    size_t clock;      /* 逻辑时钟：每次查找加 1 */
    size_t capacity;   /* 条目数上限，0 表示不限制 */
    size_t max_age;    /* 多少次查找没被查过就淘汰，0 表示不按期限淘汰 */
}qjson_cache_t;
void qjson_init_cache(qjson_cache_t *cache,size_t capacity,size_t max_age);
qjson_type_t *qjson_find_with_cache(qjson_t *file,qjson_cache_t *cache,const char *key);
void qjson_free_cache(qjson_cache_t *cache);
size_t qjson_cache_trim(qjson_cache_t *cache);
#endif

#ifdef QJSON_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#ifdef QJSON_DEBUG_OUTPUT
#include <stdio.h>
#define qjson_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define qjson_log_err(...) ((void)0)
#endif

static qjson_type_t *qjson_parse_value(char *file,size_t *i,int depth);
static qjson_type_t *qjson_parse_array(char *file,size_t *i,int depth);
static qjson_type_t *qjson_parse_object(char *file,size_t *i,int depth);

/* 解析 p 处的下标（p 指向 '[' 之后），成功时把最终下标写进 *idx 并返回 ']' 之后的位置。
   只接受十进制数字，可以带一个前导 '-' 表示从末尾倒数；空、越界或溢出都返回 NULL */
static const char *qjson_parse_index(const char *p,size_t size,size_t *idx){
    int neg=0;
    if(*p=='-'){
        neg=1;
        p++;
    }
    if(*p<'0'||*p>'9'){
        return NULL;
    }
    size_t mag=0;
    while(*p>='0'&&*p<='9'){
        size_t d=(size_t)(*p-'0');
        if(mag>(~(size_t)0-d)/10){
            return NULL;
        }
        mag=mag*10+d;
        p++;
    }
    if(*p!=']'){
        return NULL;
    }
    p++;
    if(neg&&mag!=0){
        if(mag>size){
            return NULL;
        }
        *idx=size-mag;
    }else{
        if(mag>=size){
            return NULL;
        }
        *idx=mag;
    }
    return p;
}

static size_t qjson_utf8_encode(unsigned long code,char *out){
    size_t n=0;
    if(code<0x80){
        out[n++]=(char)code;
    }else if(code<0x800){
        out[n++]=(char)(0xC0|(code>>6));
        out[n++]=(char)(0x80|(code&0x3F));
    }else if(code<0x10000){
        out[n++]=(char)(0xE0|(code>>12));
        out[n++]=(char)(0x80|((code>>6)&0x3F));
        out[n++]=(char)(0x80|(code&0x3F));
    }else{
        out[n++]=(char)(0xF0|(code>>18));
        out[n++]=(char)(0x80|((code>>12)&0x3F));
        out[n++]=(char)(0x80|((code>>6)&0x3F));
        out[n++]=(char)(0x80|(code&0x3F));
    }
    return n;
}

static void qjson_free_value(qjson_type_t *value){
    if(value==NULL){
        return;
    }

    qjson_type_t tp=*value;
    if(tp==QJSON_ARRAY){
        qjson_array_t *arr=(qjson_array_t *)value;
        for(size_t i=0;i<arr->size;i++){
            qjson_free_value(arr->items[i]);
        }
        free(arr->items);
    }else if(tp==QJSON_OBJECT){
        qjson_object_t *table=(qjson_object_t *)value;
        for(size_t i=0;i<table->size;i++){
            qjson_free_value(table->pairs[i].value);
        }
        free(table->pairs);
    }
    free(value);
}

/* 分配一个节点：size 是具体节点结构体的大小，tp 是类型标签，其余字段清零 */
static qjson_type_t *qjson_new_node(size_t size,qjson_type_t tp){
    qjson_type_t *value=calloc(1,size);
    if(value==NULL){
        qjson_log_err("qjson_new_node: allocation failed\n");
        return NULL;
    }
    *value=tp;
    return value;
}

void qjson_unload(qjson_t *doc){
    if(doc==NULL){
        return;
    }
    qjson_free_value(doc->root);
    doc->root=NULL;
}
/* 嵌套层数上限：解析是递归的，不设限的话 "[[[[..." 这样的输入会把栈打爆 */
#define QJSON_MAX_DEPTH 256

/* 语法错误统一走这个宏：QJSON_DEBUG_OUTPUT 关闭时整条展开为空，偏移量不会被求值 */
#define QJSON_SYNTAX_ERROR(pos) qjson_log_err("%s: syntax error at offset %zu\n",__func__,(size_t)(pos))
/* JSON 的空白只有这四种；注释不是 JSON 语法的一部分 */
static void qjson_skip_space(char *file,size_t *i){
    while(file[*i]==' '||file[*i]=='\t'||file[*i]=='\n'||file[*i]=='\r'){
        (*i)++;
    }
}

/* 读 4 位十六进制；不是合法的 4 位十六进制时返回 (unsigned long)-1 */
static unsigned long qjson_parse_hex4(char *file,size_t pos){
    unsigned long code=0;
    for(size_t k=0;k<4;k++){
        char c=file[pos+k];
        unsigned d;
        if(c>='0'&&c<='9'){
            d=(unsigned)(c-'0');
        }else if(c>='a'&&c<='f'){
            d=(unsigned)(c-'a'+10);
        }else if(c>='A'&&c<='F'){
            d=(unsigned)(c-'A'+10);
        }else{
            return (unsigned long)-1;
        }
        code=code*16+d;
    }
    return code;
}

/* 解析 \uXXXX（file[pos] 是 'u'），UTF-8 写入缓冲区，返回消费的字符数。
   高代理项后面必须紧跟 \uXXXX 低代理项，落单的代理项返回 0 */
static size_t qjson_parse_esc_unicode(char *file,size_t pos,char **out){
    unsigned long code=qjson_parse_hex4(file,pos+1);
    if(code==(unsigned long)-1){
        return 0;
    }

    size_t used=6;   /* \uXXXX */
    if(code>=0xD800&&code<=0xDBFF){
        /* pos 是 'u'，所以下一个转义的反斜杠在 pos+5 */
        if(file[pos+5]!='\\'||file[pos+6]!='u'){
            return 0;
        }
        unsigned long low=qjson_parse_hex4(file,pos+7);
        if(low<0xDC00||low>0xDFFF){
            return 0;
        }
        code=0x10000+((code-0xD800)<<10)+(low-0xDC00);
        used=12;
    }else if(code>=0xDC00&&code<=0xDFFF){
        return 0;
    }

    *out+=qjson_utf8_encode(code,*out);
    return used;
}

/* 处理 file[*j] 处的转义序列（file[*j] 是反斜杠），解码结果写入缓冲区，
   *j 移到转义之后；不是合法转义时返回 1。
   JSON 只认 \" \\ \/ \b \f \n \r \t \uXXXX，没有 C 里的 \a \v \xHH \NNN */
static int qjson_parse_escape(char *file,size_t *j,char **out){
    char e=file[*j+1];
    char ch=e;
    if(e=='u'){
        size_t used=qjson_parse_esc_unicode(file,*j+1,out);
        if(used==0){
            return 1;
        }
        *j+=used;
        return 0;
    }

    switch(e){
    case 'b':
        ch='\b';
        break;
    case 'f':
        ch='\f';
        break;
    case 'n':
        ch='\n';
        break;
    case 'r':
        ch='\r';
        break;
    case 't':
        ch='\t';
        break;
    case '\"':
    case '\\':
    case '/':
        break;
    default:
        return 1;
    }
    *(*out)++=ch;
    *j+=2;
    return 0;
}

/* 校验 file[pos] 处的多字节 UTF-8 序列，返回它占的字节数（2~4）。
   截断、过长编码、代理区、超出 U+10FFFF 都返回 0 */
static size_t qjson_utf8_len(char *file,size_t pos){
    unsigned char c=(unsigned char)file[pos];
    unsigned long code;
    unsigned long min;
    size_t n;
    if(c>=0xC2&&c<=0xDF){
        n=2;
        code=(unsigned long)(c&0x1F);
        min=0x80;
    }else if(c>=0xE0&&c<=0xEF){
        n=3;
        code=(unsigned long)(c&0x0F);
        min=0x800;
    }else if(c>=0xF0&&c<=0xF4){
        n=4;
        code=(unsigned long)(c&0x07);
        min=0x10000;
    }else{
        return 0;
    }

    for(size_t k=1;k<n;k++){
        unsigned char cc=(unsigned char)file[pos+k];
        if((cc&0xC0)!=0x80){
            return 0;
        }
        code=(code<<6)|(unsigned long)(cc&0x3F);
    }
    if(code<min||code>0x10FFFF||(code>=0xD800&&code<=0xDFFF)){
        return 0;
    }
    return n;
}

/* 解码后的字节不会比原文长，写指针始终在读指针之前或与之重合。 */
static char *qjson_parse_string(char *file,size_t *pos,size_t *size){
    size_t j=*pos;
    if(file[j]!='"'){
        QJSON_SYNTAX_ERROR(j);
        return NULL;
    }
    char *start=file+(++j);
    char *out=start;
    while(file[j]!='"'){
        unsigned char c=(unsigned char)file[j];
        if(c=='\\'){
            if(qjson_parse_escape(file,&j,&out)){
                QJSON_SYNTAX_ERROR(j);
                return NULL;
            }
            continue;
        }
        size_t n=c<0x80?1:qjson_utf8_len(file,j);
        if(c<0x20||n==0){
            QJSON_SYNTAX_ERROR(j);
            return NULL;
        }
        if(out!=file+j){
            memmove(out,file+j,n);
        }
        out+=n;
        j+=n;
    }
    *out='\0';
    *size=(size_t)(out-start);
    *pos=j+1;
    return start;
}

/* 按 2 的幂扩容，避免每插入一个成员都重新分配。 */
static void *qjson_grow(void *items,size_t count,size_t width){
    if(count&&(count&(count-1))){
        return items;
    }
    void *next=NULL;
    if(count<=(size_t)-1/width/2){
        next=realloc(items,(count?count*2:1)*width);
    }
    if(next==NULL){
        qjson_log_err("qjson_grow: allocation failed\n");
    }
    return next;
}

/* 把已经过文法校验的十进制整数文本（-?(0|[1-9][0-9]*)）转成 long；
   放不进 long 时返回 0，由调用方退化成浮点 */
static int qjson_text_to_long(const char *text,size_t len,long *out){
    size_t k=0;
    int neg=0;
    if(text[k]=='-'){
        neg=1;
        k++;
    }

    unsigned long acc=0;
    for(;k<len;k++){
        unsigned long d=(unsigned long)(text[k]-'0');
        if(acc>(~(unsigned long)0-d)/10){
            return 0;
        }
        acc=acc*10+d;
    }

    if(neg){
        if(acc>(unsigned long)LONG_MAX+1UL){
            return 0;
        }
        *out=(long)(0-acc);
    }else{
        if(acc>(unsigned long)LONG_MAX){
            return 0;
        }
        *out=(long)acc;
    }
    return 1;
}

static qjson_type_t *qjson_parse_number(char *file,size_t *i){
#define i (*i)

    size_t start=i;
    size_t j=i;
    int is_float=0;

    if(file[j]=='-'){
        j++;
    }
    if(file[j]=='0'){
        j++;   /* 前导 0 后面不能再跟数字，"01" 由调用方的分隔符检查拒绝 */
    }else if(file[j]>='1'&&file[j]<='9'){
        while(file[j]>='0'&&file[j]<='9'){
            j++;
        }
    }else{
        QJSON_SYNTAX_ERROR(j);
        return NULL;
    }

    if(file[j]=='.'){
        is_float=1;
        j++;
        if(file[j]<'0'||file[j]>'9'){
            QJSON_SYNTAX_ERROR(j);
            return NULL;
        }
        while(file[j]>='0'&&file[j]<='9'){
            j++;
        }
    }
    if(file[j]=='e'||file[j]=='E'){
        is_float=1;
        j++;
        if(file[j]=='+'||file[j]=='-'){
            j++;
        }
        if(file[j]<'0'||file[j]>'9'){
            QJSON_SYNTAX_ERROR(j);
            return NULL;
        }
        while(file[j]>='0'&&file[j]<='9'){
            j++;
        }
    }

    qjson_type_t *value=NULL;
    long iv=0;
    if(!is_float&&qjson_text_to_long(&file[start],j-start,&iv)){
        value=qjson_new_node(sizeof(qjson_integer_t),QJSON_INTEGER);
        if(value!=NULL){
            ((qjson_integer_t *)value)->v=iv;
        }
    }else{
        value=qjson_new_node(sizeof(qjson_float_t),QJSON_FLOAT);
        if(value!=NULL){
            ((qjson_float_t *)value)->v=strtod(file+start,NULL);
        }
    }
    if(value==NULL){
        return NULL;
    }

    i=j;
    return value;

#undef i
}

/* 解析 true / false / null；后面该是分隔符，交给调用方检查 */
static qjson_type_t *qjson_parse_literal(char *file,size_t *i){
#define i (*i)

    size_t len=0;
    qjson_type_t *value=NULL;
    if(strncmp(&file[i],"true",4)==0){
        len=4;
        value=qjson_new_node(sizeof(qjson_boolean_t),QJSON_BOOLEAN);
        if(value!=NULL){
            ((qjson_boolean_t *)value)->v=1;
        }
    }else if(strncmp(&file[i],"false",5)==0){
        len=5;
        value=qjson_new_node(sizeof(qjson_boolean_t),QJSON_BOOLEAN);
    }else if(strncmp(&file[i],"null",4)==0){
        len=4;
        value=qjson_new_node(sizeof(qjson_type_t),QJSON_NULL);
    }else{
        QJSON_SYNTAX_ERROR(i);
        return NULL;
    }
    if(value==NULL){
        return NULL;
    }

    i+=len;
    return value;

#undef i
}

static qjson_type_t *qjson_parse_value(char *file,size_t *i,int depth){
#define i (*i)

    qjson_skip_space(file,&i);
    char c=file[i];
    if(c=='{'||c=='['){
        /* 层数要在这里拦：解析是递归的，不设限的话 "[[[[..." 会把栈打爆 */
        if(depth>=QJSON_MAX_DEPTH){
            qjson_log_err("qjson_parse_value: nesting deeper than %d levels\n",QJSON_MAX_DEPTH);
            return NULL;
        }
        if(c=='{'){
            return qjson_parse_object(file,&i,depth);
        }
        return qjson_parse_array(file,&i,depth);
    }
    if(c=='\"'){
        size_t size;
        char *str=qjson_parse_string(file,&i,&size);
        if(str==NULL){
            return NULL;
        }
        qjson_string_t *v=(qjson_string_t *)qjson_new_node(sizeof(*v),QJSON_STRING);
        if(v!=NULL){
            v->str=str;
            v->size=size;
        }
        return (qjson_type_t *)v;
    }
    if(c=='t'||c=='f'||c=='n'){
        return qjson_parse_literal(file,&i);
    }
    if(c=='-'||(c>='0'&&c<='9')){
        return qjson_parse_number(file,&i);
    }

    QJSON_SYNTAX_ERROR(i);
    return NULL;

#undef i
}

static qjson_type_t *qjson_parse_array(char *file,size_t *i,int depth){
#define i (*i)

    qjson_type_t *value=qjson_new_node(sizeof(qjson_array_t),QJSON_ARRAY);
    if(value==NULL){
        return NULL;
    }
    qjson_array_t *arr=(qjson_array_t *)value;

    i++;   /* '[' */
    qjson_skip_space(file,&i);
    if(file[i]==']'){
        i++;
        return value;
    }

    for(;;){
        qjson_type_t *item=qjson_parse_value(file,&i,depth+1);
        if(item==NULL){
            break;   /* 错误已经记过 */
        }
        qjson_type_t **items=qjson_grow(arr->items,arr->size,sizeof(*items));
        if(items==NULL){
            qjson_free_value(item);
            break;
        }
        arr->items=items;
        items[arr->size++]=item;

        qjson_skip_space(file,&i);
        if(file[i]==','){
            i++;
            continue;
        }
        if(file[i]==']'){
            i++;
            return value;
        }
        QJSON_SYNTAX_ERROR(i);
        break;
    }

    qjson_free_value(value);
    return NULL;

#undef i
}

static qjson_type_t *qjson_parse_object(char *file,size_t *i,int depth){
#define i (*i)

    qjson_type_t *value=qjson_new_node(sizeof(qjson_object_t),QJSON_OBJECT);
    if(value==NULL){
        return NULL;
    }
    qjson_object_t *object=(qjson_object_t *)value;

    i++;   /* '{' */
    qjson_skip_space(file,&i);
    if(file[i]=='}'){
        i++;
        return value;
    }

    for(;;){
        qjson_skip_space(file,&i);
        size_t len;
        char *key=qjson_parse_string(file,&i,&len);
        if(key==NULL){
            break;   /* 错误已经记过 */
        }

        qjson_skip_space(file,&i);
        if(file[i]!=':'){
            QJSON_SYNTAX_ERROR(i);
            break;
        }
        i++;

        qjson_type_t *member=qjson_parse_value(file,&i,depth+1);
        if(member==NULL){
            break;
        }
        qjson_pair_t *pairs=qjson_grow(object->pairs,object->size,sizeof(*pairs));
        if(pairs==NULL){
            qjson_free_value(member);
            break;
        }
        object->pairs=pairs;
        pairs[object->size++]=(qjson_pair_t){key,member,len};

        qjson_skip_space(file,&i);
        if(file[i]==','){
            i++;
            continue;
        }
        if(file[i]=='}'){
            i++;
            return value;
        }
        QJSON_SYNTAX_ERROR(i);
        break;
    }

    qjson_free_value(value);
    return NULL;

#undef i
}

static qjson_type_t *qjson_parse_document(char *file,size_t *i){
#define i (*i)

    /* RFC 8259 允许解析时忽略开头的 UTF-8 BOM */
    if((unsigned char)file[0]==0xEF&&(unsigned char)file[1]==0xBB&&(unsigned char)file[2]==0xBF){
        i=3;
    }

    qjson_type_t *root=qjson_parse_value(file,&i,0);
    if(root==NULL){
        return NULL;   /* 错误已经记过 */
    }

    qjson_skip_space(file,&i);
    if(file[i]!='\0'){
        QJSON_SYNTAX_ERROR(i);   /* 根值后面只允许空白 */
        qjson_free_value(root);
        return NULL;
    }
    return root;

#undef i
}

qjson_t qjson_load(char *file){
    size_t pos=0;
    qjson_t doc={NULL};
    if(file==NULL){
        qjson_log_err("qjson_load: file is NULL\n");
        return doc;
    }
    doc.root=qjson_parse_document(file,&pos);
    return doc;
}

static qjson_type_t *qjson_get(qjson_object_t *object,const char *seg,size_t len){
    for(size_t i=object->size;i>0;i--){
        qjson_pair_t *pair=&object->pairs[i-1];
        if(pair->key_size==len&&memcmp(pair->key,seg,len)==0){
            return pair->value;
        }
    }
    return NULL;
}

qjson_type_t *qjson_find(qjson_type_t *root,const char *key){
    if(root==NULL||key==NULL||key[0]=='\0'){
        return NULL;
    }

    qjson_type_t *cur=root;
    const char *p=key;
    for(;;){
        if(*p=='['){
            if(*cur!=QJSON_ARRAY){
                return NULL;
            }
            qjson_array_t *arr=(qjson_array_t *)cur;
            size_t idx;
            p=qjson_parse_index(p+1,arr->size,&idx);
            if(p==NULL){
                return NULL;
            }
            cur=arr->items[idx];
        }else{
            const char *end=p;
            while(*end!='\0'&&*end!='.'&&*end!='['){
                end++;
            }
            if(end==p||*cur!=QJSON_OBJECT){
                return NULL;
            }
            cur=qjson_get((qjson_object_t *)cur,p,(size_t)(end-p));
            p=end;
        }
        if(cur==NULL){
            return NULL;
        }

        if(*p=='\0'){
            return cur;
        }
        if(*p=='['){
            continue;
        }
        if(*p=='.'){
            p++;
            if(*p=='\0'||*p=='.'||*p=='['){
                return NULL;   /* 空段：末尾的点或连续的 '.'、'.' 后直接跟 '[' */
            }
            continue;
        }
        return NULL;   /* 下标后面只能接 '.'、'[' 或结束 */
    }
}

#ifdef RBTREE_H
typedef struct {
    void *ptr;     /* *_find 返回的指针；文档里没有这个键时是 NULL */
    size_t last;   /* 最后一次被查时的 clock */
}qjson_cache_entry_t;

typedef rbtree_key_t(char *,qjson_cache_entry_t) qjson_cache_pair_t;

static int qjson_cache_cmp(void *a,void *b){
    return strcmp(*(char **)a,*(char **)b);
}

static void qjson_cache_init(qjson_cache_t *cache,size_t capacity,size_t max_age){
    if(cache==NULL){
        qjson_log_err("qjson_cache_init: cache is NULL\n");
        return;
    }
    if(rbtree_init(&cache->tree,sizeof(char *),sizeof(qjson_cache_entry_t),qjson_cache_cmp)!=0){
        qjson_log_err("qjson_cache_init: init failed\n");
    }
    cache->clock=0;
    cache->capacity=capacity;
    cache->max_age=max_age;
}

/* 缓存命中返回 1，值写进 *out（没找到过的键也在缓存里，值是 NULL）；未命中返回 0。
   每次调用把逻辑时钟加 1，命中的条目记下这次的时钟 */
static int qjson_cache_get(qjson_cache_t *cache,const char *key,void **out){
    if(cache==NULL||key==NULL){
        return 0;
    }
    cache->clock++;

    char *k=(char *)key;
    qjson_cache_pair_t *pair=(qjson_cache_pair_t *)rbtree_find(&cache->tree,&k);
    if(pair==NULL){
        return 0;
    }
    pair->value.last=cache->clock;
    *out=pair->value.ptr;
    return 1;
}

/* 摘掉一个条目：树按 key 找到节点并释放它，之后再放掉键名的拷贝 */
static void qjson_cache_erase(qjson_cache_t *cache,char *k){
    rbtree_erase(&cache->tree,&k);
    free(k);
}

/* 删掉超过期限没被查过的条目，返回删掉的条数；没设期限时什么都不做 */
static size_t qjson_cache_drop_expired(qjson_cache_t *cache){
    if(cache==NULL||cache->max_age==0){
        return 0;
    }

    size_t removed=0;
    for(size_t i=0;i<rbtree_size(&cache->tree);){
        qjson_cache_pair_t *pair=(qjson_cache_pair_t *)rbtree_at(&cache->tree,i);
        if(pair==NULL){
            break;
        }
        /* last 只会是过去的时钟读数，差值不会下溢 */
        if(cache->clock-pair->value.last>cache->max_age){
            qjson_cache_erase(cache,pair->key);   /* 删掉后后面的条目往前挪，i 不动 */
            removed++;
        }else{
            i++;
        }
    }
    return removed;
}

/* 超过容量上限时，从最久没被查的条目开始删到不超为止 */
static void qjson_cache_enforce_capacity(qjson_cache_t *cache){
    if(cache==NULL){
        return;
    }
    while(cache->capacity>0&&rbtree_size(&cache->tree)>cache->capacity){
        qjson_cache_pair_t *oldest=NULL;
        for(size_t i=0;i<rbtree_size(&cache->tree);i++){
            qjson_cache_pair_t *pair=(qjson_cache_pair_t *)rbtree_at(&cache->tree,i);
            if(pair!=NULL&&(oldest==NULL||pair->value.last<oldest->value.last)){
                oldest=pair;
            }
        }
        if(oldest==NULL){
            break;
        }
        qjson_cache_erase(cache,oldest->key);
    }
}

/* 把 key 和查到的值存进缓存，key 拷贝一份；value 可以是 NULL（文档里没有这个键）。
   存之前先清掉超期条目，免得为了腾位置把还新鲜的条目挤出去 */
static void qjson_cache_put(qjson_cache_t *cache,const char *key,void *value){
    if(cache==NULL||key==NULL){
        return;
    }
    qjson_cache_drop_expired(cache);

    qjson_cache_pair_t pair;
    pair.key=malloc(strlen(key)+1);
    if(pair.key==NULL){
        qjson_log_err("qjson_cache_put: malloc %zu bytes failed: %s\n",strlen(key)+1,strerror(errno));
        return;
    }
    strcpy(pair.key,key);
    pair.value.ptr=value;
    pair.value.last=cache->clock;
    /* 返回非 0 要么是键已经在树里（这份拷贝没用上），要么是插入失败，两种都得放掉它 */
    int rc=rbtree_insert(&cache->tree,&pair);
    if(rc==127){
        qjson_log_err("qjson_cache_put: insert failed\n");
    }
    if(rc!=0){
        free(pair.key);
    }
    qjson_cache_enforce_capacity(cache);
}

/* 先放掉每个条目里拷贝的 key，再清空树；clock / capacity / max_age 保留 */
static void qjson_cache_free(qjson_cache_t *cache){
    if(cache==NULL){
        qjson_log_err("qjson_cache_free: cache is NULL\n");
        return;
    }
    size_t size=rbtree_size(&cache->tree);
    for(size_t i=0;i<size;i++){
        qjson_cache_pair_t *pair=(qjson_cache_pair_t *)rbtree_at(&cache->tree,i);
        free(pair->key);
    }
    rbtree_clear(&cache->tree);
}

void qjson_init_cache(qjson_cache_t *cache,size_t capacity,size_t max_age){
    qjson_cache_init(cache,capacity,max_age);
}

qjson_type_t *qjson_find_with_cache(qjson_t *file,qjson_cache_t *cache,const char *key){
    void *hit=NULL;
    if(qjson_cache_get(cache,key,&hit)){
        return (qjson_type_t *)hit;
    }

    qjson_type_t *value=file==NULL?NULL:qjson_find(file->root,key);
    if(file!=NULL){
        qjson_cache_put(cache,key,value);
    }
    return value;
}

void qjson_free_cache(qjson_cache_t *cache){
    qjson_cache_free(cache);
}

size_t qjson_cache_trim(qjson_cache_t *cache){
    return qjson_cache_drop_expired(cache);
}

#endif

#undef QJSON_SYNTAX_ERROR
#undef QJSON_MAX_DEPTH
#undef qjson_log_err
#endif
#endif
