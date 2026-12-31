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

    int status_code;
    chttp_str_t reason_phrase;
}chttp_t;

/* len 按字节计，不要求 NUL 结尾。成功返回 0，切片借用 request，
 * body 为头部空行后的全部字节，不做消息定界。零初始化 out 可自动
 * 分配 headers，成功后回填容量，由调用者 free。传入非零容量时须提供
 * 对应数组，解析器不会扩容或释放它。容量不足或其他错误返回 1，
 * 清空解析结果并保留预分配数组和容量，数组内容可能已部分改写。 */
int chttp_parse_request(chttp_t *out,const char *request,size_t len);
/* 解析单条 HTTP/1.x 响应，内存管理和返回值同请求解析。
 * status_code 为三位状态码，reason_phrase 可为空。1xx、204、304
 * 不计正文。HEAD 响应的 len 应止于头部空行。 */
int chttp_parse_response(chttp_t *out,const char *response,size_t len);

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
        chttp_log_err("chttp_parse_request: invalid method at %zu\n",i);
        return 0;
    }
    result->method=(chttp_str_t){request,i};

    s=++i;
    while(i<len&&(unsigned char)request[i]>32&&request[i]!=127){
        i++;
    }
    if(i==s||i==len||request[i]!=' '){
        chttp_log_err("chttp_parse_request: invalid target at %zu\n",i);
        return 0;
    }
    result->request_target=(chttp_str_t){request+s,i-s};

    i++;
    if(len-i<10||memcmp(request+i,"HTTP/",5)!=0||
        request[i+5]<'0'||request[i+5]>'9'||request[i+6]!='.'||
        request[i+7]<'0'||request[i+7]>'9'||!CHTTP_CRLF(request+i+8,len-i-8)){
        chttp_log_err("chttp_parse_request: invalid version or line ending at %zu\n",i);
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

static int chttp_parse_message(chttp_t *out,const char *data,size_t len,int response){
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
    if(response&&(result.status_code<200||result.status_code==204||result.status_code==304)){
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
        *out=(chttp_t){0};
        if(fixed){
            out->headers=result.headers;
            out->header_count_real=capacity;
        }
    }
    return 1;
}

int chttp_parse_request(chttp_t *out,const char *request,size_t len){
    return chttp_parse_message(out,request,len,0);
}

int chttp_parse_response(chttp_t *out,const char *response,size_t len){
    return chttp_parse_message(out,response,len,1);
}

#undef CHTTP_CRLF
#undef CHTTP_TOKEN_CHAR
#undef chttp_log_err
#endif

#endif
