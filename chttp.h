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
    size_t length;
    unsigned char type,flags;
    unsigned long stream_id,promised_stream_id;
    const unsigned char *payload;
    chttp_str_t header_block;
    const unsigned char *body;
    size_t body_len;
}chttp_frame_t;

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

/* 解析恰好一帧，payload 保留原始载荷，body 和 header_block 已去掉
 * 填充和可选前缀。所有切片借用输入，成功返回 0，失败返回 1 且不修改 out。 */
int chttp_parse_frame_raw(chttp_frame_t *out,const void *data,size_t len);

/* 将已解析的 DATA 或可独立解码的完整 HEADERS、PUSH_PROMISE 转为
 * HTTP/2 消息。DATA 借用输入，头字段和伪首部共用一块内存，用完 free(out->headers)。
 * 不拼接流，不继承前帧的动态表。成功覆盖 out，失败返回 1 且不修改 out。 */
int chttp_frame_to_message(chttp_t *out,const chttp_frame_t *frame);

/* 依次调用上述两个接口。复用 out 前由调用者释放旧的动态 headers。 */
int chttp_parse_frame(chttp_t *out,const void *data,size_t len);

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

/* 回调可并发执行。返回 0 并提供借用的正文，非零返回 500。
 * 正文须在发送完成前有效，可引用本次目标或静态数据。
 * 保持延迟取消模式，在取消点前用 pthread_cleanup_push 登记自有资源。 */
typedef int(*chttp_server_handler_func)(chttp_str_t *out,chttp_str_t request_target);
typedef struct {
    chttp_str_t request_target;
    chttp_server_handler_func handler;
}chttp_server_rule_t;

/* 单张 DER 编码的 P-256 证书和对应的 32 字节大端私钥。 */
typedef struct {
    chttp_str_t certificate;
    unsigned char private_key[32];
    const char *server_name; /* SNI 精确匹配，NULL 为默认项 */
    const struct pas_tls13_suite_t *suite; /* NULL 使用 AES-128-GCM/SHA-256 */
}chttp_tls_config_t;

typedef struct {
    const char **host;
    size_t host_cnt;
    chttp_server_rule_t *rules;
    size_t rule_cnt;
    const char *root;
    const chttp_tls_config_t *tls; /* NULL 为明文，否则要求 number.h → passwd.h → chttp.h */
    size_t tls_cnt; /* tls 指向数组；兼容旧写法，非空指针且计数为 0 表示单项 */
}chttp_server_t;

/* POSIX.1-2008、-pthread。启动成功返回 0，失败返回 1。address 为 NULL 时
 * 监听通配地址。配置在运行期间须保持有效且只读。host_cnt 为 0 不限制
 * 主机名。按顺序匹配路径或含查询串的目标，未命中时从 root 查找文件。
 * GET/HEAD 共用回调，传入路径和查询串。HTTP/1.1 单次请求；HTTP/2
 * 支持明文连接前言或 TLS ALPN h2，同一连接顺序处理请求。 */
int chttp_server_start(const chttp_server_t *server,const char *address,unsigned short port);
/* 阻塞版本，其他线程成功停止服务后返回 0，启动失败返回 1。 */
int chttp_server_run(const chttp_server_t *server,const char *address,unsigned short port);
/* 使用启动时的配置地址取消并回收工作线程，完成返回 0。
 * 未运行、正在停止或从自身工作线程调用返回 1。不能在信号处理函数中调用。 */
int chttp_server_stop(const chttp_server_t *server);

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

static unsigned long chttp_u32(const unsigned char *p){
    return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|(p[2]*256u+p[3]);
}

/* 保留原始载荷，另给出已去掉填充和可选前缀的头块或数据。 */
static int chttp_frame_payload(chttp_frame_t *f){
    const unsigned char *p=f->payload;
    size_t n=f->length;
    if((f->flags&8)&&(f->type==0||f->type==1||f->type==5)){
        if(!n||p[0]>=n){
            return 1;
        }
        n-=1u+*p++;
    }
    switch(f->type){
    case 0:
        f->body=p;
        f->body_len=n;
        return !f->stream_id;
    case 2:
        return !f->stream_id||n!=5||(chttp_u32(p)&0x7fffffffUL)==f->stream_id;
    case 3:
        return !f->stream_id||n!=4;
    case 4:
        if(f->stream_id||n%6||((f->flags&1)&&n)){
            return 1;
        }
        for(size_t i=0;i<n;i+=6){
            unsigned id=p[i]*256u+p[i+1];
            unsigned long v=chttp_u32(p+i+2);
            if((id==2&&v>1)||(id==4&&v>0x7fffffffUL)||(id==5&&(v<16384||v>16777215))){
                return 1;
            }
        }
        return 0;
    case 6:
        return f->stream_id||n!=8;
    case 7:
        return f->stream_id||n<8;
    case 8:
        return n!=4||!(chttp_u32(p)&0x7fffffffUL);
    case 1:
        if(f->flags&32){
            if(n<5||(chttp_u32(p)&0x7fffffffUL)==f->stream_id){
                return 1;
            }
            p+=5;
            n-=5;
        }
        break;
    case 5:
        if(n<4||!(chttp_u32(p)&0x7fffffffUL)){
            return 1;
        }
        f->promised_stream_id=chttp_u32(p)&0x7fffffffUL;
        p+=4;
        n-=4;
        break;
    case 9:
        break;
    default:
        return 0;
    }
    f->header_block=(chttp_str_t){(const char *)p,n};
    return !f->stream_id;
}

int chttp_parse_frame_raw(chttp_frame_t *out,const void *data,size_t len){
    const unsigned char *p=data;
    if(!out||!p||len<9){
        chttp_log_err("chttp_parse_frame_raw: missing frame header\n");
        return 1;
    }
    chttp_frame_t frame={0};
    frame.length=(size_t)p[0]*65536+p[1]*256u+p[2];
    frame.type=p[3];
    frame.flags=p[4];
    frame.stream_id=chttp_u32(p+5)&0x7fffffffUL;
    frame.payload=p+9;
    if(frame.length!=len-9||chttp_frame_payload(&frame)){
        chttp_log_err("chttp_parse_frame_raw: invalid frame size, stream or payload\n");
        return 1;
    }
    *out=frame;
    return 0;
}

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

#define CHTTP_HEADER_LIMIT 16384

typedef struct {
    const unsigned char *block;
    unsigned char table[4096];
    char text[CHTTP_HEADER_LIMIT];
    chttp_header_t fields[256];
    size_t pos,end,used,count,table_len,limit;
}chttp_hp_t;

/* HTTP 字段名只需比较 ASCII，独立帧解析也能在纯 C99 下使用。 */
static int chttp_ascii_equal(const char *a,const char *b,size_t n){
    for(size_t i=0;i<n;i++){
        unsigned char x=a[i],y=b[i];
        if(x>='A'&&x<='Z'){
            x+='a'-'A';
        }
        if(y>='A'&&y<='Z'){
            y+='a'-'A';
        }
        if(x!=y){
            return 0;
        }
    }
    return 1;
}

static int chttp_equal_ci(chttp_str_t s,const char *name){
    return s.len==strlen(name)&&chttp_ascii_equal(s.data,name,s.len);
}

/* 纯 C99 解析器不依赖 socket 和 pthread。 */
#if defined(_POSIX_C_SOURCE)&&_POSIX_C_SOURCE>=200809L
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <pthread.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

/* 每连接只处理一个活动流；HPACK 动态表和连接窗口跨请求保留。 */
typedef struct {
    unsigned char input[16384],frame[16393],block[CHTTP_HEADER_LIMIT];
    chttp_hp_t hp;
    size_t begin,available,remaining;
    unsigned long stream;
    long long window,initial,credit;
    int head,failed,reset,encrypted;
}chttp_h2_t;

typedef struct {
    int fd;
    int file;
    chttp_h2_t *h2;
    chttp_header_t *headers;
#ifdef PASSWD_HAS_P256
    struct chttp_tls_t *tls;
#endif
}chttp_connection_t;

typedef struct chttp_listener_t {
    struct chttp_listener_t *next;
    pthread_t workers[4];
    size_t count;
    int stopping;
    int *done;
    const chttp_server_t *server;
    int listener;
    int root;
}chttp_listener_t;

static int chttp_send_raw(int fd,const char *data,size_t len){
    while(len){
        ssize_t n=send(fd,data,len>65536?65536:len,0);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            chttp_log_err("chttp_send_raw: send failed\n");
            return 1;
        }
        data+=n;
        len-=(size_t)n;
    }
    return 0;
}

#ifdef PASSWD_HAS_P256
/* TLS 1.3。转录仅包含握手消息，不包含记录头和兼容 CCS。 */
typedef struct chttp_tls_t {
    unsigned char transcript[49152],record[16645],plain[16384];
    size_t used;
    unsigned char sid[32],random[32],peer[65],shared[32],priv[32];
    size_t sid_len;
    int version,group,signature,share,alpn,retry,failed;
    const chttp_server_t *config;
    const chttp_tls_config_t *identity;
    const pas_tls13_suite_t *suite;
    char sni[254];
    unsigned char secret[48],client[48],server[48],finished[48];
    pas_tls13_keys_t rx,tx;
}chttp_tls_t;

static void chttp_tls_wipe(chttp_tls_t *tls){
    volatile unsigned char *p=(volatile unsigned char *)tls;
    for(size_t i=0;i<sizeof(*tls);i++){
        p[i]=0;
    }
    free(tls);
}

static unsigned chttp_u16(const unsigned char *p){
    return p[0]*256u+p[1];
}

/* 只定位叶证书的 SubjectPublicKeyInfo；证书链与主机名由客户端验证。 */
static int chttp_der_take(chttp_str_t *src,unsigned tag,chttp_str_t *out){
    const unsigned char *p=(const unsigned char *)src->data;
    if(src->len<2||p[0]!=tag){
        return 1;
    }
    size_t size=p[1],offset=2;
    if(size>=128){
        size_t count=size-128;
        if(!count||count>2||src->len<2+count||!p[2]){
            return 1;
        }
        size=count==1?p[2]:chttp_u16(p+2);
        if(size<128){
            return 1;
        }
        offset+=count;
    }
    if(size>src->len-offset){
        return 1;
    }
    if(out){
        *out=(chttp_str_t){src->data+offset,size};
    }
    src->data+=offset+size;
    src->len-=offset+size;
    return 0;
}

static int chttp_tls_identity(const chttp_tls_config_t *cfg){
    static const unsigned char algorithm[]={
        0x06,7,0x2a,0x86,0x48,0xce,0x3d,2,1,
        0x06,8,0x2a,0x86,0x48,0xce,0x3d,3,1,7
    };
    chttp_str_t data=cfg->certificate,cert,tbs,key,alg,bits;
    if(!data.data||data.len>16384||chttp_der_take(&data,48,&cert)||data.len||
        chttp_der_take(&cert,48,&tbs)||chttp_der_take(&cert,48,NULL)||
        chttp_der_take(&cert,3,NULL)||cert.len){
        return 1;
    }
    if(tbs.len&&(unsigned char)tbs.data[0]==0xa0&&chttp_der_take(&tbs,0xa0,NULL)){
        return 1;
    }
    if(chttp_der_take(&tbs,2,NULL)){
        return 1;
    }
    /* 跳过签名算法、签发者、有效期和主体。 */
    for(int i=0;i<4;i++){
        if(chttp_der_take(&tbs,48,NULL)){
            return 1;
        }
    }
    unsigned char pub[65];
    return chttp_der_take(&tbs,48,&key)||chttp_der_take(&key,48,&alg)||
        alg.len!=sizeof(algorithm)||memcmp(alg.data,algorithm,alg.len)||
        chttp_der_take(&key,3,&bits)||key.len||bits.len!=66||bits.data[0]||
        !pas_p256_public(cfg->private_key,pub)||memcmp(pub,bits.data+1,65);
}

static void chttp_put16(unsigned char *p,size_t n){
    p[0]=(unsigned char)(n>>8);
    p[1]=(unsigned char)n;
}

static void chttp_put24(unsigned char *p,size_t n){
    p[0]=(unsigned char)(n>>16);
    chttp_put16(p+1,n);
}

static int chttp_read_exact(int fd,unsigned char *p,size_t n){
    while(n){
        ssize_t got=recv(fd,p,n,0);
        if(got<0&&errno==EINTR){
            continue;
        }
        if(got<=0){
            return 1;
        }
        p+=got;
        n-=(size_t)got;
    }
    return 0;
}

static int chttp_tls_read(int fd,chttp_tls_t *tls,int type,size_t *len){
    unsigned char *p=tls->record;
    for(unsigned skipped=0;skipped<8;skipped++){
        if(chttp_read_exact(fd,p,5)){
            return 1;
        }
        size_t n=chttp_u16(p+3);
        if(n>sizeof(tls->record)-5||chttp_read_exact(fd,p+5,n)){
            return 1;
        }
        if(p[0]==20&&n==1&&p[5]==1&&(type==1||type==22)&&tls->used){
            continue;
        }
        if(type==1&&p[0]==22&&n&&n<=16384){
            memcpy(tls->plain,p+5,n);
            *len=n;
            return 0;
        }
        if(type==1){
            return 1;
        }
        unsigned char inner;
        unsigned char *data=pas_tls13_decode(&tls->rx,&inner,p,n+5,len);
        if(!data){
            return 1;
        }
        memcpy(tls->plain,data,*len);
        free(data);
        if(inner!=type){
            return 1;
        }
        if(*len){
            return 0;
        }
    }
    return 1;
}

static int chttp_tls_send(int fd,chttp_tls_t *tls,int type,const void *data,size_t len){
    const unsigned char *p=data;
    while(len){
        size_t n=len>16384?16384:len;
        size_t size;
        unsigned char *record=pas_tls13_encode(&tls->tx,(unsigned char)type,p,n,&size);
        if(!record){
            return 1;
        }
        /* send 是取消点，进入前释放临时分配。 */
        memcpy(tls->record,record,size);
        free(record);
        if(chttp_send_raw(fd,(const char *)tls->record,size)){
            return 1;
        }
        p+=n;
        len-=n;
    }
    return 0;
}

static int chttp_tls_has(const unsigned char *p,size_t n,unsigned value){
    if(n%2){
        return 0;
    }
    for(size_t i=0;i<n;i+=2){
        if(chttp_u16(p+i)==value){
            return 1;
        }
    }
    return 0;
}

/* 仅接受不带尾点和端口的 ASCII DNS 名，国际域名由调用方转换为 A-label。 */
static int chttp_tls_name_valid(const char *name,size_t n){
    if(!n||n>253){
        return 0;
    }
    size_t label=0;
    for(size_t i=0;i<n;i++){
        unsigned char c=name[i];
        if(c=='.'){
            if(!label||name[i-1]=='-'){
                return 0;
            }
            label=0;
            continue;
        }
        if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||(c=='-'&&label))){
            return 0;
        }
        if(++label>63){
            return 0;
        }
    }
    return label&&name[n-1]!='-';
}

static int chttp_tls_validate(const chttp_server_t *server){
    size_t count=server->tls_cnt?server->tls_cnt:1;
    for(size_t i=0;i<count;i++){
        const chttp_tls_config_t *cfg=&server->tls[i];
        const char *name=cfg->server_name;
        if((name&&!chttp_tls_name_valid(name,strlen(name)))||
            (cfg->suite&&cfg->suite!=&pas_tls13_aes128_gcm_sha256&&cfg->suite!=&pas_tls13_aes256_gcm_sha384)||
            chttp_tls_identity(cfg)){
            return 1;
        }
        for(size_t j=0;j<i;j++){
            const char *prior=server->tls[j].server_name;
            if((!prior&&!name)||(prior&&name&&!strcasecmp(prior,name))){
                return 1;
            }
        }
    }
    return 0;
}

static int chttp_tls_select(chttp_tls_t *tls,const unsigned char *suites,size_t len){
    const chttp_tls_config_t *cfg=NULL;
    const chttp_server_t *server=tls->config;
    size_t count=server->tls_cnt?server->tls_cnt:1;
    for(size_t i=0;i<count;i++){
        const chttp_tls_config_t *entry=&server->tls[i];
        if(!entry->server_name){
            cfg=entry;
        }else if(!strcasecmp(entry->server_name,tls->sni)){
            cfg=entry;
            break;
        }
    }
    if(!cfg||(tls->retry&&cfg!=tls->identity)){
        return 1;
    }
    tls->identity=cfg;
    tls->suite=cfg->suite?cfg->suite:&pas_tls13_aes128_gcm_sha256;
    return !chttp_tls_has(suites,len,tls->suite->id);
}

static int chttp_tls_extension(chttp_tls_t *tls,unsigned id,const unsigned char *p,size_t n){
    if(id==43){
        tls->version=n>=3&&p[0]==n-1&&chttp_tls_has(p+1,n-1,0x0304);
        return !tls->version;
    }
    if(id==42){
        return 1;
    }
    if(id!=0&&id!=10&&id!=13&&id!=51&&id!=16){
        return 0;
    }
    if(n<2||chttp_u16(p)!=n-2){
        return 1;
    }
    p+=2;
    n-=2;
    if(id==0){
        if(n<4||p[0]!=0||chttp_u16(p+1)!=n-3||!chttp_tls_name_valid((const char *)p+3,n-3)){
            return 1;
        }
        if(tls->retry&&(strlen(tls->sni)!=n-3||memcmp(tls->sni,p+3,n-3))){
            return 1;
        }
        memcpy(tls->sni,p+3,n-3);
        tls->sni[n-3]=0;
        return 0;
    }
    if(id==10||id==13){
        int ok=chttp_tls_has(p,n,id==10?23:0x0403);
        if(id==10){
            tls->group=ok;
        }else{
            tls->signature=ok;
        }
        return !ok;
    }
    if(id==16){
        while(n){
            size_t size=*p++;
            if(!size||size>=n){
                return 1;
            }
            if(size==2&&!memcmp(p,"h2",2)){
                tls->alpn=2;
            }else if(!tls->alpn&&size==8&&!memcmp(p,"http/1.1",8)){
                tls->alpn=1;
            }
            p+=size;
            n-=size+1;
        }
        return !tls->alpn;
    }
    while(n>=4){
        size_t size=chttp_u16(p+2);
        if(!size||size>n-4){
            return 1;
        }
        if(chttp_u16(p)==23){
            if(tls->share||size!=65||p[4]!=4){
                return 1;
            }
            memcpy(tls->peer,p+4,65);
            tls->share=1;
        }
        p+=size+4;
        n-=size+4;
    }
    return n!=0;
}

static int chttp_tls_client_hello(chttp_tls_t *tls,const unsigned char *p,size_t n){
    if(n<41||chttp_u16(p)!=0x0303||p[34]>32||p[34]>n-41){
        return 1;
    }
    if(tls->retry&&(tls->sid_len!=p[34]||memcmp(tls->sid,p+35,p[34])||memcmp(tls->random,p+2,32))){
        return 1;
    }
    memcpy(tls->random,p+2,32);
    tls->sid_len=p[34];
    memcpy(tls->sid,p+35,tls->sid_len);
    p+=35+tls->sid_len;
    n-=35+tls->sid_len;
    size_t size=chttp_u16(p);
    const unsigned char *suites=p+2;
    size_t suites_len=size;
    if(size>n-6||!size||size%2){
        return 1;
    }
    p+=size+2;
    n-=size+2;
    if(p[0]!=1||p[1]!=0||chttp_u16(p+2)!=n-4){
        return 1;
    }
    p+=4;
    n-=4;
    unsigned char seen[8192]={0};
    tls->version=tls->group=tls->signature=tls->share=tls->alpn=0;
    while(n>=4){
        unsigned id=chttp_u16(p);
        size=chttp_u16(p+2);
        unsigned mask=1u<<(id%8);
        if(size>n-4||(seen[id/8]&mask)||chttp_tls_extension(tls,id,p+4,size)){
            return 1;
        }
        seen[id/8]|=mask;
        p+=4+size;
        n-=4+size;
    }
    return n||!tls->version||!tls->group||!tls->signature||!(seen[51/8]&(1u<<(51%8)))||
        (tls->sni[0]&&!(seen[0]&1))||chttp_tls_select(tls,suites,suites_len);
}

static int chttp_tls_hello(int fd,chttp_tls_t *tls){
    unsigned char *p=tls->transcript+tls->used;
    size_t total=0;
    do{
        size_t n;
        if(chttp_tls_read(fd,tls,1,&n)||n>16384-total){
            return 1;
        }
        memcpy(p+total,tls->plain,n);
        total+=n;
    }while(total<4||total<4+(chttp_u32(p)&0xffffffUL));
    if(p[0]!=1||total!=4+(chttp_u32(p)&0xffffffUL)||chttp_tls_client_hello(tls,p+4,total-4)){
        return 1;
    }
    tls->used+=total;
    return 0;
}

static int chttp_tls_server_hello(chttp_tls_t *tls){
    static const unsigned char retry_random[32]={
        0xcf,0x21,0xad,0x74,0xe5,0x9a,0x61,0x11,0xbe,0x1d,0x8c,0x02,0x1e,0x65,0xb8,0x91,
        0xc2,0xa2,0x11,0x16,0x7a,0xbb,0x8c,0x5e,0x07,0x9e,0x09,0xe2,0xc8,0xa8,0x33,0x9c
    };
    unsigned char *p=tls->record+5;
    p[0]=2;
    chttp_put16(p+4,0x0303);
    if(!tls->share){
        if(tls->retry||!tls->suite->hash(tls->transcript,tls->used,tls->finished)){
            return 1;
        }
        /* 重试时以合成的 message_hash 替换第一条 ClientHello。 */
        tls->retry=1;
        tls->transcript[0]=254;
        chttp_put24(tls->transcript+1,tls->suite->hash_len);
        memcpy(tls->transcript+4,tls->finished,tls->suite->hash_len);
        tls->used=4+tls->suite->hash_len;
        memcpy(p+6,retry_random,32);
    }else if(!pas_random_secure(p+6,32)){
        return 1;
    }
    p[38]=(unsigned char)tls->sid_len;
    memcpy(p+39,tls->sid,tls->sid_len);
    unsigned char *q=p+39+tls->sid_len;
    chttp_put16(q,tls->suite->id);
    q[2]=0;
    size_t ext=tls->share?79:12;
    chttp_put16(q+3,ext);
    chttp_put16(q+5,43);
    chttp_put16(q+7,2);
    chttp_put16(q+9,0x0304);
    chttp_put16(q+11,51);
    chttp_put16(q+13,ext-10);
    chttp_put16(q+15,23);
    if(tls->share){
        chttp_put16(q+17,65);
        if(!pas_p256_keygen(tls->priv,q+19)||!pas_p256_ecdh(tls->priv,tls->peer,tls->shared)){
            return 1;
        }
    }
    size_t n=44+tls->sid_len+ext;
    chttp_put24(p+1,n-4);
    memcpy(tls->transcript+tls->used,p,n);
    tls->used+=n;
    memcpy(tls->record,"\x16\x03\x03",3);
    chttp_put16(tls->record+3,n);
    return 0;
}

static int chttp_tls_schedule(chttp_tls_t *tls,int app){
    static const unsigned char zero[48]={0};
    unsigned char derived[48];
    const pas_tls13_suite_t *suite=tls->suite;
    size_t n=suite->hash_len;
    if(!app&&!suite->hmac(zero,n,zero,n,tls->secret)){
        return 1;
    }
    /* P-256 的共享秘密始终为 32 字节，HKDF 的零值按套件摘要长度填充。 */
    return !pas_tls13_derive_secret_ex(suite,tls->secret,"derived","",0,derived)||
        !suite->hmac(derived,n,app?zero:tls->shared,app?n:sizeof(tls->shared),tls->secret)||
        !pas_tls13_derive_secret_ex(suite,tls->secret,app?"c ap traffic":"c hs traffic",tls->transcript,tls->used,tls->client)||
        !pas_tls13_derive_secret_ex(suite,tls->secret,app?"s ap traffic":"s hs traffic",tls->transcript,tls->used,tls->server)||
        !pas_tls13_keys_ex(&tls->tx,suite,tls->server)||!pas_tls13_keys_ex(&tls->rx,suite,tls->client);
}

static int chttp_tls_finished(chttp_tls_t *tls,const unsigned char *secret,unsigned char *out){
    unsigned char digest[48],key[48];
    const pas_tls13_suite_t *suite=tls->suite;
    size_t n=suite->hash_len;
    return !suite->hash(tls->transcript,tls->used,digest)||
        !pas_tls13_expand_label_ex(suite,secret,"finished",NULL,0,key,n)||
        !suite->hmac(key,n,digest,n,out);
}

static int chttp_tls_certificate(chttp_tls_t *tls,const chttp_tls_config_t *cfg){
    unsigned char *p=tls->transcript+tls->used;
    size_t n=cfg->certificate.len;
    if(n+170>sizeof(tls->transcript)-tls->used){
        return 1;
    }
    /* ALPN 优先 h2，只回复客户端实际声明的协议。 */
    size_t protocol=tls->alpn==2?2:8;
    size_t ext=tls->alpn?13+protocol:6;
    if(cfg->server_name){
        memset(p+ext,0,4);
        ext+=4;
    }
    p[0]=8;
    chttp_put24(p+1,ext-4);
    chttp_put16(p+4,ext-6);
    if(tls->alpn){
        chttp_put16(p+6,16);
        chttp_put16(p+8,protocol+3);
        chttp_put16(p+10,protocol+1);
        p[12]=(unsigned char)protocol;
        memcpy(p+13,tls->alpn==2?"h2":"http/1.1",protocol);
    }
    p+=ext;
    p[0]=11;
    chttp_put24(p+1,n+9);
    p[4]=0;
    chttp_put24(p+5,n+5);
    chttp_put24(p+8,n);
    memcpy(p+11,cfg->certificate.data,n);
    chttp_put16(p+11+n,0);
    tls->used+=ext+n+13;
    p+=n+13;
    unsigned char input[146];
    memset(input,32,64);
    memcpy(input+64,"TLS 1.3, server CertificateVerify",34);
    size_t size;
    size_t hash=tls->suite->hash_len;
    if(!tls->suite->hash(tls->transcript,tls->used,input+98)||
        !pas_ecdsa_sha256_sign(cfg->private_key,input,98+hash,p+8,&size)){
        return 1;
    }
    p[0]=15;
    chttp_put24(p+1,size+4);
    chttp_put16(p+4,0x0403);
    chttp_put16(p+6,size);
    tls->used+=8+size;
    p+=8+size;
    if(chttp_tls_finished(tls,tls->server,p+4)){
        return 1;
    }
    p[0]=20;
    chttp_put24(p+1,hash);
    tls->used+=4+hash;
    return chttp_tls_finished(tls,tls->client,tls->finished);
}

static int chttp_tls_handshake(int fd,chttp_tls_t *tls,const chttp_server_t *server){
    tls->config=server;
    do{
        if(chttp_tls_hello(fd,tls)){
            return 1;
        }
        /* 密钥生成可能打开系统随机源，避免在库内部取消时遗留资源。 */
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
        int error=chttp_tls_server_hello(tls);
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
        if(error||chttp_send_raw(fd,(const char *)tls->record,5+chttp_u16(tls->record+3))){
            return 1;
        }
    }while(!tls->share);
    size_t start=tls->used;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
    int error=chttp_tls_schedule(tls,0)||chttp_tls_certificate(tls,tls->identity);
    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
    if(error||chttp_tls_send(fd,tls,22,tls->transcript+start,tls->used-start)){
        return 1;
    }
    unsigned char verify[52];
    size_t hash=tls->suite->hash_len;
    size_t used=0;
    while(used<4+hash){
        size_t n;
        if(chttp_tls_read(fd,tls,22,&n)||n>4+hash-used){
            return 1;
        }
        memcpy(verify+used,tls->plain,n);
        used+=n;
    }
    unsigned diff=0;
    for(size_t i=0;i<hash;i++){
        diff|=tls->finished[i]^verify[i+4];
    }
    if(chttp_u32(verify)!=0x14000000UL+hash||diff||chttp_tls_schedule(tls,1)){
        return 1;
    }
    return 0;
}
#endif

static int chttp_send_all(chttp_connection_t *conn,const char *data,size_t len){
#ifdef PASSWD_HAS_P256
    if(conn->tls){
        if(conn->tls->failed||chttp_tls_send(conn->fd,conn->tls,23,data,len)){
            conn->tls->failed=1;
            chttp_log_err("chttp_send_all: TLS transfer failed\n");
            return 1;
        }
        return 0;
    }
#endif
    return chttp_send_raw(conn->fd,data,len);
}

static ssize_t chttp_recv(chttp_connection_t *conn,char *buf,size_t capacity){
#ifdef PASSWD_HAS_P256
    if(conn->tls){
        size_t size;
        if(chttp_tls_read(conn->fd,conn->tls,23,&size)){
            conn->tls->failed=1;
            return 0;
        }
        if(size>capacity){
            size=capacity;
        }
        memcpy(buf,conn->tls->plain,size);
        return (ssize_t)size;
    }
#endif
    return recv(conn->fd,buf,capacity,0);
}

static void chttp_h2_put32(unsigned char *p,unsigned long value){
    p[0]=(unsigned char)(value>>24);
    p[1]=(unsigned char)(value>>16);
    p[2]=(unsigned char)(value>>8);
    p[3]=(unsigned char)value;
}

static int chttp_h2_send(chttp_connection_t *conn,unsigned char type,unsigned char flags,
    unsigned long stream,const void *data,size_t len){
    unsigned char header[9]={0,(unsigned char)(len>>8),(unsigned char)len,type,flags};
    chttp_h2_put32(header+5,stream);
    if(chttp_send_all(conn,(const char *)header,9)||(len&&chttp_send_all(conn,data,len))){
        conn->h2->failed=1;
        return 1;
    }
    return 0;
}

static int chttp_h2_error(chttp_connection_t *conn,unsigned code){
    unsigned char payload[8];
    chttp_h2_put32(payload,conn->h2->stream);
    chttp_h2_put32(payload+4,code);
    chttp_h2_send(conn,7,0,0,payload,8);
    conn->h2->failed=1;
    chttp_log_err("chttp_h2_error: GOAWAY %u\n",code);
    return 1;
}

/* TLS 记录、TCP 分段和帧的边界彼此独立。 */
static int chttp_h2_read(chttp_connection_t *conn,unsigned char *out,size_t n){
    chttp_h2_t *h=conn->h2;
    while(n){
        if(!h->available){
            ssize_t got=chttp_recv(conn,(char *)h->input,sizeof(h->input));
            if(got<0&&errno==EINTR){
                continue;
            }
            if(got<=0){
                h->failed=1;
                return 1;
            }
            h->begin=0;
            h->available=(size_t)got;
        }
        size_t take=n<h->available?n:h->available;
        memcpy(out,h->input+h->begin,take);
        h->begin+=take;
        h->available-=take;
        out+=take;
        n-=take;
    }
    return 0;
}

static int chttp_h2_next(chttp_connection_t *conn,chttp_frame_t *frame){
    unsigned char *p=conn->h2->frame;
    if(chttp_h2_read(conn,p,9)){
        return 1;
    }
    size_t n=chttp_u32(p)>>8;
    if(n>16384){
        return chttp_h2_error(conn,6);
    }
    if(chttp_h2_read(conn,p+9,n)){
        return 1;
    }
    if(chttp_parse_frame_raw(frame,p,n+9)){
        return chttp_h2_error(conn,1);
    }
    return 0;
}

static int chttp_h2_control(chttp_connection_t *conn,const chttp_frame_t *f){
    chttp_h2_t *h=conn->h2;
    const unsigned char *p=f->payload;
    switch(f->type){
    case 4:
        if(f->flags&1){
            return 0;
        }
        for(size_t i=0;i<f->length;i+=6){
            if(p[i]||p[i+1]!=4){
                continue;
            }
            long long value=chttp_u32(p+i+2);
            h->credit+=value-h->initial;
            h->initial=value;
            if(h->credit>2147483647){
                return chttp_h2_error(conn,3);
            }
        }
        return chttp_h2_send(conn,4,1,0,NULL,0);
    case 6:
        return (f->flags&1)?0:chttp_h2_send(conn,6,1,0,p,8);
    case 7:
        h->failed=1;
        return 1;
    case 8:
        if(f->stream_id>h->stream){
            return chttp_h2_error(conn,1);
        }
        if(f->stream_id&&f->stream_id!=h->stream){
            return 0;
        }
        long long *window=f->stream_id?&h->credit:&h->window;
        *window+=chttp_u32(p)&0x7fffffffUL;
        return *window>2147483647?chttp_h2_error(conn,3):0;
    case 3:
        if(f->stream_id>h->stream){
            return chttp_h2_error(conn,1);
        }
        if(f->stream_id==h->stream){
            h->reset=1;
        }
        return 0;
    case 0:
    case 1:
    case 5:
    case 9:
        return chttp_h2_error(conn,1);
    default:
        return 0;
    }
}

/* 只使用静态名称索引，不向客户端动态表添加响应字段。 */
static size_t chttp_h2_field(unsigned char *p,unsigned index,const char *value){
    size_t len=strlen(value),i=0;
    p[i++]=(unsigned char)(index<15?index:15);
    if(index>=15){
        p[i++]=(unsigned char)(index-15);
    }
    p[i++]=(unsigned char)len;
    memcpy(p+i,value,len);
    return i+len;
}

static int chttp_h2_headers(chttp_connection_t *conn,int code,size_t len,const char *type){
    chttp_h2_t *h=conn->h2;
    unsigned char block[128];
    char value[32];
    snprintf(value,sizeof(value),"%d",code);
    size_t n=chttp_h2_field(block,8,value);
    snprintf(value,sizeof(value),"%zu",len);
    n+=chttp_h2_field(block+n,28,value);
    n+=chttp_h2_field(block+n,31,type);
    if(code==405){
        n+=chttp_h2_field(block+n,22,"GET, HEAD");
    }
    h->remaining=h->head?0:len;
    return chttp_h2_send(conn,1,h->remaining?4:5,h->stream,block,n);
}

static int chttp_send_body(chttp_connection_t *conn,const char *data,size_t len){
    chttp_h2_t *h=conn->h2;
    if(!h){
        return chttp_send_all(conn,data,len);
    }
    while(len){
        while(h->window<=0||h->credit<=0){
            chttp_frame_t frame;
            if(chttp_h2_next(conn,&frame)||chttp_h2_control(conn,&frame)||h->reset){
                return 1;
            }
        }
        size_t n=len>16384?16384:len;
        if(n>(size_t)h->window){
            n=(size_t)h->window;
        }
        if(n>(size_t)h->credit){
            n=(size_t)h->credit;
        }
        if(chttp_h2_send(conn,0,n==h->remaining,h->stream,data,n)){
            return 1;
        }
        h->remaining-=n;
        h->window-=(long long)n;
        h->credit-=(long long)n;
        data+=n;
        len-=n;
    }
    return 0;
}

static int chttp_send_headers(chttp_connection_t *conn,int code,size_t len,const char *type){
    if(conn->h2){
        return chttp_h2_headers(conn,code,len,type);
    }
    const char *reason;
    switch(code){
    case 200:
        reason="OK";
        break;
    case 400:
        reason="Bad Request";
        break;
    case 403:
        reason="Forbidden";
        break;
    case 404:
        reason="Not Found";
        break;
    case 405:
        reason="Method Not Allowed";
        break;
    case 431:
        reason="Request Header Fields Too Large";
        break;
    case 505:
        reason="HTTP Version Not Supported";
        break;
    default:
        reason="Internal Server Error";
        code=500;
        break;
    }
    char buf[384];
    int n=snprintf(
        buf,sizeof(buf),
        "HTTP/1.1 %d %s\r\nContent-Length: %zu\r\nContent-Type: %s\r\n"
        "%sConnection: close\r\n\r\n",
        code,reason,len,type,code==405?"Allow: GET, HEAD\r\n":""
    );
    if(n<0||(size_t)n>=sizeof(buf)){
        chttp_log_err("chttp_send_headers: formatting failed\n");
        return 1;
    }
    return chttp_send_all(conn,buf,(size_t)n);
}

static int chttp_hex(unsigned char c){
    if(c>='0'&&c<='9'){
        return c-'0';
    }
    if(c>='A'&&c<='F'){
        return c-'A'+10;
    }
    return c>='a'&&c<='f'?c-'a'+10:-1;
}

/* 先解码再检查各段，禁止编码分隔符改变目录层级。 */
static int chttp_decode_path(char *path,chttp_str_t raw){
    for(size_t i=0;i<raw.len;i++){
        unsigned char c=raw.data[i];
        if(c=='%'){
            if(raw.len-i<3){
                return 400;
            }
            int a=chttp_hex(raw.data[++i]);
            int b=chttp_hex(raw.data[++i]);
            if(a<0||b<0||a*16+b=='/'){
                return 400;
            }
            c=(unsigned char)(a*16+b);
        }
        if(c<32||c==127||c=='\\'){
            return 400;
        }
        *path++=(char)c;
    }
    *path=0;
    return 0;
}

static const char *chttp_file_type(const char *name){
    const char *ext=strrchr(name,'.');
    if(ext){
        if(!strcasecmp(ext,".html")||!strcasecmp(ext,".htm")){
            return "text/html";
        }
        if(!strcasecmp(ext,".txt")){
            return "text/plain";
        }
        if(!strcasecmp(ext,".css")){
            return "text/css";
        }
        if(!strcasecmp(ext,".js")){
            return "text/javascript";
        }
        if(!strcasecmp(ext,".json")){
            return "application/json";
        }
    }
    return "application/octet-stream";
}

/* 逐段相对于已打开的目录查找，避免检查路径后再打开时跟随符号链接。 */
static int chttp_open_file(chttp_connection_t *conn,int root,chttp_str_t raw,size_t *size,const char **type){
    if(root<0){
        return 404;
    }
    char path[CHTTP_HEADER_LIMIT+1];
    int error=chttp_decode_path(path,raw);
    if(error){
        return error;
    }
    char *name=path+1;
    int dir=root,file;
    for(;;){
        char *slash=strchr(name,'/');
        if(slash){
            *slash=0;
        }
        if(!strcmp(name,"..")||!strcmp(name,".")||(!*name&&slash)){
            if(dir!=root){
                close(dir);
            }
            return 403;
        }
        if(!*name){
            name="index.html";
        }
        int flags=O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC;
        file=openat(dir,name,flags|(slash?O_DIRECTORY:0));
        if(dir!=root){
            close(dir);
        }
        if(file<0){
            return 404;
        }
        if(!slash){
            break;
        }
        dir=file;
        name=slash+1;
    }
    struct stat st;
    if(fstat(file,&st)||!S_ISREG(st.st_mode)||st.st_size<0||
        (off_t)(size_t)st.st_size!=st.st_size){
        close(file);
        return 404;
    }
    conn->file=file;
    *size=(size_t)st.st_size;
    *type=chttp_file_type(name);
    return 0;
}

static int chttp_serve_file(chttp_connection_t *conn,int root,chttp_str_t raw,int head){
    size_t left;
    const char *type;
    /* 逐级打开目录时只暂时持有中间描述符，登记最终文件后才恢复取消。 */
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
    int error=chttp_open_file(conn,root,raw,&left,&type);
    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
    pthread_testcancel();
    if(error){
        return error;
    }
    if(!chttp_send_headers(conn,200,left,type)&&!head){
        char buf[8192];
        while(left){
            ssize_t n=read(conn->file,buf,left<sizeof(buf)?left:sizeof(buf));
            if(n<0&&errno==EINTR){
                continue;
            }
            if(n<=0||chttp_send_body(conn,buf,(size_t)n)){
                chttp_log_err("chttp_serve_file: incomplete transfer\n");
                break;
            }
            left-=(size_t)n;
        }
    }
    return 0;
}

/* 不带端口的白名单项也匹配显式端口，IPv6 地址须带方括号。 */
static int chttp_check_host(const chttp_server_t *server,chttp_str_t host){
    size_t n=0;
    if(!host.len){
        return 400;
    }
    if(host.data[0]=='['){
        const char *end=memchr(host.data,']',host.len);
        if(!end||end==host.data+1){
            return 400;
        }
        n=(size_t)(end-host.data)+1;
        char address[INET6_ADDRSTRLEN];
        struct in6_addr ipv6;
        if(n-2>=sizeof(address)){
            return 400;
        }
        memcpy(address,host.data+1,n-2);
        address[n-2]=0;
        if(inet_pton(AF_INET6,address,&ipv6)!=1){
            return 400;
        }
    }else{
        while(n<host.len&&host.data[n]!=':'){
            unsigned char c=host.data[n++];
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                c=='.'||c=='-'||c=='_')){
                return 400;
            }
        }
    }
    if(!n||(n<host.len&&(host.data[n]!=':'||n+1==host.len))){
        return 400;
    }
    unsigned port=0;
    for(size_t i=n+1;i<host.len;i++){
        unsigned char c=host.data[i];
        if(c<'0'||c>'9'||(port=port*10+c-'0')>65535){
            return 400;
        }
    }
    for(size_t i=0;i<server->host_cnt;i++){
        if(chttp_equal_ci(host,server->host[i])||
            chttp_equal_ci((chttp_str_t){host.data,n},server->host[i])){
            return 0;
        }
    }
    return server->host_cnt?403:0;
}

static int chttp_check_request(const chttp_server_t *server,const chttp_t *req){
    chttp_str_t host={0};
    int length=0;
    for(size_t i=0;i<req->header_count;i++){
        chttp_header_t h=req->headers[i];
        if(chttp_equal_ci(h.name,"Host")){
            if(host.data){
                return 400;
            }
            host=h.value;
        }else if(chttp_equal_ci(h.name,"Transfer-Encoding")){
            return 400;
        }else if(chttp_equal_ci(h.name,"Content-Length")){
            if(length||h.value.len!=1||h.value.data[0]!='0'){
                return 400;
            }
            length=1;
        }
    }
    return chttp_check_host(server,host);
}

/* 绝对 URL 只保留路径和查询串，不向远端发起连接。 */
static int chttp_dispatch(const chttp_listener_t *ctx,chttp_connection_t *conn,const chttp_t *req){
    const chttp_server_t *server=ctx->server;
    int head=req->method.len==4&&!memcmp(req->method.data,"HEAD",4);
    if(!head&&(req->method.len!=3||memcmp(req->method.data,"GET",3))){
        return 405;
    }
    if(!conn->h2&&(req->version_major!=1||req->version_minor!=1)){
        return 505;
    }
    int error=chttp_check_request(server,req);
    if(error){
        return error;
    }
    chttp_str_t target=req->request_target;
    if(memchr(target.data,'#',target.len)){
        return 400;
    }
    if(target.data[0]!='/'){
        size_t start=0;
        if(target.len>=7&&!strncasecmp(target.data,"http://",7)){
            start=7;
        }else if(target.len>=8&&!strncasecmp(target.data,"https://",8)){
            start=8;
        }else{
            return 400;
        }
        size_t i=start;
        while(i<target.len&&target.data[i]!='/'&&target.data[i]!='?'){
            i++;
        }
        error=chttp_check_host(server,(chttp_str_t){target.data+start,i-start});
        if(error){
            return error;
        }
        if(i==target.len||target.data[i]=='?'){
            /* 请求来自工作线程的可写缓冲区，复用已检查的主机名末字节。 */
            ((char *)target.data)[--i]='/';
        }
        target.data+=i;
        target.len-=i;
    }
    chttp_str_t path=target;
    const char *query=memchr(target.data,'?',target.len);
    if(query){
        path.len=(size_t)(query-target.data);
    }
    for(size_t i=0;i<server->rule_cnt;i++){
        const chttp_server_rule_t *rule=&server->rules[i];
        chttp_str_t key=rule->request_target;
        if((key.len!=path.len&&key.len!=target.len)||memcmp(key.data,target.data,key.len)){
            continue;
        }
        chttp_str_t body={0};
        if(rule->handler(&body,target)||(!body.data&&body.len)){
            return 500;
        }
        if(!chttp_send_headers(conn,200,body.len,"text/plain")&&!head){
            chttp_send_body(conn,body.data,body.len);
        }
        return 0;
    }
    return chttp_serve_file(conn,ctx->root,path,head);
}

#endif

/* RFC 7541 附录 B。按码长及码值排序，从每层首码推导符号区间。 */
static int chttp_huffman(chttp_hp_t *h,const unsigned char *p,size_t n){
    static const unsigned char counts[]={0,0,0,0,0,10,26,32,6,0,5,3,2,6,2,3,0,0,0,3,8,13,26,29,12,4,15,19,29,0,4};
    static const unsigned short symbols[]={
        48,49,50,97,99,101,105,111,115,116,32,37,45,46,47,51,
        52,53,54,55,56,57,61,65,95,98,100,102,103,104,108,109,
        110,112,114,117,58,66,67,68,69,70,71,72,73,74,75,76,
        77,78,79,80,81,82,83,84,85,86,87,89,106,107,113,118,
        119,120,121,122,38,42,44,59,88,90,33,34,40,41,63,39,
        43,124,35,62,0,36,64,91,93,126,94,125,60,96,123,92,
        195,208,128,130,131,162,184,194,224,226,153,161,167,172,176,177,
        179,209,216,217,227,229,230,129,132,133,134,136,146,154,156,160,
        163,164,169,170,173,178,181,185,186,187,189,190,196,198,228,232,
        233,1,135,137,138,139,140,141,143,147,149,150,151,152,155,157,
        158,165,166,168,174,175,180,182,183,188,191,197,231,239,9,142,
        144,145,148,159,171,206,215,225,236,237,199,207,234,235,192,193,
        200,201,202,205,210,213,218,219,238,240,242,243,255,203,204,211,
        212,214,221,222,223,241,244,245,246,247,248,250,251,252,253,254,
        2,3,4,5,6,7,8,11,12,14,15,16,17,18,19,20,
        21,23,24,25,26,27,28,29,30,31,127,220,249,10,13,22,
        256
    };
    unsigned long code=0,first=0;
    unsigned bits=0,index=0;
    for(size_t i=0;i<n*8;i++){
        code=code*2+((p[i/8]>>(7-i%8))&1);
        first=(first+counts[bits])*2;
        index+=counts[bits++];
        if(code-first<counts[bits]){
            unsigned c=symbols[index+code-first];
            if(c==256||h->used==sizeof(h->text)){
                return 1;
            }
            h->text[h->used++]=(char)c;
            code=first=bits=index=0;
        }else if(bits==30){
            return 1;
        }
    }
    return bits>7||code!=(1UL<<bits)-1;
}

/* 仅需表示本地头块上限以内的长度、索引及动态表容量。 */
static int chttp_hp_number(chttp_hp_t *h,unsigned mask,size_t *out){
    if(h->pos==h->end){
        return 1;
    }
    *out=h->block[h->pos++]&mask;
    if(*out<mask){
        return 0;
    }
    for(unsigned shift=0;shift<=14&&h->pos<h->end;shift+=7){
        unsigned b=h->block[h->pos++];
        unsigned long value=*out+((unsigned long)(b&127)<<shift);
        if(value>CHTTP_HEADER_LIMIT){
            return 1;
        }
        *out=(size_t)value;
        if(!(b&128)){
            return 0;
        }
    }
    return 1;
}

static int chttp_hp_string(chttp_hp_t *h,chttp_str_t *str){
    if(h->pos==h->end){
        return 1;
    }
    int encoded=h->block[h->pos]&128;
    size_t n,start=h->used;
    if(chttp_hp_number(h,127,&n)||n>h->end-h->pos){
        return 1;
    }
    if(encoded){
        if(chttp_huffman(h,h->block+h->pos,n)){
            return 1;
        }
    }else{
        if(n>sizeof(h->text)-start){
            return 1;
        }
        memcpy(h->text+start,h->block+h->pos,n);
        h->used+=n;
    }
    h->pos+=n;
    *str=(chttp_str_t){h->text+start,h->used-start};
    return 0;
}

/* 动态表最新项排在前面，每项按协议计入 32 字节开销。 */
static void chttp_hp_trim(chttp_hp_t *h,size_t limit){
    size_t i=0;
    while(i<h->table_len){
        size_t next=i+32+h->table[i]+256u*h->table[i+1]+h->table[i+2]+256u*h->table[i+3];
        if(next>limit){
            break;
        }
        i=next;
    }
    h->table_len=i;
}

static void chttp_hp_insert(chttp_hp_t *h,chttp_header_t field){
    size_t a=field.name.len,b=field.value.len,n=a+b+32;
    if(n>h->limit){
        h->table_len=0;
        return;
    }
    chttp_hp_trim(h,h->limit-n);
    unsigned char *p=h->table;
    memmove(p+n,p,h->table_len);
    p[0]=(unsigned char)a;
    p[1]=(unsigned char)(a>>8);
    p[2]=(unsigned char)b;
    p[3]=(unsigned char)(b>>8);
    memcpy(p+4,field.name.data,a);
    memcpy(p+4+a,field.value.data,b);
    h->table_len+=n;
}

static int chttp_hp_lookup(chttp_hp_t *h,size_t id,chttp_header_t *field,int full){
    static const char *const names[]={
        "",":authority",":method",":method",":path",":path",":scheme",":scheme",
        ":status",":status",":status",":status",":status",":status",":status",
        "accept-charset","accept-encoding","accept-language","accept-ranges","accept",
        "access-control-allow-origin","age","allow","authorization","cache-control",
        "content-disposition","content-encoding","content-language","content-length",
        "content-location","content-range","content-type","cookie","date","etag",
        "expect","expires","from","host","if-match","if-modified-since","if-none-match",
        "if-range","if-unmodified-since","last-modified","link","location","max-forwards",
        "proxy-authenticate","proxy-authorization","range","referer","refresh","retry-after",
        "server","set-cookie","strict-transport-security","transfer-encoding","user-agent",
        "vary","via","www-authenticate"
    };
    static const char *const values[]={
        "","","GET","POST","/","/index.html","http","https","200","204","206",
        "304","400","404","500","","gzip, deflate"
    };
    if(!id){
        return 1;
    }
    if(id<62){
        const char *value=id<17?values[id]:"";
        field->name=(chttp_str_t){names[id],strlen(names[id])};
        field->value=(chttp_str_t){value,strlen(value)};
        return 0;
    }
    /* 后续插入可驱逐当前项，先将引用的字节复制到本次请求的存储区。 */
    for(size_t i=0;i<h->table_len;id--){
        const unsigned char *p=h->table+i;
        size_t a=p[0]+256u*p[1],b=p[2]+256u*p[3];
        if(id==62){
            size_t n=a+(full?b:0);
            if(n>sizeof(h->text)-h->used){
                return 1;
            }
            char *dest=h->text+h->used;
            memcpy(dest,p+4,n);
            h->used+=n;
            field->name=(chttp_str_t){dest,a};
            field->value=(chttp_str_t){dest+a,full?b:0};
            return 0;
        }
        i+=a+b+32;
    }
    return 1;
}

static int chttp_hp_next(chttp_hp_t *h,chttp_header_t *field){
    unsigned b=h->block[h->pos];
    size_t id;
    if(b&128){
        return chttp_hp_number(h,127,&id)||chttp_hp_lookup(h,id,field,1);
    }
    if(chttp_hp_number(h,b&64?63:15,&id)){
        return 1;
    }
    if(id?chttp_hp_lookup(h,id,field,0):chttp_hp_string(h,&field->name)){
        return 1;
    }
    if(chttp_hp_string(h,&field->value)){
        return 1;
    }
    if(b&64){
        chttp_hp_insert(h,*field);
    }
    return 0;
}

static int chttp_hp_decode(chttp_hp_t *h){
    h->used=h->pos=h->count=0;
    size_t budget=CHTTP_HEADER_LIMIT;
    while(h->pos<h->end){
        if((h->block[h->pos]&224)==32){
            if(h->count||chttp_hp_number(h,31,&h->limit)||h->limit>sizeof(h->table)){
                return 1;
            }
            chttp_hp_trim(h,h->limit);
            continue;
        }
        if(h->count==sizeof(h->fields)/sizeof(h->fields[0])){
            return 1;
        }
        chttp_header_t *f=&h->fields[h->count++];
        if(chttp_hp_next(h,f)||f->name.len+f->value.len+32>budget){
            return 1;
        }
        budget-=f->name.len+f->value.len+32;
    }
    return 0;
}

static int chttp_h2_invalid_field(chttp_header_t f){
    chttp_str_t name=f.name,value=f.value;
    if(!name.len||!chttp_valid_part(value,CHTTP_TEXT)){
        return 1;
    }
    if(value.len&&(value.data[0]==' '||value.data[0]=='\t'||
        value.data[value.len-1]==' '||value.data[value.len-1]=='\t')){
        return 1;
    }
    for(size_t i=0;i<name.len;i++){
        if(name.data[i]>='A'&&name.data[i]<='Z'){
            return 1;
        }
    }
    if(name.data[0]==':'){
        return 0;
    }
    return !chttp_valid_part(name,CHTTP_TOKEN)||chttp_equal_ci(name,"connection")||
        chttp_equal_ci(name,"proxy-connection")||chttp_equal_ci(name,"keep-alive")||
        chttp_equal_ci(name,"transfer-encoding")||chttp_equal_ci(name,"upgrade")||
        (chttp_equal_ci(name,"te")&&!chttp_equal_ci(value,"trailers"));
}

/* 服务端按连接校验 scheme，独立转换时没有连接上下文，也可解析响应。 */
static int chttp_h2_message(chttp_t *req,size_t count,int encrypted){
    chttp_str_t authority={0},scheme={0},host={0};
    int regular=0;
    for(size_t i=0;i<count;i++){
        chttp_header_t f=req->headers[i];
        if(chttp_h2_invalid_field(f)){
            return 1;
        }
        if(f.name.data[0]!=':'){
            regular=1;
            if(req->status_code||!chttp_equal_ci(f.name,"host")){
                req->headers[req->header_count++]=f;
            }else if(host.data){
                return 1;
            }else{
                host=f.value;
            }
            continue;
        }
        if(regular||!f.value.len){
            return 1;
        }
        if(chttp_equal_ci(f.name,":status")&&!req->status_code&&encrypted<0){
            const char *p=f.value.data;
            if(f.value.len!=3||p[0]<'1'||p[0]>'5'||p[1]<'0'||p[1]>'9'||p[2]<'0'||p[2]>'9'){
                return 1;
            }
            req->status_code=(p[0]-'0')*100+(p[1]-'0')*10+p[2]-'0';
        }else if(chttp_equal_ci(f.name,":method")&&!req->method.data){
            req->method=f.value;
        }else if(chttp_equal_ci(f.name,":path")&&!req->request_target.data){
            req->request_target=f.value;
        }else if(chttp_equal_ci(f.name,":authority")&&!authority.data){
            authority=f.value;
        }else if(chttp_equal_ci(f.name,":scheme")&&!scheme.data){
            scheme=f.value;
        }else{
            return 1;
        }
    }
    if(req->status_code){
        req->response=1;
        return req->method.data||req->request_target.data||scheme.data||authority.data;
    }
    req->response=-1;
    int https=chttp_equal_ci(scheme,"https");
    if(!chttp_valid_part(req->method,CHTTP_TOKEN)||!chttp_valid_part(req->request_target,CHTTP_TARGET)||
        req->request_target.data[0]!='/'||(!host.len&&!authority.len)||
        (!https&&!chttp_equal_ci(scheme,"http"))||(encrypted>=0&&encrypted!=https)){
        return 1;
    }
    if(host.data&&authority.data&&(host.len!=authority.len||!chttp_ascii_equal(host.data,authority.data,host.len))){
        return 1;
    }
    req->headers[req->header_count++]=(chttp_header_t){{"host",4},authority.data?authority:host};
    return 0;
}

/* 单帧解码没有连接级存储，将字段及其文本放在同一块可释放的内存中。 */
static chttp_header_t *chttp_copy_fields(const chttp_hp_t *hp){
    size_t n=hp->count*sizeof(chttp_header_t);
    for(size_t i=0;i<hp->count;i++){
        n+=hp->fields[i].name.len+hp->fields[i].value.len;
    }
    chttp_header_t *fields=malloc(n);
    if(!fields){
        chttp_log_err("chttp_copy_fields: allocation failed\n");
        return NULL;
    }
    char *p=(char *)(fields+hp->count);
    for(size_t i=0;i<hp->count;i++){
        fields[i].name=(chttp_str_t){p,hp->fields[i].name.len};
        p=chttp_copy_part(p,hp->fields[i].name);
        fields[i].value=(chttp_str_t){p,hp->fields[i].value.len};
        p=chttp_copy_part(p,hp->fields[i].value);
    }
    return fields;
}

static int chttp_frame_headers(chttp_t *msg,const chttp_frame_t *frame){
    chttp_hp_t hp={0};
    hp.block=(const unsigned char *)frame->header_block.data;
    hp.end=frame->header_block.len;
    hp.limit=sizeof(hp.table);
    if(!(frame->flags&4)||!hp.block||hp.end>frame->length||hp.end>CHTTP_HEADER_LIMIT||
        chttp_hp_decode(&hp)||!hp.count){
        return 1;
    }
    msg->headers=chttp_copy_fields(&hp);
    if(!msg->headers){
        return 1;
    }
    msg->header_count_real=hp.count;
    if(chttp_h2_message(msg,hp.count,-1)||(frame->type==5&&msg->response>0)){
        free(msg->headers);
        return 1;
    }
    return 0;
}

int chttp_frame_to_message(chttp_t *out,const chttp_frame_t *frame){
    if(!out||!frame||!frame->stream_id){
        chttp_log_err("chttp_frame_to_message: invalid argument or stream\n");
        return 1;
    }
    chttp_t msg={.version_major=2,.http={"HTTP",4}};
    if(frame->type==0){
        if(frame->body_len>frame->length||(!frame->body&&frame->body_len)){
            chttp_log_err("chttp_frame_to_message: invalid DATA\n");
            return 1;
        }
        msg.body=frame->body;
        msg.body_len=frame->body_len;
    }else if((frame->type!=1&&frame->type!=5)||chttp_frame_headers(&msg,frame)){
        chttp_log_err("chttp_frame_to_message: no standalone message or invalid header block\n");
        return 1;
    }
    *out=msg;
    return 0;
}

int chttp_parse_frame(chttp_t *out,const void *data,size_t len){
    chttp_frame_t frame;
    if(chttp_parse_frame_raw(&frame,data,len)){
        return 1;
    }
    return chttp_frame_to_message(out,&frame);
}

#if defined(_POSIX_C_SOURCE)&&_POSIX_C_SOURCE>=200809L
static int chttp_h2_stream(const chttp_listener_t *ctx,chttp_connection_t *conn,chttp_frame_t f){
    chttp_h2_t *h=conn->h2;
    if(!(f.stream_id&1)||f.stream_id<=h->stream){
        return chttp_h2_error(conn,1);
    }
    h->stream=f.stream_id;
    h->credit=h->initial;
    h->reset=h->head=0;
    h->hp.end=h->remaining=0;
    int ended=f.flags&1;
    for(;;){
        if(f.header_block.len>sizeof(h->block)-h->hp.end){
            return chttp_h2_error(conn,11);
        }
        memcpy(h->block+h->hp.end,f.header_block.data,f.header_block.len);
        h->hp.end+=f.header_block.len;
        if(f.flags&4){
            break;
        }
        if(chttp_h2_next(conn,&f)){
            return 1;
        }
        if(f.type!=9||f.stream_id!=h->stream){
            return chttp_h2_error(conn,1);
        }
    }
    if(chttp_hp_decode(&h->hp)){
        return chttp_h2_error(conn,9);
    }
    chttp_t req={.headers=h->hp.fields,.version_major=2,.http={"HTTP",4}};
    if(chttp_h2_message(&req,h->hp.count,h->encrypted)){
        return chttp_h2_send(conn,3,0,h->stream,"\0\0\0\1",4);
    }
    h->head=req.method.len==4&&!memcmp(req.method.data,"HEAD",4);
    /* 部分客户端以单独的空 DATA 结束无正文请求。 */
    while(!ended){
        if(chttp_h2_next(conn,&f)){
            return 1;
        }
        if(f.type==0&&f.stream_id==h->stream){
            if(f.length){
                return chttp_h2_send(conn,3,0,h->stream,"\0\0\0\1",4);
            }
            ended=f.flags&1;
        }else if(chttp_h2_control(conn,&f)){
            return 1;
        }else if(h->reset){
            return 0;
        }
    }
    int code=chttp_dispatch(ctx,conn,&req);
    if(code){
        chttp_send_headers(conn,code,0,"text/plain");
    }
    if(conn->file>=0){
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
        close(conn->file);
        conn->file=-1;
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
    }
    if(h->failed){
        return 1;
    }
    if(h->remaining&&!h->reset){
        return chttp_h2_send(conn,3,0,h->stream,"\0\0\0\2",4);
    }
    return 0;
}

static void chttp_h2_serve(const chttp_listener_t *ctx,chttp_connection_t *conn,const char *data,size_t n){
    /* MAX_CONCURRENT_STREAMS=1，MAX_HEADER_LIST_SIZE=16384。 */
    static const unsigned char settings[]={0,3,0,0,0,1,0,6,0,0,64,0};
    chttp_h2_t *h=calloc(1,sizeof(*h));
    if(!h){
        chttp_log_err("chttp_h2_serve: allocation failed\n");
        return;
    }
    conn->h2=h;
    h->hp.limit=sizeof(h->hp.table);
    h->hp.block=h->block;
    h->window=h->credit=h->initial=65535;
    h->encrypted=ctx->server->tls!=NULL;
    memcpy(h->input,data,n);
    h->available=n;
    chttp_frame_t f;
    if(chttp_h2_send(conn,4,0,0,settings,sizeof(settings))||chttp_h2_next(conn,&f)){
        return;
    }
    if(f.type!=4||(f.flags&1)){
        chttp_h2_error(conn,1);
        return;
    }
    do{
        if(f.type==1){
            if(chttp_h2_stream(ctx,conn,f)){
                return;
            }
        }else if(chttp_h2_control(conn,&f)){
            return;
        }
    }while(!chttp_h2_next(conn,&f));
}

static int chttp_receive(const chttp_listener_t *ctx,chttp_connection_t *conn){
    static const char preface[]="PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
    int detect=!ctx->server->tls;
#ifdef PASSWD_HAS_P256
    if(conn->tls&&conn->tls->alpn==2){
        detect=1;
    }
#endif
    char buf[CHTTP_HEADER_LIMIT];
    size_t used=0;
    while(used<sizeof(buf)){
        ssize_t n=chttp_recv(conn,buf+used,sizeof(buf)-used);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            return used&&!(detect&&ctx->server->tls)?400:0;
        }
        size_t i=used>3?used-3:0;
        used+=(size_t)n;
        if(detect){
            size_t prefix=sizeof(preface)-1;
            int matches=!memcmp(buf,preface,used<prefix?used:prefix);
            if(matches&&used<prefix){
                continue;
            }
            if(matches){
                chttp_h2_serve(ctx,conn,buf+prefix,used-prefix);
                return 0;
            }
            if(ctx->server->tls){
                return 0;
            }
            detect=0;
            i=0;
        }
        for(;i+4<=used;i++){
            if(memcmp(buf+i,"\r\n\r\n",4)){
                continue;
            }
            chttp_t req={.response=-1};
            pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
            int error=chttp_parse_message(&req,buf,i+4);
            conn->headers=req.headers;
            pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
            pthread_testcancel();
            return error?400:chttp_dispatch(ctx,conn,&req);
        }
    }
    return 431;
}

/* 正常结束和延迟取消共用同一条清理路径，关闭时避免重复取消。 */
static void chttp_release_request(void *arg){
    chttp_connection_t *conn=arg;
    int old;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old);
#ifdef PASSWD_HAS_P256
    if(conn->tls){
        chttp_tls_wipe(conn->tls);
        conn->tls=NULL;
    }
#endif
    free(conn->h2);
    conn->h2=NULL;
    free(conn->headers);
    conn->headers=NULL;
    if(conn->file>=0){
        close(conn->file);
        conn->file=-1;
    }
    if(conn->fd>=0){
        close(conn->fd);
        conn->fd=-1;
    }
    pthread_setcancelstate(old,NULL);
}

static int chttp_accept(const chttp_listener_t *ctx,chttp_connection_t *conn){
    struct pollfd p={ctx->listener,POLLIN,0};
    for(;;){
        if(poll(&p,1,-1)<0){
            if(errno==EINTR){
                continue;
            }
            chttp_log_err("chttp_accept: poll failed\n");
            return 1;
        }
        /* 多个线程可能同时就绪。非阻塞 accept 允许在登记 fd 前暂缓取消。 */
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
        conn->fd=accept(ctx->listener,NULL,NULL);
        int error=errno;
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
        pthread_testcancel();
        if(conn->fd>=0){
            return 0;
        }
        if(error!=EINTR&&error!=ECONNABORTED&&error!=EAGAIN&&error!=EWOULDBLOCK){
            chttp_log_err("chttp_accept: accept failed\n");
            return 1;
        }
    }
}

static void chttp_handle(const chttp_listener_t *ctx,chttp_connection_t *conn){
#ifdef PASSWD_HAS_P256
    if(ctx->server->tls){
        conn->tls=calloc(1,sizeof(*conn->tls));
        if(!conn->tls||chttp_tls_handshake(conn->fd,conn->tls,ctx->server)){
            chttp_log_err("chttp_handle: TLS handshake failed\n");
            return;
        }
    }
#endif
    int code=chttp_receive(ctx,conn);
    if(code){
        chttp_send_headers(conn,code,0,"text/plain");
    }
#ifdef PASSWD_HAS_P256
    if(conn->tls&&!conn->tls->failed){
        const unsigned char alert[]={1,0};
        chttp_tls_send(conn->fd,conn->tls,21,alert,sizeof(alert));
    }
#endif
}

static void *chttp_worker(void *arg){
    const chttp_listener_t *ctx=arg;
    /* 仅在工作线程阻塞 SIGPIPE，不改变调用进程的信号处理方式。 */
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals,SIGPIPE);
    if(pthread_sigmask(SIG_BLOCK,&signals,NULL)){
        chttp_log_err("chttp_worker: cannot block SIGPIPE\n");
        return NULL;
    }
    chttp_connection_t conn={.fd=-1,.file=-1};
    pthread_cleanup_push(chttp_release_request,&conn);
    while(!chttp_accept(ctx,&conn)){
        int fd=conn.fd;
        int flags=fcntl(fd,F_GETFL);
        struct timeval timeout={10,0};
        if(flags<0||fcntl(fd,F_SETFL,flags&~O_NONBLOCK)<0||
            setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))||
            setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout))){
            chttp_log_err("chttp_worker: cannot configure socket\n");
        }else{
            chttp_handle(ctx,&conn);
        }
        /* 请求过长时接收队列可能仍有数据，先结束发送，避免丢失错误响应。 */
        shutdown(fd,SHUT_WR);
        chttp_release_request(&conn);
    }
    pthread_cleanup_pop(1);
    return NULL;
}

static int chttp_listen(const char *address,unsigned short port){
    struct addrinfo hints={0},*list;
    hints.ai_family=AF_UNSPEC;
    hints.ai_socktype=SOCK_STREAM;
    hints.ai_flags=AI_PASSIVE;
    char service[6];
    snprintf(service,sizeof(service),"%u",(unsigned)port);
    if(getaddrinfo(address,service,&hints,&list)){
        chttp_log_err("chttp_listen: cannot resolve address\n");
        return -1;
    }
    int fd=-1;
    for(struct addrinfo *a=list;a;a=a->ai_next){
        fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);
        if(fd<0){
            continue;
        }
        int yes=1;
        int flags=fcntl(fd,F_GETFL);
        if(flags>=0&&!fcntl(fd,F_SETFL,flags|O_NONBLOCK)&&
            !setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes))&&
            !bind(fd,a->ai_addr,a->ai_addrlen)&&!listen(fd,SOMAXCONN)){
            break;
        }
        close(fd);
        fd=-1;
    }
    freeaddrinfo(list);
    if(fd<0){
        chttp_log_err("chttp_listen: cannot listen\n");
    }
    return fd;
}

/* 按配置地址关联运行实例，使公开结构无需暴露 pthread 类型。 */
static pthread_mutex_t chttp_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t chttp_stopped=PTHREAD_COND_INITIALIZER;
static chttp_listener_t *chttp_servers;

static chttp_listener_t **chttp_find_server(const chttp_server_t *server){
    chttp_listener_t **link=&chttp_servers;
    while(*link&&(*link)->server!=server){
        link=&(*link)->next;
    }
    return link;
}

static void chttp_stop_workers(chttp_listener_t *ctx){
    for(size_t i=0;i<ctx->count;i++){
        if(pthread_cancel(ctx->workers[i])){
            chttp_log_err("chttp_stop_workers: cancellation failed\n");
        }
    }
    for(size_t i=0;i<ctx->count;i++){
        if(pthread_join(ctx->workers[i],NULL)){
            chttp_log_err("chttp_stop_workers: join failed\n");
        }
    }
    if(ctx->listener>=0){
        close(ctx->listener);
    }
    if(ctx->root>=0){
        close(ctx->root);
    }
}

static int chttp_start(const chttp_server_t *server,const char *address,unsigned short port,int *done){
    if(!server||!port||(server->host_cnt&&!server->host)||(server->rule_cnt&&!server->rules)||
        (server->tls_cnt&&!server->tls)){
        chttp_log_err("chttp_start: invalid configuration\n");
        return 1;
    }
    for(size_t i=0;i<server->host_cnt;i++){
        if(!server->host[i]||!*server->host[i]){
            chttp_log_err("chttp_start: invalid host\n");
            return 1;
        }
    }
    for(size_t i=0;i<server->rule_cnt;i++){
        const chttp_server_rule_t *rule=&server->rules[i];
        if(!rule->handler||!rule->request_target.data||!rule->request_target.len){
            chttp_log_err("chttp_start: invalid rule\n");
            return 1;
        }
    }
    if(server->tls){
#ifdef PASSWD_HAS_P256
        if(chttp_tls_validate(server)){
            chttp_log_err("chttp_start: invalid TLS configuration\n");
            return 1;
        }
#else
        chttp_log_err("chttp_start: TLS requires number.h and passwd.h\n");
        return 1;
#endif
    }
    chttp_listener_t *ctx=calloc(1,sizeof(*ctx));
    if(!ctx){
        chttp_log_err("chttp_start: allocation failed\n");
        return 1;
    }
    ctx->server=server;
    ctx->done=done;
    ctx->root=-1;
    ctx->listener=-1;
    if(server->root){
        ctx->root=open(server->root,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
        if(ctx->root<0){
            chttp_log_err("chttp_start: cannot open root\n");
            goto fail;
        }
    }
    ctx->listener=chttp_listen(address,port);
    if(ctx->listener<0){
        goto fail;
    }
    pthread_mutex_lock(&chttp_lock);
    if(*chttp_find_server(server)){
        pthread_mutex_unlock(&chttp_lock);
        chttp_log_err("chttp_start: server already running\n");
        goto fail;
    }
    while(ctx->count<sizeof(ctx->workers)/sizeof(ctx->workers[0])){
        if(pthread_create(&ctx->workers[ctx->count],NULL,chttp_worker,ctx)){
            pthread_mutex_unlock(&chttp_lock);
            chttp_log_err("chttp_start: cannot start worker\n");
            goto fail;
        }
        ctx->count++;
    }
    ctx->next=chttp_servers;
    chttp_servers=ctx;
    pthread_mutex_unlock(&chttp_lock);
    return 0;

fail:
    chttp_stop_workers(ctx);
    free(ctx);
    return 1;
}

int chttp_server_start(const chttp_server_t *server,const char *address,unsigned short port){
    int old;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old);
    int error=chttp_start(server,address,port,NULL);
    pthread_setcancelstate(old,NULL);
    return error;
}

int chttp_server_run(const chttp_server_t *server,const char *address,unsigned short port){
    int old,done=0;
    /* 等待期间 done 的地址由运行实例持有，须等停止方完成回收才能返回。 */
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old);
    int error=chttp_start(server,address,port,&done);
    if(!error){
        pthread_mutex_lock(&chttp_lock);
        while(!done){
            pthread_cond_wait(&chttp_stopped,&chttp_lock);
        }
        pthread_mutex_unlock(&chttp_lock);
    }
    pthread_setcancelstate(old,NULL);
    return error;
}

int chttp_server_stop(const chttp_server_t *server){
    int old;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,&old);
    pthread_mutex_lock(&chttp_lock);
    chttp_listener_t *ctx=*chttp_find_server(server);
    if(!ctx||ctx->stopping){
        goto fail;
    }
    for(size_t i=0;i<ctx->count;i++){
        if(pthread_equal(ctx->workers[i],pthread_self())){
            goto fail;
        }
    }
    ctx->stopping=1;
    pthread_mutex_unlock(&chttp_lock);

    /* 等待时不持有全局锁，其他服务器和回调仍可使用控制接口。 */
    chttp_stop_workers(ctx);
    pthread_mutex_lock(&chttp_lock);
    *chttp_find_server(server)=ctx->next;
    if(ctx->done){
        *ctx->done=1;
        pthread_cond_broadcast(&chttp_stopped);
    }
    free(ctx);
    pthread_mutex_unlock(&chttp_lock);
    pthread_setcancelstate(old,NULL);
    return 0;

fail:
    pthread_mutex_unlock(&chttp_lock);
    chttp_log_err("chttp_server_stop: inactive, stopping or called by own worker\n");
    pthread_setcancelstate(old,NULL);
    return 1;
}
#endif

#undef CHTTP_HEADER_LIMIT
#undef CHTTP_CRLF
#undef CHTTP_TOKEN_CHAR
#undef chttp_log_err
#endif

#endif
