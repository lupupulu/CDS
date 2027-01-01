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

/* 回调可并发执行。返回 0 并提供借用的正文，非零返回 500。
 * 正文须在发送完成前有效，可引用本次目标或静态数据。
 * 保持延迟取消模式，在取消点前用 pthread_cleanup_push 登记自有资源。 */
typedef int(*chttp_server_handler_func)(chttp_str_t *out,chttp_str_t request_target);
typedef struct {
    chttp_str_t request_target;
    chttp_server_handler_func handler;
}chttp_server_rule_t;

typedef struct {
    const char **host;
    size_t host_cnt;
    chttp_server_rule_t *rules;
    size_t rule_cnt;
    const char *root;
}chttp_server_t;

/* POSIX.1-2008、-pthread。启动成功返回 0，失败返回 1。address 为 NULL 时
 * 监听通配地址。配置在运行期间须保持有效且只读。host_cnt 为 0 不限制
 * 主机名。按顺序匹配路径或含查询串的目标，未命中时从 root 查找文件。
 * 每连接仅处理一次 HTTP/1.1 GET 或 HEAD，回调收到路径和查询串。 */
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

#define CHTTP_HEADER_LIMIT 16384

typedef struct {
    int fd;
    int file;
    chttp_header_t *headers;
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

static int chttp_send_all(int fd,const char *data,size_t len){
    while(len){
        ssize_t n=send(fd,data,len>65536?65536:len,0);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            chttp_log_err("chttp_send_all: send failed\n");
            return 1;
        }
        data+=n;
        len-=(size_t)n;
    }
    return 0;
}

static int chttp_send_headers(int fd,int code,size_t len,const char *type){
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
    return chttp_send_all(fd,buf,(size_t)n);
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
    int fd=conn->fd;
    if(!chttp_send_headers(fd,200,left,type)&&!head){
        char buf[8192];
        while(left){
            ssize_t n=read(conn->file,buf,left<sizeof(buf)?left:sizeof(buf));
            if(n<0&&errno==EINTR){
                continue;
            }
            if(n<=0||chttp_send_all(fd,buf,(size_t)n)){
                chttp_log_err("chttp_serve_file: incomplete transfer\n");
                break;
            }
            left-=(size_t)n;
        }
    }
    return 0;
}

static int chttp_equal_ci(chttp_str_t s,const char *name){
    return s.len==strlen(name)&&!strncasecmp(s.data,name,s.len);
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
    if(req->version_major!=1||req->version_minor!=1){
        return 505;
    }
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
    int fd=conn->fd;
    const chttp_server_t *server=ctx->server;
    int head=req->method.len==4&&!memcmp(req->method.data,"HEAD",4);
    if(!head&&(req->method.len!=3||memcmp(req->method.data,"GET",3))){
        return 405;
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
        if(!chttp_send_headers(fd,200,body.len,"text/plain")&&!head){
            chttp_send_all(fd,body.data,body.len);
        }
        return 0;
    }
    return chttp_serve_file(conn,ctx->root,path,head);
}

static int chttp_receive(const chttp_listener_t *ctx,chttp_connection_t *conn){
    int fd=conn->fd;
    char buf[CHTTP_HEADER_LIMIT];
    size_t used=0;
    while(used<sizeof(buf)){
        ssize_t n=recv(fd,buf+used,sizeof(buf)-used,0);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            return used?400:0;
        }
        size_t i=used>3?used-3:0;
        used+=(size_t)n;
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
    chttp_connection_t conn={-1,-1,NULL};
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
            int code=chttp_receive(ctx,&conn);
            if(code){
                chttp_send_headers(fd,code,0,"text/plain");
            }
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
    if(!server||!port||(server->host_cnt&&!server->host)||(server->rule_cnt&&!server->rules)){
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
#undef CHTTP_HEADER_LIMIT
#endif

#undef CHTTP_CRLF
#undef CHTTP_TOKEN_CHAR
#undef chttp_log_err
#endif

#endif
