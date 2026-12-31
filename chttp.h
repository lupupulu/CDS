#ifndef CHTTP_H
#define CHTTP_H

#include <stddef.h>

typedef struct {
    const char *data;
    size_t len;
}chttp_str_t;

typedef struct {
    chttp_str_t name;
    chttp_str_t value;
}chttp_header_t;

typedef struct {
    chttp_str_t method;
    chttp_str_t request_target;
    chttp_str_t http;
    int version_major;
    int version_minor;

    chttp_header_t *headers;
    size_t header_count;
    size_t header_count_real; /* headers 的元素容量，传入 0 时自动分配 */

    const unsigned char *body;
    size_t body_len;

    int response; /* 正数为响应，负数为请求，0 自动判断 */
    int status_code;
    chttp_str_t reason_phrase;
}chttp_t;

/* response 为 0 时按 HTTP/ 前缀判断，成功回填 1 或 -1。
 * len 按字节计，切片借用 data；除 1xx、204、304 外，空行后全部算正文。
 * 零初始化 out 可自动分配 headers，成功后回填容量，由调用者 free。
 * 非零容量须提供对应数组，不扩容或释放。成功返回 0，失败返回 1，
 * 保留输入的 response 和固定数组及容量，数组内容可能已部分改写。 */
int chttp_parse_message(chttp_t *out,const char *data,size_t len);

/* response 为 0 时按 status_code 非零判断响应。buf->data 必须指向
 * 与输入不重叠的可写内存，buf->len 传入容量（含末尾 NUL）。
 * data 为 NULL 时只测长。成功返回 0，回填不含末尾 NUL 的消息长度。
 * 消息无效或容量不足返回 1，保持缓冲区和 len 不变。 */
int chttp_generate_message(chttp_str_t *buf,chttp_t *in);

/* 用 malloc 生成消息，len 不含末尾 NUL，失败返回 {NULL,0}。
 * 仅对本函数返回的消息调用 free((void *)msg.data)，解析切片借用输入。 */
chttp_str_t chttp_create_message(chttp_t *in);

#ifdef CHTTP_IMPLEMENTATION

#include <stdlib.h>
#include <string.h>

#ifdef CHTTP_DEBUG_OUTPUT
#include <stdio.h>
#define chttp_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define chttp_log_err(...) ((void)0)
#endif

#define CHTTP_TOKEN_CHAR(c) \
    (((c)>='a'&&(c)<='z')||((c)>='A'&&(c)<='Z')||((c)>='0'&&(c)<='9')|| \
    ((c)!=0&&strchr("!#$%&'*+-.^_`|~",(unsigned char)(c))!=NULL))

#define CHTTP_CRLF(p,len) \
    ((len)>=2&&(p)[0]=='\r'&&(p)[1]=='\n')

/* 返回首行占用的字节数，0 表示失败。 */
static size_t chttp_request_line(chttp_t *result,const char *request,size_t len){
    size_t i=0,s;
    while(i<len&&CHTTP_TOKEN_CHAR(request[i])){
        i++;
    }
    if(!i||i==len||request[i]!=' '){
        chttp_log_err("chttp_request_line: invalid method at %zu\n",i);
        return 0;
    }
    result->method=(chttp_str_t){request,i};

    s=++i;
    while(i<len&&(unsigned char)request[i]>32&&request[i]!=127){
        i++;
    }
    if(i==s||i==len||request[i]!=' '){
        chttp_log_err("chttp_request_line: invalid target at %zu\n",i);
        return 0;
    }
    result->request_target=(chttp_str_t){request+s,i-s};

    i++;
    if(len-i<10||memcmp(request+i,"HTTP/",5)!=0||
        request[i+5]<'0'||request[i+5]>'9'||request[i+6]!='.'||
        request[i+7]<'0'||request[i+7]>'9'||!CHTTP_CRLF(request+i+8,len-i-8)){
        chttp_log_err("chttp_request_line: invalid version or line ending at %zu\n",i);
        return 0;
    }
    result->http=(chttp_str_t){request+i,4};
    result->version_major=request[i+5]-'0';
    result->version_minor=request[i+7]-'0';
    return i+10;
}

static size_t chttp_status_line(chttp_t *result,const char *data,size_t len){
    if(len<15||memcmp(data,"HTTP/1.",7)!=0||data[7]<'0'||data[7]>'9'||
        data[8]!=' '||data[9]<'1'||data[9]>'5'||data[10]<'0'||data[10]>'9'||
        data[11]<'0'||data[11]>'9'||data[12]!=' '){
        chttp_log_err("chttp_status_line: invalid version or status code\n");
        return 0;
    }

    size_t i=13;
    while(i<len&&data[i]!='\r'){
        unsigned char c=data[i];
        if((c<32&&c!='\t')||c==127){
            chttp_log_err("chttp_status_line: invalid reason phrase at %zu\n",i);
            return 0;
        }
        i++;
    }
    if(!CHTTP_CRLF(data+i,len-i)){
        chttp_log_err("chttp_status_line: missing CRLF at %zu\n",i);
        return 0;
    }
    result->http=(chttp_str_t){data,4};
    result->version_major=1;
    result->version_minor=data[7]-'0';
    result->status_code=(data[9]-'0')*100+(data[10]-'0')*10+(data[11]-'0');
    result->reason_phrase=(chttp_str_t){data+13,i-13};
    return i+2;
}

static int chttp_no_body(int code){
    return code<200||code==204||code==304;
}

static int chttp_is_response(const chttp_t *in){
    return in->response>0||(!in->response&&in->status_code!=0);
}

int chttp_parse_message(chttp_t *out,const char *data,size_t len){
    int mode=out?out->response:0;
    size_t s,i=0;
    size_t capacity=out?out->header_count_real:0;
    int fixed=capacity!=0;
    chttp_t result={0};

    if(fixed){
        result.headers=out->headers;
    }
    if(!out||!data||(fixed&&!result.headers)){
        chttp_log_err("chttp_parse_message: invalid argument\n");
        goto fail;
    }

    int response=mode>0||(!mode&&len>=5&&memcmp(data,"HTTP/",5)==0);
    result.response=response?1:-1;
    i=response?chttp_status_line(&result,data,len):chttp_request_line(&result,data,len);
    if(!i){
        goto fail;
    }

    while(!CHTTP_CRLF(data+i,len-i)){
        chttp_header_t header;
        s=i;
        while(i<len&&CHTTP_TOKEN_CHAR(data[i])){
            i++;
        }
        if(i==s||i==len||data[i]!=':'){
            chttp_log_err("chttp_parse_message: invalid or incomplete header at %zu\n",i);
            goto fail;
        }
        header.name=(chttp_str_t){data+s,i-s};

        i++;
        while(i<len&&(data[i]==' '||data[i]=='\t')){
            i++;
        }
        s=i;
        while(i<len&&data[i]!='\r'){
            unsigned char c=data[i];
            if((c<32&&c!='\t')||c==127){
                chttp_log_err("chttp_parse_message: invalid header byte at %zu\n",i);
                goto fail;
            }
            i++;
        }
        if(!CHTTP_CRLF(data+i,len-i)){
            chttp_log_err("chttp_parse_message: missing header CRLF at %zu\n",i);
            goto fail;
        }
        size_t end=i;
        while(end>s&&(data[end-1]==' '||data[end-1]=='\t')){
            end--;
        }
        header.value=(chttp_str_t){data+s,end-s};
        i+=2;

        if(result.header_count==capacity){
            if(fixed){
                chttp_log_err("chttp_parse_message: header capacity %zu exceeded\n",capacity);
                goto fail;
            }
            if(capacity>(size_t)-1/sizeof(header)/2){
                chttp_log_err("chttp_parse_message: too many headers\n");
                goto fail;
            }
            capacity=capacity?capacity*2:4;
            chttp_header_t *headers=realloc(result.headers,capacity*sizeof(header));
            if(!headers){
                chttp_log_err("chttp_parse_message: header allocation failed\n");
                goto fail;
            }
            result.headers=headers;
        }
        result.headers[result.header_count++]=header;
    }

    i+=2;
    result.body=(const unsigned char *)(data+i);
    result.body_len=len-i;
    if(response&&chttp_no_body(result.status_code)){
        result.body_len=0;
    }
    result.header_count_real=capacity;
    *out=result;
    return 0;

fail:
    if(!fixed){
        free(result.headers);
    }
    if(out){
        *out=(chttp_t){.response=mode};
        if(fixed){
            out->headers=result.headers;
            out->header_count_real=capacity;
        }
    }
    return 1;
}

/* 方法和字段名用 token，目标禁止空白，字段值和原因短语允许空格和制表符。 */
typedef enum {
    CHTTP_TOKEN,
    CHTTP_TARGET,
    CHTTP_TEXT
}chttp_part_t;

static int chttp_valid_part(chttp_str_t str,chttp_part_t kind){
    if(!str.len){
        return kind==CHTTP_TEXT;
    }
    if(!str.data){
        return 0;
    }
    for(size_t i=0;i<str.len;i++){
        unsigned char c=str.data[i];
        if(kind==CHTTP_TOKEN){
            if(!CHTTP_TOKEN_CHAR(c)){
                return 0;
            }
        }else if(c==127||(c<=32&&(kind==CHTTP_TARGET||(c!=' '&&c!='\t')))){
            return 0;
        }
    }
    return 1;
}

/* 首遍校验并预留结尾 NUL，避免容量不足时写出半条消息。 */
static size_t chttp_measure(const chttp_t *in){
    if(!in||(!in->headers&&in->header_count)||(!in->body&&in->body_len)||
        (in->header_count_real&&in->header_count>in->header_count_real)||
        in->version_major<0||in->version_major>9||in->version_minor<0||in->version_minor>9){
        return 0;
    }
    int response=chttp_is_response(in);
    size_t size=response?18:15; /* 首行固定部分、头部空行和 NUL */
    if(in->body_len>(size_t)-1-size){
        return 0;
    }
    size+=in->body_len;
    if(response){
        if(in->version_major!=1||in->status_code<100||in->status_code>599||
            (chttp_no_body(in->status_code)&&in->body_len)||
            in->reason_phrase.len>(size_t)-1-size||!chttp_valid_part(in->reason_phrase,CHTTP_TEXT)){
            return 0;
        }
        size+=in->reason_phrase.len;
    }else{
        if(in->method.len>(size_t)-1-size||in->request_target.len>(size_t)-1-size-in->method.len||
            !chttp_valid_part(in->method,CHTTP_TOKEN)||!chttp_valid_part(in->request_target,CHTTP_TARGET)){
            return 0;
        }
        size+=in->method.len+in->request_target.len;
    }
    for(size_t i=0;i<in->header_count;i++){
        const chttp_header_t *h=&in->headers[i];
        if(size>(size_t)-1-4||h->name.len>(size_t)-1-size-4||
            h->value.len>(size_t)-1-size-4-h->name.len||
            !chttp_valid_part(h->name,CHTTP_TOKEN)||!chttp_valid_part(h->value,CHTTP_TEXT)){
            return 0;
        }
        size+=h->name.len+h->value.len+4;
    }
    return size;
}

static char *chttp_copy_part(char *p,chttp_str_t str){
    if(str.len){
        memcpy(p,str.data,str.len);
    }
    return p+str.len;
}

static void chttp_write_message(char *p,const chttp_t *in){
    int response=chttp_is_response(in);
    if(!response){
        p=chttp_copy_part(p,in->method);
        *p++=' ';
        p=chttp_copy_part(p,in->request_target);
        *p++=' ';
    }
    memcpy(p,"HTTP/",5);
    p+=5;
    *p++='0'+in->version_major;
    *p++='.';
    *p++='0'+in->version_minor;
    if(response){
        *p++=' ';
        *p++='0'+in->status_code/100;
        *p++='0'+in->status_code/10%10;
        *p++='0'+in->status_code%10;
        *p++=' ';
        p=chttp_copy_part(p,in->reason_phrase);
    }
    *p++='\r';
    *p++='\n';
    for(size_t i=0;i<in->header_count;i++){
        p=chttp_copy_part(p,in->headers[i].name);
        *p++=':';
        *p++=' ';
        p=chttp_copy_part(p,in->headers[i].value);
        *p++='\r';
        *p++='\n';
    }
    *p++='\r';
    *p++='\n';
    if(in->body_len){
        memcpy(p,in->body,in->body_len);
    }
    p[in->body_len]='\0';
}

int chttp_generate_message(chttp_str_t *buf,chttp_t *in){
    size_t need=chttp_measure(in);
    if(!buf||!need||(buf->data&&buf->len<need)){
        chttp_log_err("chttp_generate_message: invalid message or insufficient buffer\n");
        return 1;
    }
    if(buf->data){
        /* 解析切片保留 const，只有调用者提供的输出区可写。 */
        chttp_write_message((char *)buf->data,in);
    }
    buf->len=need-1;
    return 0;
}

chttp_str_t chttp_create_message(chttp_t *in){
    size_t need=chttp_measure(in);
    if(!need){
        chttp_log_err("chttp_create_message: invalid message or size overflow\n");
        return (chttp_str_t){NULL,0};
    }
    char *buf=malloc(need);
    if(!buf){
        chttp_log_err("chttp_create_message: allocation failed\n");
        return (chttp_str_t){NULL,0};
    }
    chttp_write_message(buf,in);
    return (chttp_str_t){buf,need-1};
}

#undef CHTTP_CRLF
#undef CHTTP_TOKEN_CHAR
#undef chttp_log_err
#endif

#endif
