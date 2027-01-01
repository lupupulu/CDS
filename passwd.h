#ifndef PASSWD_H
#define PASSWD_H

/* 与 darray.h 联用时先包含 darray.h，并在一个 .c 文件中定义 DARRAY_IMPLEMENTATION。
 * 未包含 darray.h 时使用内嵌数组操作。 */
#include <stddef.h>
#include <stdint.h>

/* 十六进制、Base32 和 Base64 编码与解码。输入是以 NUL 结尾的字节串，
 * 输出是 malloc 出来的、以 NUL 结尾的字符串，调用者负责 free；参数非法、
 * 输入非法或分配失败返回 NULL。十六进制编码输出大写，解码不区分大小写；
 * Base32 / Base64 按 RFC 4648 使用标准字母表和填充，解码也接受省略填充
 * 的输入，并校验非法字符和末尾多余位。 */
char *pas_hex_encode(const char *s);
char *pas_hex_decode(const char *s);

char *pas_base32_encode(const char *s);
char *pas_base32_decode(const char *s);

char *pas_base64_encode(const char *s);
char *pas_base64_decode(const char *s);

/* _ex 处理二进制，out_len 可为 NULL，不计末尾附加的 NUL。返回值由调用者 free。
 * Base64URL 输出省略填充，URL 按 RFC 3986 编码单个组件。 */
char *pas_base64_encode_ex(const void *data,size_t len,size_t *out_len);
char *pas_base64_decode_ex(const void *data,size_t len,size_t *out_len);
int pas_base64url_check(const void *data,size_t len);
char *pas_base64url_encode(const char *s);
char *pas_base64url_encode_ex(const void *data,size_t len,size_t *out_len);
char *pas_base64url_decode(const char *s);
char *pas_base64url_decode_ex(const void *data,size_t len,size_t *out_len);
int pas_url_check(const void *data,size_t len);
char *pas_url_encode(const char *s);
char *pas_url_encode_ex(const void *data,size_t len,size_t *out_len);
char *pas_url_decode(const char *s);
char *pas_url_decode_ex(const void *data,size_t len,size_t *out_len);
int pas_pem_check(const void *data,size_t len,const char *label);
char *pas_pem_encode(const char *s,const char *label);
char *pas_pem_encode_ex(const void *data,size_t len,const char *label,size_t *out_len);
char *pas_pem_decode(const char *s,const char *label);
char *pas_pem_decode_ex(const void *data,size_t len,const char *label,size_t *out_len);

/* 摘要返回小写十六进制字符串，调用者 free。check 匹配返回 1，否则返回 0。 */
char *pas_md5(const void *data,size_t len);
int pas_md5_check(const void *data,size_t len,const char *expected);
char *pas_sha1(const void *data,size_t len);
int pas_sha1_check(const void *data,size_t len,const char *expected);
char *pas_sha224(const void *data,size_t len);
int pas_sha224_check(const void *data,size_t len,const char *expected);
char *pas_sha256(const void *data,size_t len);
int pas_sha256_check(const void *data,size_t len,const char *expected);
char *pas_sha384(const void *data,size_t len);
int pas_sha384_check(const void *data,size_t len,const char *expected);
char *pas_sha512(const void *data,size_t len);
int pas_sha512_check(const void *data,size_t len,const char *expected);

/* CRC-16/IBM-3740、CRC-32/ISO-HDLC、CRC-32C、CRC-64/ECMA-182。 */
uint16_t pas_crc16(const void *data,size_t len);
int pas_crc16_check(const void *data,size_t len,uint16_t expected);
uint32_t pas_crc32(const void *data,size_t len);
int pas_crc32_check(const void *data,size_t len,uint32_t expected);
uint32_t pas_crc32c(const void *data,size_t len);
int pas_crc32c_check(const void *data,size_t len,uint32_t expected);
uint64_t pas_crc64(const void *data,size_t len);
int pas_crc64_check(const void *data,size_t len,uint64_t expected);

/* AES-GCM：key_len 为 16/24/32 字节，同一密钥下 nonce 必须唯一。
 * 密文末尾含 16 字节标签，解密验证失败返回 NULL。返回缓冲区由调用者 free。 */
unsigned char *pas_aes_encode(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],size_t *out_len);
unsigned char *pas_aes_decode(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],size_t *out_len);
int pas_aes_check(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12]);

/* 填满 len 字节。成功返回 1，失败返回 0，普通接口另以 -1 表示使用了弱随机数。 */
int pas_random_secure(void *out,size_t len);
int pas_random(void *out,size_t len);

/* GCM 扩展接口额外认证 aad 的 alen 字节，零长度可传 NULL。 */
unsigned char *pas_aes_encode_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len);
unsigned char *pas_aes_decode_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len);
int pas_aes_check_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen);

/* 算法描述只读，可由多个上下文共用。上下文持有密钥副本，用完须 clear。
 * 回调使用 12 字节 nonce，返回 malloc 分配的缓冲区，失败返回 NULL。 */
typedef enum {
    PAS_AES_128_GCM=1,
    PAS_AES_192_GCM,
    PAS_AES_256_GCM
}pas_cipher_type_t;

typedef unsigned char *(*pas_cipher_func_t)(
    const void *data,size_t len,const void *key,size_t key_len,
    const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len
);

typedef struct {
    pas_cipher_type_t type;
    size_t key_len;
    pas_cipher_func_t encode,decode;
}pas_cipher_algorithm_t;

typedef struct {
    const pas_cipher_algorithm_t *algorithm;
    unsigned char key[32];
}pas_cipher_t;

extern const pas_cipher_algorithm_t pas_aes128_gcm,pas_aes192_gcm,pas_aes256_gcm;
int pas_cipher_init(pas_cipher_t *cipher,const pas_cipher_algorithm_t *algorithm,const void *key,size_t len);
void pas_cipher_clear(pas_cipher_t *cipher);
unsigned char *pas_cipher_encode(const pas_cipher_t *cipher,const void *data,size_t len,
    const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len);
unsigned char *pas_cipher_decode(const pas_cipher_t *cipher,const void *data,size_t len,
    const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len);

/* 以下函数成功返回 1，失败返回 0。摘要及密钥输出均为二进制，输出缓冲区与输入分开。 */
int pas_sha256_raw(const void *data,size_t len,unsigned char out[32]);
int pas_hmac_sha1(const void *key,size_t k,const void *data,size_t n,unsigned char out[20]);
int pas_hmac_sha256(const void *key,size_t k,const void *data,size_t n,unsigned char out[32]);

/* TLS 1.2 的 label 不含结尾 NUL。HKDF 使用 SHA-256，Expand 输出最多 8160 字节。 */
int pas_tls12_prf(const void *key,size_t k,const char *label,const void *seed,size_t n,unsigned char *out,size_t len);
int pas_hkdf_extract(const void *salt,size_t slen,const void *ikm,size_t n,unsigned char out[32]);
int pas_hkdf_expand(const unsigned char prk[32],const void *info,size_t n,unsigned char *out,size_t len);

/* TLS 套件将记录密码与握手摘要绑定。仅使用下面两个内置描述。 */
typedef struct pas_tls13_suite_t {
    unsigned id,hash_len;
    const pas_cipher_algorithm_t *cipher;
    int (*hash)(const void *data,size_t n,unsigned char *out);
    int (*hmac)(const void *key,size_t k,const void *data,size_t n,unsigned char *out);
}pas_tls13_suite_t;
extern const pas_tls13_suite_t pas_tls13_aes128_gcm_sha256,pas_tls13_aes256_gcm_sha384;

/* secret、derive_secret 的输出均为 suite->hash_len 字节。基础版固定 SHA-256。 */
int pas_tls13_expand_label_ex(const pas_tls13_suite_t *suite,const unsigned char *secret,
    const char *label,const void *ctx,size_t n,unsigned char *out,size_t len);
int pas_tls13_derive_secret_ex(const pas_tls13_suite_t *suite,const unsigned char *secret,
    const char *label,const void *messages,size_t n,unsigned char *out);

/* label 自动加上 "tls13 "。derive_secret 接收完整握手转录字节并在内部哈希。 */
int pas_tls13_expand_label(const unsigned char secret[32],const char *label,const void *ctx,size_t n,unsigned char *out,size_t len);
int pas_tls13_derive_secret(const unsigned char secret[32],const char *label,const void *messages,size_t n,unsigned char out[32]);

/* TLS 1.3 AES-GCM，每个方向和密钥阶段独立初始化，禁止回退序号。
 * encode/decode 处理含 5 字节头的完整记录，成功递增序号，返回值由调用者
 * free，失败返回 NULL 并应关闭连接。type 为 21、22 或 23。 */
typedef struct {
    pas_cipher_t cipher;
    unsigned char iv[12];
    uint64_t seq;
}pas_tls13_keys_t;
int pas_tls13_keys_ex(pas_tls13_keys_t *keys,const pas_tls13_suite_t *suite,const unsigned char *secret);
int pas_tls13_keys(pas_tls13_keys_t *keys,const unsigned char secret[32]);
unsigned char *pas_tls13_encode(pas_tls13_keys_t *keys,unsigned char type,const void *data,size_t n,size_t *len);
unsigned char *pas_tls13_decode(pas_tls13_keys_t *keys,unsigned char *type,const void *data,size_t n,size_t *len);

/* 历史兼容用 AES-128-CBC，无填充、无认证，n 须为 16 的倍数。 */
int pas_aes128_cbc_encode(const void *data,size_t n,const unsigned char key[16],const unsigned char iv[16],unsigned char *out);
int pas_aes128_cbc_decode(const void *data,size_t n,const unsigned char key[16],const unsigned char iv[16],unsigned char *out);

/* 需要先包含 number.h，并在一个 .c 文件中提供 NUMBER_IMPLEMENTATION。
 * 未包含时不声明也不编译 P-256、ECDH、ECDSA 及 RSA。 */
#ifdef NUMBER_H
#define PASSWD_HAS_P256 1
/* P-256 私钥和共享秘密各 32 字节，公钥为 04 || X || Y。每次握手生成新密钥。 */
int pas_p256_public(const unsigned char priv[32],unsigned char pub[65]);
int pas_p256_keygen(unsigned char priv[32],unsigned char pub[65]);
int pas_p256_ecdh(const unsigned char priv[32],const unsigned char peer[65],unsigned char out[32]);

/* ECDSA 签名使用 TLS 所需的 DER 格式，输入消息在内部进行一次 SHA-256。 */
int pas_ecdsa_sha256_sign(const unsigned char priv[32],const void *data,size_t n,unsigned char sig[72],size_t *len);
int pas_ecdsa_sha256_verify(const unsigned char pub[65],const void *data,size_t n,const unsigned char *sig,size_t len);

/* RSA 模数和私有指数均为 bytes 字节大端，最高模数位置 1。签名使用相同长度。 */
int pas_rsa_pss_sha256_sign(const unsigned char *mod,size_t bytes,uint32_t e,const unsigned char *priv,const void *data,size_t len,unsigned char *sig);
int pas_rsa_pss_sha256_verify(const unsigned char *mod,size_t bytes,uint32_t e,const void *data,size_t len,const unsigned char *sig,size_t slen);
int pas_rsa_pkcs1_sha256_sign(const unsigned char *mod,size_t bytes,uint32_t e,const unsigned char *priv,const void *data,size_t len,unsigned char *sig);
int pas_rsa_pkcs1_sha256_verify(const unsigned char *mod,size_t bytes,uint32_t e,const void *data,size_t len,const unsigned char *sig,size_t slen);

#endif /* NUMBER_H */

#ifdef PASSWD_IMPLEMENTATION


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef PASSWD_DEBUG_OUTPUT
#define pas_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define pas_log_err(...) ((void)0)
#endif

#ifndef DARRAY_H
/* 使用私有名称，避免与其他单头文件的内嵌实现冲突。 */
typedef struct {
    char *arr;
    size_t size,real;
} pas_da_t;

static inline int pas_da_init(pas_da_t *a){
    *a=(pas_da_t){0};
    return 0;
}

static inline int pas_da_clear(pas_da_t *a){
    free(a->arr);
    return pas_da_init(a);
}

static int pas_da_add(size_t tp_size,pas_da_t *a,const void *buf){
    if(a->size+1>=a->real){
        size_t real=a->real*3/2+1;
        if(real>~(size_t)0/tp_size){
            pas_log_err("pas_da_add: capacity overflow\n");
            return 127;
        }
        void *p=realloc(a->arr,real*tp_size);
        if(!p){
            pas_log_err("pas_da_add: realloc %zu bytes failed\n",real*tp_size);
            return 127;
        }
        a->arr=p;
        a->real=real;
    }
    memcpy(a->arr+a->size*tp_size,buf,tp_size);
    a->size++;
    return 0;
}

#define da_init pas_da_init
#define da_add pas_da_add
#define da_clear pas_da_clear
#else
typedef da_generic_t pas_da_t;
#endif

static int pas_buf_add(pas_da_t *a,const char *s,size_t n){
    size_t i;
    for(i=0;i<n;i++){
        if(da_add(sizeof(char),a,&s[i])){
            pas_log_err("pas_buf_add: append failed\n");
            return 127;
        }
    }
    return 0;
}

static char *pas_buf_finish(pas_da_t *a){
    if(pas_buf_add(a,"",1)){
        da_clear(a);
        return NULL;
    }
    return (char *)a->arr;
}

static int pas_hex_val(unsigned char c){
    if(c>='0'&&c<='9'){
        return c-'0';
    }
    if(c>='A'&&c<='F'){
        return c-'A'+10;
    }
    if(c>='a'&&c<='f'){
        return c-'a'+10;
    }
    return -1;
}

static int pas_base64_val(unsigned char c){
    if(c>='A'&&c<='Z'){
        return c-'A';
    }
    if(c>='a'&&c<='z'){
        return c-'a'+26;
    }
    if(c>='0'&&c<='9'){
        return c-'0'+52;
    }
    if(c=='+'){
        return 62;
    }
    if(c=='/'){
        return 63;
    }
    return -1;
}

static int pas_base32_val(unsigned char c){
    if(c>='A'&&c<='Z'){
        return c-'A';
    }
    if(c>='2'&&c<='7'){
        return c-'2'+26;
    }
    return -1;
}

char *pas_hex_encode(const char *s){
    static const char map[]="0123456789ABCDEF";
    pas_da_t r;
    size_t i,n;
    if(!s){
        pas_log_err("pas_hex_encode: input is NULL\n");
        return NULL;
    }
    da_init(&r);
    n=strlen(s);
    for(i=0;i<n;i++){
        char pair[2];
        unsigned char c=(unsigned char)s[i];
        pair[0]=map[c>>4];
        pair[1]=map[c&15];
        if(pas_buf_add(&r,pair,2)){
            da_clear(&r);
            return NULL;
        }
    }
    return pas_buf_finish(&r);
}

char *pas_hex_decode(const char *s){
    pas_da_t r;
    size_t i,n;
    if(!s){
        pas_log_err("pas_hex_decode: input is NULL\n");
        return NULL;
    }
    n=strlen(s);
    if(n%2){
        pas_log_err("pas_hex_decode: odd length\n");
        return NULL;
    }
    da_init(&r);
    for(i=0;i<n;i+=2){
        int hi=pas_hex_val((unsigned char)s[i]);
        int lo=pas_hex_val((unsigned char)s[i+1]);
        if(hi<0||lo<0){
            pas_log_err("pas_hex_decode: invalid hex digit\n");
            da_clear(&r);
            return NULL;
        }
        char c=(char)((hi<<4)|lo);
        if(pas_buf_add(&r,&c,1)){
            da_clear(&r);
            return NULL;
        }
    }
    return pas_buf_finish(&r);
}

char *pas_base32_encode(const char *s){
    static const char map[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    pas_da_t r;
    size_t i,n;
    if(!s){
        pas_log_err("pas_base32_encode: input is NULL\n");
        return NULL;
    }
    da_init(&r);
    n=strlen(s);
    for(i=0;i<n;i+=5){
        char out[8];
        uint64_t v=0;
        size_t chunk=n-i;
        size_t j;
        int bits,chars,extra,o;
        if(chunk>5){
            chunk=5;
        }
        for(j=0;j<chunk;j++){
            v=(v<<8)|(unsigned char)s[i+j];
        }
        bits=(int)(chunk*8);
        chars=bits/5;
        extra=bits%5;
        o=0;
        for(j=0;j<(size_t)chars;j++){
            out[o++]=map[(v>>(bits-5*((int)j+1)))&31];
        }
        if(extra){
            out[o++]=map[(v<<(5-extra))&31];
        }
        while(o<8){
            out[o++]='=';
        }
        if(pas_buf_add(&r,out,(size_t)o)){
            da_clear(&r);
            return NULL;
        }
    }
    return pas_buf_finish(&r);
}

char *pas_base32_decode(const char *s){
    pas_da_t r;
    size_t i,n,pad,len,rem;
    if(!s){
        pas_log_err("pas_base32_decode: input is NULL\n");
        return NULL;
    }
    n=strlen(s);
    pad=0;
    while(pad<n&&s[n-1-pad]=='='){
        pad++;
    }
    if(pad>6){
        pas_log_err("pas_base32_decode: too much padding\n");
        return NULL;
    }
    len=n-pad;
    for(i=0;i<len;i++){
        if(s[i]=='='){
            pas_log_err("pas_base32_decode: '=' in the middle\n");
            return NULL;
        }
    }
    rem=len%8;
    if(rem==1||rem==3||rem==6){
        pas_log_err("pas_base32_decode: invalid length\n");
        return NULL;
    }
    if(pad){
        size_t expect=0;
        if(rem==2){
            expect=6;
        }else if(rem==4){
            expect=4;
        }else if(rem==5){
            expect=3;
        }else if(rem==7){
            expect=1;
        }
        if(!expect||pad!=expect){
            pas_log_err("pas_base32_decode: wrong padding\n");
            return NULL;
        }
    }
    da_init(&r);
    i=0;
    while(i<len){
        uint64_t v=0;
        size_t chunk=len-i;
        size_t j;
        int bits,bytes,extra;
        if(chunk>8){
            chunk=8;
        }
        for(j=0;j<chunk;j++){
            int val=pas_base32_val((unsigned char)s[i+j]);
            if(val<0){
                pas_log_err("pas_base32_decode: invalid digit\n");
                da_clear(&r);
                return NULL;
            }
            v=(v<<5)|(unsigned)val;
        }
        bits=(int)(chunk*5);
        bytes=bits/8;
        extra=bits%8;
        if(extra&&(v&(((uint64_t)1<<extra)-1))){
            pas_log_err("pas_base32_decode: nonzero trailing bits\n");
            da_clear(&r);
            return NULL;
        }
        for(j=0;j<(size_t)bytes;j++){
            char c=(char)(v>>(bits-8*((int)j+1)));
            if(pas_buf_add(&r,&c,1)){
                da_clear(&r);
                return NULL;
            }
        }
        i+=chunk;
    }
    return pas_buf_finish(&r);
}

char *pas_base64_encode_ex(const void *data,size_t size,size_t *out_len){
    const char *s=data;
    static const char map[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    pas_da_t r;
    size_t i,n;
    if(!s||size>(SIZE_MAX-1)/4*3){
        pas_log_err("pas_base64_encode_ex: invalid input\n");
        return NULL;
    }
    da_init(&r);
    n=size;
    for(i=0;i<n;i+=3){
        char out[4];
        uint64_t v=0;
        size_t chunk=n-i;
        if(chunk>3){
            chunk=3;
        }
        v=(uint64_t)(unsigned char)s[i]<<16;
        if(chunk>1){
            v|=(uint64_t)(unsigned char)s[i+1]<<8;
        }
        if(chunk>2){
            v|=(unsigned char)s[i+2];
        }
        out[0]=map[(v>>18)&63];
        out[1]=map[(v>>12)&63];
        out[2]=chunk>1?map[(v>>6)&63]:'=';
        out[3]=chunk>2?map[v&63]:'=';
        if(pas_buf_add(&r,out,4)){
            da_clear(&r);
            return NULL;
        }
    }
    if(out_len){
        *out_len=r.size;
    }
    return pas_buf_finish(&r);
}

char *pas_base64_decode_ex(const void *data,size_t size,size_t *out_len){
    const char *s=data;
    pas_da_t r;
    size_t i,n,pad,len,rem;
    if(!s){
        pas_log_err("pas_base64_decode: input is NULL\n");
        return NULL;
    }
    n=size;
    pad=0;
    while(pad<n&&s[n-1-pad]=='='){
        pad++;
    }
    if(pad>2){
        pas_log_err("pas_base64_decode: too much padding\n");
        return NULL;
    }
    len=n-pad;
    for(i=0;i<len;i++){
        if(s[i]=='='){
            pas_log_err("pas_base64_decode: '=' in the middle\n");
            return NULL;
        }
    }
    rem=len%4;
    if(rem==1){
        pas_log_err("pas_base64_decode: invalid length\n");
        return NULL;
    }
    if(pad){
        size_t expect=0;
        if(rem==2){
            expect=2;
        }else if(rem==3){
            expect=1;
        }
        if(!expect||pad!=expect){
            pas_log_err("pas_base64_decode: wrong padding\n");
            return NULL;
        }
    }
    da_init(&r);
    i=0;
    while(i<len){
        uint64_t v=0;
        size_t chunk=len-i;
        size_t j;
        int bits,bytes,extra;
        if(chunk>4){
            chunk=4;
        }
        for(j=0;j<chunk;j++){
            int val=pas_base64_val((unsigned char)s[i+j]);
            if(val<0){
                pas_log_err("pas_base64_decode: invalid digit\n");
                da_clear(&r);
                return NULL;
            }
            v=(v<<6)|(unsigned)val;
        }
        bits=(int)(chunk*6);
        bytes=bits/8;
        extra=bits%8;
        if(extra&&(v&(((uint64_t)1<<extra)-1))){
            pas_log_err("pas_base64_decode: nonzero trailing bits\n");
            da_clear(&r);
            return NULL;
        }
        for(j=0;j<(size_t)bytes;j++){
            char c=(char)(v>>(bits-8*((int)j+1)));
            if(pas_buf_add(&r,&c,1)){
                da_clear(&r);
                return NULL;
            }
        }
        i+=chunk;
    }
    if(out_len){
        *out_len=r.size;
    }
    return pas_buf_finish(&r);
}

static const uint64_t pas_sha_k[]={
    0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,0x06ca6351e003826fULL,0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,
    0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,
    0xca273eceea26619cULL,0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
    0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL
};

static const uint64_t pas_sha_iv[]={
    0x6a09e667f3bcc908ULL,0xbb67ae8584caa73bULL,0x3c6ef372fe94f82bULL,0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL,0x9b05688c2b3e6c1fULL,0x1f83d9abfb41bd6bULL,0x5be0cd19137e2179ULL,
    0xcbbb9d5dc1059ed8ULL,0x629a292a367cd507ULL,0x9159015a3070dd17ULL,0x152fecd8f70e5939ULL,
    0x67332667ffc00b31ULL,0x8eb44a8768581511ULL,0xdb0c2e0d64f98fa7ULL,0x47b5481dbefa4fa4ULL
};

static const uint32_t pas_md5_k[]={
    0xd76aa478U,0xe8c7b756U,0x242070dbU,0xc1bdceeeU,0xf57c0fafU,0x4787c62aU,
    0xa8304613U,0xfd469501U,0x698098d8U,0x8b44f7afU,0xffff5bb1U,0x895cd7beU,
    0x6b901122U,0xfd987193U,0xa679438eU,0x49b40821U,0xf61e2562U,0xc040b340U,
    0x265e5a51U,0xe9b6c7aaU,0xd62f105dU,0x02441453U,0xd8a1e681U,0xe7d3fbc8U,
    0x21e1cde6U,0xc33707d6U,0xf4d50d87U,0x455a14edU,0xa9e3e905U,0xfcefa3f8U,
    0x676f02d9U,0x8d2a4c8aU,0xfffa3942U,0x8771f681U,0x6d9d6122U,0xfde5380cU,
    0xa4beea44U,0x4bdecfa9U,0xf6bb4b60U,0xbebfbc70U,0x289b7ec6U,0xeaa127faU,
    0xd4ef3085U,0x04881d05U,0xd9d4d039U,0xe6db99e5U,0x1fa27cf8U,0xc4ac5665U,
    0xf4292244U,0x432aff97U,0xab9423a7U,0xfc93a039U,0x655b59c3U,0x8f0ccc92U,
    0xffeff47dU,0x85845dd1U,0x6fa87e4fU,0xfe2ce6e0U,0xa3014314U,0x4e0811a1U,
    0xf7537e82U,0xbd3af235U,0x2ad7d2bbU,0xeb86d391U
};

static uint64_t pas_rot(uint64_t x,unsigned n,unsigned w){
    return ((x>>n)|(x<<(w-n)))&(w==32?UINT32_MAX:UINT64_MAX);
}

static void pas_sha_block(uint64_t *h,const unsigned char *p,unsigned w){
    uint64_t m[80]={0},a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],t=h[7];
    uint64_t mask=w==32?UINT32_MAX:UINT64_MAX;
    for(unsigned i=0;i<(w==32?64U:80U);i++){
        uint64_t x,y;
        if(i<16){
            for(unsigned j=0;j<w/8;j++){
                m[i]=(m[i]<<8)|*p++;
            }
        }else{
            x=m[i-15];
            y=m[i-2];
            x=pas_rot(x,w==32?7:1,w)^pas_rot(x,w==32?18:8,w)^(x>>(w==32?3:7));
            y=pas_rot(y,w==32?17:19,w)^pas_rot(y,w==32?19:61,w)^(y>>(w==32?10:6));
            m[i]=(m[i-16]+x+m[i-7]+y)&mask;
        }
        x=pas_rot(e,w==32?6:14,w)^pas_rot(e,w==32?11:18,w)^pas_rot(e,w==32?25:41,w);
        y=pas_rot(a,w==32?2:28,w)^pas_rot(a,w==32?13:34,w)^pas_rot(a,w==32?22:39,w);
        x+=t+((e&f)^(~e&g))+(pas_sha_k[i]>>(64-w))+m[i];
        y+=(a&b)^(a&c)^(b&c);
        t=g;
        g=f;
        f=e;
        e=(d+x)&mask;
        d=c;
        c=b;
        b=a;
        a=(x+y)&mask;
    }
    uint64_t v[]={a,b,c,d,e,f,g,t};
    for(unsigned i=0;i<8;i++){
        h[i]=(h[i]+v[i])&mask;
    }
}

static void pas_sha1_block(uint64_t *h,const unsigned char *p){
    uint32_t m[80]={0},a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
    static const uint32_t k[]={0x5a827999,0x6ed9eba1,0x8f1bbcdc,0xca62c1d6};
    for(unsigned i=0;i<80;i++){
        if(i<16){
            for(unsigned j=0;j<4;j++){
                m[i]=(m[i]<<8)|*p++;
            }
        }else{
            m[i]=pas_rot(m[i-3]^m[i-8]^m[i-14]^m[i-16],31,32);
        }
        uint32_t f=b^c^d;
        if(i<20){
            f=(b&c)|(~b&d);
        }else if(i>=40&&i<60){
            f=(b&c)|(b&d)|(c&d);
        }
        uint32_t t=pas_rot(a,27,32)+f+e+k[i/20]+m[i];
        e=d;
        d=c;
        c=pas_rot(b,2,32);
        b=a;
        a=t;
    }
    h[0]=(uint32_t)(h[0]+a);
    h[1]=(uint32_t)(h[1]+b);
    h[2]=(uint32_t)(h[2]+c);
    h[3]=(uint32_t)(h[3]+d);
    h[4]=(uint32_t)(h[4]+e);
}

static void pas_md5_block(uint64_t *h,const unsigned char *p){
    static const unsigned r[]={7,12,17,22,5,9,14,20,4,11,16,23,6,10,15,21};
    uint32_t m[16]={0},a=h[0],b=h[1],c=h[2],d=h[3];
    for(unsigned i=0;i<64;i++){
        m[i/4]|=(uint32_t)p[i]<<(8*(i%4));
    }
    for(unsigned i=0;i<64;i++){
        unsigned j=i;
        uint32_t f=(b&c)|(~b&d);
        if(i>=48){
            f=c^(b|~d);
            j=7*i;
        }else if(i>=32){
            f=b^c^d;
            j=3*i+5;
        }else if(i>=16){
            f=(d&b)|(~d&c);
            j=5*i+1;
        }
        uint32_t t=a+f+pas_md5_k[i]+m[j%16];
        a=d;
        d=c;
        c=b;
        b+=pas_rot(t,32-r[i/16*4+i%4],32);
    }
    h[0]=(uint32_t)(h[0]+a);
    h[1]=(uint32_t)(h[1]+b);
    h[2]=(uint32_t)(h[2]+c);
    h[3]=(uint32_t)(h[3]+d);
}

static void pas_hash_block(uint64_t *h,const unsigned char *p,unsigned size){
    if(size==16){
        pas_md5_block(h,p);
    }else if(size==20){
        pas_sha1_block(h,p);
    }else{
        pas_sha_block(h,p,size>32?64:32);
    }
}

static int pas_raw_digest(const void *data,size_t len,unsigned size,unsigned char *out){
    uint64_t h[8]={0x67452301,0xefcdab89,0x98badcfe,0x10325476,0xc3d2e1f0};
    unsigned char pad[256]={0};
    const unsigned char *p=data;
    unsigned word=size>32?8:4,block=word*16;
    if(!p||(word==4&&len>UINT64_MAX/8)){
        pas_log_err("pas_digest: invalid input\n");
        return 0;
    }
    if(size>20){
        for(unsigned i=0;i<8;i++){
            uint64_t v=pas_sha_iv[i+(size==28||size==48?8:0)];
            h[i]=size==28?(uint32_t)v:v>>(64-word*8);
        }
    }
    uint64_t bits=(uint64_t)len<<3,high=(uint64_t)len>>61;
    while(len>=block){
        pas_hash_block(h,p,size);
        len-=block;
        p+=block;
    }
    memcpy(pad,p,len);
    pad[len]=128;
    unsigned total=len>=block-2*word?2*block:block;
    for(unsigned i=0;i<8;i++){
        pad[size==16?total-8+i:total-1-i]=(unsigned char)(bits>>(8*i));
        if(word==8){
            pad[total-9-i]=(unsigned char)(high>>(8*i));
        }
    }
    for(unsigned i=0;i<total;i+=block){
        pas_hash_block(h,pad+i,size);
    }
    for(unsigned i=0;i<size;i++){
        unsigned j=size==16?i%word:word-1-i%word;
        unsigned char v=(unsigned char)(h[i/word]>>(8*j));
        out[i]=v;
    }
    return 1;
}

static char *pas_digest(const void *data,size_t len,unsigned size){
    static const char hex[]="0123456789abcdef";
    unsigned char raw[64];
    if(!pas_raw_digest(data,len,size,raw)){
        return NULL;
    }
    char *out=malloc(2*size+1);
    if(!out){
        pas_log_err("pas_digest: malloc failed\n");
        return NULL;
    }
    for(unsigned i=0;i<size;i++){
        unsigned char v=raw[i];
        out[2*i]=hex[v>>4];
        out[2*i+1]=hex[v&15];
    }
    out[2*size]=0;
    return out;
}

static int pas_digest_check(const void *data,size_t len,const char *expected,unsigned size){
    if(!expected||strlen(expected)!=2*size){
        pas_log_err("pas_digest_check: invalid digest\n");
        return 0;
    }
    char *s=pas_digest(data,len,size);
    if(!s){
        return 0;
    }
    int ok=1;
    for(unsigned i=0;i<2*size;i++){
        ok&=pas_hex_val(s[i])==pas_hex_val(expected[i]);
    }
    free(s);
    return ok;
}

static uint64_t pas_crc(const void *data,size_t len,unsigned width,uint64_t poly){
    const unsigned char *p=data;
    uint64_t top=UINT64_C(1)<<(width-1),mask=top+(top-1);
    uint64_t v=width==64?0:mask;
    if(!p){
        pas_log_err("pas_crc: NULL input\n");
        return 0;
    }
    for(size_t i=0;i<len;i++){
        for(unsigned j=0;j<8;j++){
            unsigned bit=(p[i]>>(width==32?j:7-j))&1;
            v=(v<<1)^(((v&top)!=0)^bit?poly:0);
        }
    }
    if(width==32){
        uint32_t r=0;
        for(unsigned i=0;i<32;i++){
            r=(r<<1)|((v>>i)&1);
        }
        return ~r;
    }
    return v&mask;
}

char *pas_base64url_encode_ex(const void *data,size_t len,size_t *out_len){
    size_t n;
    char *s=pas_base64_encode_ex(data,len,&n);
    if(!s){
        return NULL;
    }
    while(n&&s[n-1]=='='){
        s[--n]=0;
    }
    for(size_t i=0;i<n;i++){
        s[i]=s[i]=='+'?'-':s[i]=='/'?'_':s[i];
    }
    if(out_len){
        *out_len=n;
    }
    return s;
}

char *pas_base64url_decode_ex(const void *data,size_t len,size_t *out_len){
    const char *s=data;
    char *tmp=s&&len<SIZE_MAX?malloc(len+1):NULL;
    if(!tmp){
        pas_log_err("pas_base64url_decode_ex: invalid input or malloc failed\n");
        return NULL;
    }
    for(size_t i=0;i<len;i++){
        if(s[i]=='+'||s[i]=='/'){
            pas_log_err("pas_base64url_decode_ex: invalid character\n");
            free(tmp);
            return NULL;
        }
        tmp[i]=s[i]=='-'?'+':s[i]=='_'?'/':s[i];
    }
    char *out=pas_base64_decode_ex(tmp,len,out_len);
    free(tmp);
    return out;
}

static int pas_unreserved(unsigned char c){
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||
        c=='-'||c=='.'||c=='_'||c=='~';
}

char *pas_url_encode_ex(const void *data,size_t len,size_t *out_len){
    static const char hex[]="0123456789ABCDEF";
    const unsigned char *p=data;
    char *out=p&&len<=(SIZE_MAX-1)/3?malloc(3*len+1):NULL;
    if(!out){
        pas_log_err("pas_url_encode_ex: invalid input or malloc failed\n");
        return NULL;
    }
    size_t n=0;
    for(size_t i=0;i<len;i++){
        if(pas_unreserved(p[i])){
            out[n++]=(char)p[i];
        }else{
            out[n++]='%';
            out[n++]=hex[p[i]>>4];
            out[n++]=hex[p[i]&15];
        }
    }
    out[n]=0;
    if(out_len){
        *out_len=n;
    }
    return out;
}

char *pas_url_decode_ex(const void *data,size_t len,size_t *out_len){
    const char *p=data;
    char *out=p&&len<SIZE_MAX?malloc(len+1):NULL;
    if(!out){
        pas_log_err("pas_url_decode_ex: invalid input or malloc failed\n");
        return NULL;
    }
    size_t n=0;
    for(size_t i=0;i<len;i++){
        if(p[i]=='%'){
            if(len-i<3||pas_hex_val(p[i+1])<0||pas_hex_val(p[i+2])<0){
                pas_log_err("pas_url_decode_ex: invalid escape\n");
                free(out);
                return NULL;
            }
            out[n++]=(char)(pas_hex_val(p[i+1])*16+pas_hex_val(p[i+2]));
            i+=2;
        }else{
            out[n++]=p[i];
        }
    }
    out[n]=0;
    if(out_len){
        *out_len=n;
    }
    return out;
}

static int pas_label_valid(const char *s){
    int sep=1;
    if(!s){
        return 0;
    }
    while(*s){
        int next=*s==' '||*s=='-';
        if(*s<32||*s>126||(sep&&next)){
            return 0;
        }
        sep=next;
        s++;
    }
    return !sep;
}

char *pas_pem_encode_ex(const void *data,size_t len,const char *label,size_t *out_len){
    if(!pas_label_valid(label)){
        pas_log_err("pas_pem_encode_ex: invalid label\n");
        return NULL;
    }
    size_t n;
    char *s=pas_base64_encode_ex(data,len,&n);
    if(!s){
        return NULL;
    }
    pas_da_t r;
    da_init(&r);
    if(pas_buf_add(&r,"-----BEGIN ",11)||pas_buf_add(&r,label,strlen(label))||
        pas_buf_add(&r,"-----\n",6)){
        goto fail;
    }
    for(size_t i=0;i<n;i+=64){
        if(pas_buf_add(&r,s+i,n-i<64?n-i:64)||pas_buf_add(&r,"\n",1)){
            goto fail;
        }
    }
    if(pas_buf_add(&r,"-----END ",9)||pas_buf_add(&r,label,strlen(label))||
        pas_buf_add(&r,"-----\n",6)){
        goto fail;
    }
    free(s);
    if(out_len){
        *out_len=r.size;
    }
    return pas_buf_finish(&r);
fail:
    free(s);
    da_clear(&r);
    return NULL;
}

char *pas_pem_decode_ex(const void *data,size_t len,const char *label,size_t *out_len){
    const char *s=data;
    if(!s||!pas_label_valid(label)){
        pas_log_err("pas_pem_decode_ex: invalid input\n");
        return NULL;
    }
    size_t k=strlen(label);
    while(len&&(s[len-1]=='\n'||s[len-1]=='\r')){
        len--;
    }
    if(len<31||k>(len-31)/2||memcmp(s,"-----BEGIN ",11)||memcmp(s+11,label,k)||
        memcmp(s+11+k,"-----",5)||memcmp(s+len-14-k,"-----END ",9)||
        memcmp(s+len-5-k,label,k)||memcmp(s+len-5,"-----",5)){
        pas_log_err("pas_pem_decode_ex: invalid boundary\n");
        return NULL;
    }
    size_t pos=16+k,end=len-14-k,n=0;
    if(s[pos]=='\r'){
        pos++;
    }
    if(pos>=end||s[pos++]!='\n'||s[end-1]!='\n'){
        pas_log_err("pas_pem_decode_ex: invalid line break\n");
        return NULL;
    }
    char *tmp=malloc(end-pos+1);
    if(!tmp){
        pas_log_err("pas_pem_decode_ex: malloc failed\n");
        return NULL;
    }
    for(;pos<end;pos++){
        if(s[pos]!='\r'&&s[pos]!='\n'){
            tmp[n++]=s[pos];
        }
    }
    char *out=pas_base64_decode_ex(tmp,n,out_len);
    free(tmp);
    return out;
}

#include <time.h>
#if defined(__linux__)
#include <sys/random.h>
#include <errno.h>
#elif defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#endif
#if defined(__RDSEED__) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#include <cpuid.h>
#endif

int pas_random_secure(void *out,size_t len){
    unsigned char *p=out;
    if(!p){
        pas_log_err("pas_random_secure: NULL buffer\n");
        return 0;
    }
#if defined(__RDSEED__) && (defined(__GNUC__) || defined(__clang__))
    unsigned a,b,c,d;
    if(__get_cpuid_count(7,0,&a,&b,&c,&d)&&(b&bit_RDSEED)){
        while(len){
            unsigned v;
            if(!_rdseed32_step(&v)){
                break;
            }
            size_t n=len<sizeof v?len:sizeof v;
            memcpy(p,&v,n);
            p+=n;
            len-=n;
        }
    }
#endif
    if(!len){
        return 1;
    }
#if defined(__linux__)
    while(len){
        ssize_t n=getrandom(p,len>256?256:len,0);
        if(n<0&&errno==EINTR){
            continue;
        }
        if(n<=0){
            break;
        }
        p+=n;
        len-=(size_t)n;
    }
    if(!len){
        return 1;
    }
#endif
#if defined(_WIN32)
    while(len){
        ULONG n=len>65536?65536:(ULONG)len;
        if(BCryptGenRandom(NULL,p,n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0){
            pas_log_err("pas_random_secure: BCryptGenRandom failed\n");
            return 0;
        }
        p+=n;
        len-=n;
    }
    return 1;
#elif defined(__unix__) || defined(__APPLE__) || defined(__linux__)
    FILE *f=fopen("/dev/urandom","rb");
    if(f){
        size_t n=fread(p,1,len,f);
        fclose(f);
        if(n==len){
            return 1;
        }
    }
#endif
    pas_log_err("pas_random_secure: no secure source\n");
    return 0;
}

int pas_random(void *out,size_t len){
    if(!out){
        pas_log_err("pas_random: NULL buffer\n");
        return 0;
    }
    if(pas_random_secure(out,len)){
        return 1;
    }
    /* 仅供非安全用途，不修改进程共享的 rand 状态。 */
    uint64_t x=(uint64_t)time(NULL)^(uint64_t)clock();
    unsigned char *p=out;
    for(size_t i=0;i<len;i++){
        x=x*UINT64_C(6364136223846793005)+1;
        p[i]=(unsigned char)(x>>56);
    }
    pas_log_err("pas_random: weak time fallback\n");
    return -1;
}

/* 避免用密钥相关字节索引 S 盒。 */
static unsigned pas_xtime(unsigned x){
    return ((x<<1)&255)^(0x1bU&-(x>>7));
}

static unsigned pas_gf_mul(unsigned a,unsigned b){
    unsigned v=0;
    for(unsigned i=0;i<8;i++){
        v^=a&-(b&1);
        a=pas_xtime(a);
        b>>=1;
    }
    return v;
}

static unsigned char pas_sbox(unsigned x){
    unsigned v=1;
    for(unsigned i=0;i<7;i++){
        x=pas_gf_mul(x,x);
        v=pas_gf_mul(v,x);
    }
    unsigned y=v*257;
    return (unsigned char)(v^(y>>7)^(y>>6)^(y>>5)^(y>>4)^0x63);
}

typedef struct {
    unsigned char keys[240];
    size_t rounds;
}pas_aes_t;

static void pas_expand(pas_aes_t *ctx,const void *key,size_t n){
    unsigned char *k=ctx->keys;
    unsigned rc=1;
    memcpy(k,key,n);
    ctx->rounds=n/4+6;
    for(size_t i=n;i<16*(ctx->rounds+1);i+=4){
        unsigned char t[4];
        memcpy(t,k+i-4,4);
        if(i%n==0){
            unsigned char first=t[0];
            t[0]=pas_sbox(t[1])^rc;
            t[1]=pas_sbox(t[2]);
            t[2]=pas_sbox(t[3]);
            t[3]=pas_sbox(first);
            rc=pas_xtime(rc);
        }else if(n==32&&i%n==16){
            for(unsigned j=0;j<4;j++){
                t[j]=pas_sbox(t[j]);
            }
        }
        for(unsigned j=0;j<4;j++){
            k[i+j]=k[i+j-n]^t[j];
        }
    }
}

static void pas_aes_block(const pas_aes_t *ctx,unsigned char *s){
    for(unsigned i=0;i<16;i++){
        s[i]^=ctx->keys[i];
    }
    for(size_t r=1;r<=ctx->rounds;r++){
        unsigned char t[16];
        for(unsigned i=0;i<16;i++){
            t[i]=pas_sbox(s[(i+4*(i%4))%16]);
        }
        for(unsigned i=0;i<16;i++){
            unsigned j=i&12;
            unsigned v=t[i]^ctx->keys[16*r+i];
            if(r<ctx->rounds){
                v^=t[j]^t[j+1]^t[j+2]^t[j+3];
                v^=pas_xtime(t[i]^t[j+(i+1)%4]);
            }
            s[i]=(unsigned char)v;
        }
    }
}

static void pas_ghash(unsigned char *y,const unsigned char *h,const unsigned char *p,size_t n){
    unsigned char z[16]={0},v[16];
    memcpy(v,h,16);
    for(size_t i=0;i<n;i++){
        y[i]^=p[i];
    }
    for(unsigned i=0;i<128;i++){
        unsigned mask=0U-((y[i/8]>>(7-i%8))&1U);
        unsigned carry=0;
        for(unsigned j=0;j<16;j++){
            z[j]^=v[j]&mask;
            unsigned next=v[j]&1;
            v[j]=(v[j]>>1)|(carry<<7);
            carry=next;
        }
        v[0]^=0xe1U&-carry;
    }
    memcpy(y,z,16);
}

/* AAD 与密文分别补齐到块边界，最后追加两个大端位长。 */
static void pas_tag(const pas_aes_t *ctx,const unsigned char *p,size_t n,unsigned char *tag,const unsigned char *aad,size_t alen){
    unsigned char h[16]={0},y[16]={0},bits[16]={0};
    pas_aes_block(ctx,h);
    pas_aes_block(ctx,tag);
    for(size_t i=0;i<alen;){
        size_t chunk=alen-i<16?alen-i:16;
        pas_ghash(y,h,aad+i,chunk);
        i+=chunk;
    }
    for(size_t i=0;i<n;){
        size_t chunk=n-i<16?n-i:16;
        pas_ghash(y,h,p+i,chunk);
        i+=chunk;
    }
    for(unsigned i=0;i<8;i++){
        bits[7-i]=(unsigned char)(((uint64_t)alen*8)>>(8*i));
        bits[15-i]=(unsigned char)(((uint64_t)n*8)>>(8*i));
    }
    pas_ghash(y,h,bits,16);
    for(unsigned i=0;i<16;i++){
        tag[i]^=y[i];
    }
}

static void pas_wipe(void *p,size_t n){
    volatile unsigned char *s=p;
    while(n--){
        *s++=0;
    }
}

static unsigned char *pas_gcm(const void *data,size_t len,const void *key,size_t k,
    const unsigned char *nonce,size_t *out_len,int mode,const void *aad,size_t alen){
    static unsigned char pas_verified;
    const unsigned char *p=data;
    if((alen&&!aad)||alen>UINT64_MAX/8||!p||!key||!nonce||(k!=16&&k!=24&&k!=32)||(mode&&len<16)||
        (!mode&&len>SIZE_MAX-16)){
        pas_log_err("pas_gcm: invalid arguments\n");
        return NULL;
    }
    size_t n=mode?len-16:len;
    if(n>UINT64_C(68719476704)){
        pas_log_err("pas_gcm: counter limit\n");
        return NULL;
    }
    pas_aes_t ctx;
    unsigned char tag[16]={0};
    memcpy(tag,nonce,12);
    tag[15]=1;
    pas_expand(&ctx,key,k);
    if(mode){
        pas_tag(&ctx,p,n,tag,aad,alen);
        unsigned diff=0;
        for(unsigned i=0;i<16;i++){
            diff|=tag[i]^p[n+i];
        }
        if(diff){
            pas_wipe(&ctx,sizeof ctx);
            pas_log_err("pas_gcm: authentication failed\n");
            return NULL;
        }
        if(mode==2){
            pas_wipe(&ctx,sizeof ctx);
            return &pas_verified;
        }
    }
    size_t size=mode?n:n+16;
    unsigned char *out=malloc(size?size:1);
    if(!out){
        pas_wipe(&ctx,sizeof ctx);
        pas_log_err("pas_gcm: malloc failed\n");
        return NULL;
    }
    uint32_t counter=2;
    for(size_t i=0;i<n;){
        unsigned char stream[16];
        memcpy(stream,nonce,12);
        for(unsigned j=0;j<4;j++){
            stream[15-j]=(unsigned char)(counter>>(8*j));
        }
        pas_aes_block(&ctx,stream);
        for(unsigned j=0;j<16&&i<n;j++,i++){
            out[i]=p[i]^stream[j];
        }
        pas_wipe(stream,16);
        counter++;
    }
    if(!mode){
        pas_tag(&ctx,out,n,tag,aad,alen);
        memcpy(out+n,tag,16);
    }
    pas_wipe(&ctx,sizeof ctx);
    if(out_len){
        *out_len=size;
    }
    return out;
}

char *pas_base64_encode(const char *s){
    return pas_base64_encode_ex(s,s?strlen(s):0,NULL);
}

char *pas_base64_decode(const char *s){
    return pas_base64_decode_ex(s,s?strlen(s):0,NULL);
}

char *pas_base64url_encode(const char *s){
    return pas_base64url_encode_ex(s,s?strlen(s):0,NULL);
}

char *pas_base64url_decode(const char *s){
    return pas_base64url_decode_ex(s,s?strlen(s):0,NULL);
}

char *pas_url_encode(const char *s){
    return pas_url_encode_ex(s,s?strlen(s):0,NULL);
}

char *pas_url_decode(const char *s){
    return pas_url_decode_ex(s,s?strlen(s):0,NULL);
}

char *pas_pem_encode(const char *s,const char *label){
    return pas_pem_encode_ex(s,s?strlen(s):0,label,NULL);
}

char *pas_pem_decode(const char *s,const char *label){
    return pas_pem_decode_ex(s,s?strlen(s):0,label,NULL);
}

char *pas_md5(const void *data,size_t len){
    return pas_digest(data,len,16);
}

int pas_md5_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,16);
}

char *pas_sha1(const void *data,size_t len){
    return pas_digest(data,len,20);
}

int pas_sha1_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,20);
}

char *pas_sha224(const void *data,size_t len){
    return pas_digest(data,len,28);
}

int pas_sha224_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,28);
}

char *pas_sha256(const void *data,size_t len){
    return pas_digest(data,len,32);
}

int pas_sha256_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,32);
}

char *pas_sha384(const void *data,size_t len){
    return pas_digest(data,len,48);
}

int pas_sha384_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,48);
}

char *pas_sha512(const void *data,size_t len){
    return pas_digest(data,len,64);
}

int pas_sha512_check(const void *data,size_t len,const char *expected){
    return pas_digest_check(data,len,expected,64);
}

uint16_t pas_crc16(const void *data,size_t len){
    return (uint16_t)pas_crc(data,len,16,UINT64_C(0x1021));
}

int pas_crc16_check(const void *data,size_t len,uint16_t expected){
    return data&&pas_crc16(data,len)==expected;
}

uint32_t pas_crc32(const void *data,size_t len){
    return (uint32_t)pas_crc(data,len,32,UINT64_C(0x04c11db7));
}

int pas_crc32_check(const void *data,size_t len,uint32_t expected){
    return data&&pas_crc32(data,len)==expected;
}

uint32_t pas_crc32c(const void *data,size_t len){
    return (uint32_t)pas_crc(data,len,32,UINT64_C(0x1edc6f41));
}

int pas_crc32c_check(const void *data,size_t len,uint32_t expected){
    return data&&pas_crc32c(data,len)==expected;
}

uint64_t pas_crc64(const void *data,size_t len){
    return (uint64_t)pas_crc(data,len,64,UINT64_C(0x42f0e1eba9ea3693));
}

int pas_crc64_check(const void *data,size_t len,uint64_t expected){
    return data&&pas_crc64(data,len)==expected;
}

unsigned char *pas_aes_encode(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],size_t *out_len){
    return pas_aes_encode_ex(data,len,key,key_len,nonce,NULL,0,out_len);
}

unsigned char *pas_aes_encode_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len){
    return pas_gcm(data,len,key,key_len,nonce,out_len,0,aad,alen);
}

unsigned char *pas_aes_decode(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],size_t *out_len){
    return pas_aes_decode_ex(data,len,key,key_len,nonce,NULL,0,out_len);
}

unsigned char *pas_aes_decode_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len){
    return pas_gcm(data,len,key,key_len,nonce,out_len,1,aad,alen);
}

int pas_aes_check(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12]){
    return pas_aes_check_ex(data,len,key,key_len,nonce,NULL,0);
}

int pas_aes_check_ex(const void *data,size_t len,const void *key,size_t key_len,const unsigned char nonce[12],const void *aad,size_t alen){
    return pas_gcm(data,len,key,key_len,nonce,NULL,2,aad,alen)!=NULL;
}

const pas_cipher_algorithm_t pas_aes128_gcm={PAS_AES_128_GCM,16,pas_aes_encode_ex,pas_aes_decode_ex};
const pas_cipher_algorithm_t pas_aes192_gcm={PAS_AES_192_GCM,24,pas_aes_encode_ex,pas_aes_decode_ex};
const pas_cipher_algorithm_t pas_aes256_gcm={PAS_AES_256_GCM,32,pas_aes_encode_ex,pas_aes_decode_ex};

void pas_cipher_clear(pas_cipher_t *cipher){
    if(!cipher){
        pas_log_err("pas_cipher_clear: NULL context\n");
        return;
    }
    pas_wipe(cipher->key,sizeof(cipher->key));
    cipher->algorithm=NULL;
}

int pas_cipher_init(pas_cipher_t *cipher,const pas_cipher_algorithm_t *algorithm,const void *key,size_t len){
    if(!cipher||!algorithm||!algorithm->encode||!algorithm->decode||!key||
        !len||len>sizeof(cipher->key)||len!=algorithm->key_len){
        pas_log_err("pas_cipher_init: invalid algorithm or key\n");
        return 0;
    }
    memmove(cipher->key,key,len);
    pas_wipe(cipher->key+len,sizeof(cipher->key)-len);
    cipher->algorithm=algorithm;
    return 1;
}

unsigned char *pas_cipher_encode(const pas_cipher_t *cipher,const void *data,size_t len,
    const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len){
    if(!cipher||!cipher->algorithm||!cipher->algorithm->encode||cipher->algorithm->key_len>sizeof(cipher->key)){
        pas_log_err("pas_cipher_encode: invalid context\n");
        return NULL;
    }
    return cipher->algorithm->encode(data,len,cipher->key,cipher->algorithm->key_len,nonce,aad,alen,out_len);
}

unsigned char *pas_cipher_decode(const pas_cipher_t *cipher,const void *data,size_t len,
    const unsigned char nonce[12],const void *aad,size_t alen,size_t *out_len){
    if(!cipher||!cipher->algorithm||!cipher->algorithm->decode||cipher->algorithm->key_len>sizeof(cipher->key)){
        pas_log_err("pas_cipher_decode: invalid context\n");
        return NULL;
    }
    return cipher->algorithm->decode(data,len,cipher->key,cipher->algorithm->key_len,nonce,aad,alen,out_len);
}

int pas_base64url_check(const void *data,size_t len){
    char *out=pas_base64url_decode_ex(data,len,NULL);
    if(!out){
        return 0;
    }
    free(out);
    return 1;
}

int pas_url_check(const void *data,size_t len){
    char *out=pas_url_decode_ex(data,len,NULL);
    if(!out){
        return 0;
    }
    free(out);
    return 1;
}

int pas_pem_check(const void *data,size_t len,const char *label){
    char *out=pas_pem_decode_ex(data,len,label,NULL);
    if(!out){
        return 0;
    }
    free(out);
    return 1;
}

int pas_sha256_raw(const void *data,size_t len,unsigned char out[32]){
    if(!out){
        pas_log_err("pas_sha256_raw: NULL output\n");
        return 0;
    }
    return pas_raw_digest(data,len,32,out);
}

static int pas_hmac(const void *key,size_t k,const void *data,size_t n,unsigned char *out,unsigned size){
    unsigned width=size==48?128:64;
    unsigned char block[128]={0},outer[176];
    if((!key&&k)||(!data&&n)||!out||n>SIZE_MAX-width||n>UINT64_MAX/8-width){
        pas_log_err("pas_hmac: invalid input\n");
        return 0;
    }
    if(k>width){
        if(!pas_raw_digest(key,k,size,block)){
            return 0;
        }
    }else if(k){
        memcpy(block,key,k);
    }
    unsigned char *inner=malloc(width+n);
    if(!inner){
        pas_wipe(block,sizeof block);
        pas_log_err("pas_hmac: allocation failed\n");
        return 0;
    }
    for(unsigned i=0;i<width;i++){
        inner[i]=block[i]^0x36;
        outer[i]=block[i]^0x5c;
    }
    if(n){
        memcpy(inner+width,data,n);
    }
    int ok=pas_raw_digest(inner,width+n,size,outer+width)&&pas_raw_digest(outer,width+size,size,out);
    pas_wipe(block,sizeof block);
    pas_wipe(outer,sizeof outer);
    pas_wipe(inner,width+n);
    free(inner);
    return ok;
}

int pas_hmac_sha1(const void *key,size_t k,const void *data,size_t n,unsigned char out[20]){
    return pas_hmac(key,k,data,n,out,20);
}

int pas_hmac_sha256(const void *key,size_t k,const void *data,size_t n,unsigned char out[32]){
    return pas_hmac(key,k,data,n,out,32);
}

int pas_tls12_prf(const void *key,size_t k,const char *label,const void *seed,size_t n,unsigned char *out,size_t len){
    if(!label||!out||(!seed&&n)||n>SIZE_MAX-32||strlen(label)>SIZE_MAX-32-n){
        pas_log_err("pas_tls12_prf: invalid input\n");
        return 0;
    }
    size_t l=strlen(label);
    unsigned char *buf=malloc(32+l+n),v[32];
    if(!buf){
        pas_log_err("pas_tls12_prf: allocation failed\n");
        return 0;
    }
    memcpy(buf+32,label,l);
    if(n){
        memcpy(buf+32+l,seed,n);
    }
    int ok=pas_hmac_sha256(key,k,buf+32,l+n,buf);
    while(ok&&len){
        size_t take=len<32?len:32;
        ok=pas_hmac_sha256(key,k,buf,32+l+n,v);
        if(!ok){
            break;
        }
        memcpy(out,v,take);
        len-=take;
        out+=take;
        if(len){
            ok=pas_hmac_sha256(key,k,buf,32,buf);
        }
    }
    pas_wipe(buf,32+l+n);
    pas_wipe(v,32);
    free(buf);
    return ok;
}

int pas_hkdf_extract(const void *salt,size_t slen,const void *ikm,size_t n,unsigned char out[32]){
    return pas_hmac_sha256(salt,slen,ikm,n,out);
}

static int pas_tls_sha384(const void *data,size_t len,unsigned char *out){
    if(!out){
        pas_log_err("pas_tls_sha384: NULL output\n");
        return 0;
    }
    return pas_raw_digest(data,len,48,out);
}

static int pas_tls_hmac384(const void *key,size_t k,const void *data,size_t n,unsigned char *out){
    return pas_hmac(key,k,data,n,out,48);
}

const pas_tls13_suite_t pas_tls13_aes128_gcm_sha256={
    0x1301,32,&pas_aes128_gcm,pas_sha256_raw,pas_hmac_sha256
};
const pas_tls13_suite_t pas_tls13_aes256_gcm_sha384={
    0x1302,48,&pas_aes256_gcm,pas_tls_sha384,pas_tls_hmac384
};

static int pas_tls_suite_valid(const pas_tls13_suite_t *suite){
    return suite==&pas_tls13_aes128_gcm_sha256||suite==&pas_tls13_aes256_gcm_sha384;
}

static int pas_expand_hash(const pas_tls13_suite_t *suite,const unsigned char *prk,const void *info,size_t n,unsigned char *out,size_t len){
    size_t hash=suite->hash_len;
    if(!prk||!out||(!info&&n)||n>SIZE_MAX-hash-1||len>255*hash){
        pas_log_err("pas_hkdf_expand: invalid input\n");
        return 0;
    }
    unsigned char *buf=malloc(n+hash+1);
    if(!buf){
        pas_log_err("pas_hkdf_expand: allocation failed\n");
        return 0;
    }
    if(n){
        memcpy(buf+hash,info,n);
    }
    int ok=1;
    for(unsigned i=1;len;i++){
        size_t skip=i==1?hash:0,take=len<hash?len:hash;
        buf[n+hash]=(unsigned char)i;
        ok=suite->hmac(prk,hash,buf+skip,n+hash+1-skip,buf);
        if(!ok){
            break;
        }
        memcpy(out,buf,take);
        out+=take;
        len-=take;
    }
    pas_wipe(buf,n+hash+1);
    free(buf);
    return ok;
}

int pas_hkdf_expand(const unsigned char prk[32],const void *info,size_t n,unsigned char *out,size_t len){
    return pas_expand_hash(&pas_tls13_aes128_gcm_sha256,prk,info,n,out,len);
}

int pas_tls13_expand_label_ex(const pas_tls13_suite_t *suite,const unsigned char *secret,
    const char *label,const void *ctx,size_t n,unsigned char *out,size_t len){
    if(!pas_tls_suite_valid(suite)||!label||!*label||strlen(label)>249||n>255||(!ctx&&n)||len>255*suite->hash_len){
        pas_log_err("pas_tls13_expand_label: invalid input\n");
        return 0;
    }
    unsigned char info[514];
    size_t l=strlen(label);
    info[0]=(unsigned char)(len>>8);
    info[1]=(unsigned char)len;
    info[2]=(unsigned char)(l+6);
    memcpy(info+3,"tls13 ",6);
    memcpy(info+9,label,l);
    info[9+l]=(unsigned char)n;
    if(n){
        memcpy(info+10+l,ctx,n);
    }
    return pas_expand_hash(suite,secret,info,10+l+n,out,len);
}

int pas_tls13_expand_label(const unsigned char secret[32],const char *label,const void *ctx,size_t n,unsigned char *out,size_t len){
    return pas_tls13_expand_label_ex(&pas_tls13_aes128_gcm_sha256,secret,label,ctx,n,out,len);
}

int pas_tls13_derive_secret_ex(const pas_tls13_suite_t *suite,const unsigned char *secret,
    const char *label,const void *messages,size_t n,unsigned char *out){
    unsigned char digest[48];
    if(!pas_tls_suite_valid(suite)||!suite->hash(messages,n,digest)){
        pas_log_err("pas_tls13_derive_secret_ex: invalid suite or transcript\n");
        return 0;
    }
    return pas_tls13_expand_label_ex(suite,secret,label,digest,suite->hash_len,out,suite->hash_len);
}

int pas_tls13_derive_secret(const unsigned char secret[32],const char *label,const void *messages,size_t n,unsigned char out[32]){
    return pas_tls13_derive_secret_ex(&pas_tls13_aes128_gcm_sha256,secret,label,messages,n,out);
}

static void pas_tls13_nonce(unsigned char nonce[12],const pas_tls13_keys_t *keys){
    memcpy(nonce,keys->iv,12);
    for(unsigned i=0;i<8;i++){
        nonce[11-i]^=(unsigned char)(keys->seq>>(8*i));
    }
}

int pas_tls13_keys_ex(pas_tls13_keys_t *keys,const pas_tls13_suite_t *suite,const unsigned char *secret){
    unsigned char key[32];
    if(!keys||!pas_tls_suite_valid(suite)||!secret||
        !pas_tls13_expand_label_ex(suite,secret,"key",NULL,0,key,suite->cipher->key_len)||
        !pas_tls13_expand_label_ex(suite,secret,"iv",NULL,0,keys->iv,12)||
        !pas_cipher_init(&keys->cipher,suite->cipher,key,suite->cipher->key_len)){
        pas_wipe(key,sizeof key);
        pas_log_err("pas_tls13_keys_ex: invalid input or derivation failed\n");
        return 0;
    }
    pas_wipe(key,sizeof key);
    keys->seq=0;
    return 1;
}

int pas_tls13_keys(pas_tls13_keys_t *keys,const unsigned char secret[32]){
    return pas_tls13_keys_ex(keys,&pas_tls13_aes128_gcm_sha256,secret);
}

unsigned char *pas_tls13_encode(pas_tls13_keys_t *keys,unsigned char type,const void *data,size_t n,size_t *len){
    if(!keys||keys->seq>=16777216||!len||(!data&&n)||n>16384||
        (type!=21&&type!=22&&type!=23)||(!n&&type!=23)){
        pas_log_err("pas_tls13_encode: invalid input or key limit\n");
        return NULL;
    }
    unsigned char nonce[12],*record=malloc(n+22);
    if(!record){
        pas_log_err("pas_tls13_encode: allocation failed\n");
        return NULL;
    }
    record[0]=23;
    record[1]=3;
    record[2]=3;
    record[3]=(unsigned char)((n+17)>>8);
    record[4]=(unsigned char)(n+17);
    if(n){
        memcpy(record+5,data,n);
    }
    record[5+n]=type;
    pas_tls13_nonce(nonce,keys);
    size_t size;
    unsigned char *cipher=pas_cipher_encode(&keys->cipher,record+5,n+1,nonce,record,5,&size);
    if(!cipher){
        pas_log_err("pas_tls13_encode: encryption failed\n");
        pas_wipe(record,n+22);
        free(record);
        return NULL;
    }
    memcpy(record+5,cipher,size);
    free(cipher);
    keys->seq++;
    *len=size+5;
    return record;
}

unsigned char *pas_tls13_decode(pas_tls13_keys_t *keys,unsigned char *type,const void *data,size_t n,size_t *len){
    const unsigned char *p=data;
    if(!keys||keys->seq>=16777216||!type||!len||!p||n<22||n>16645||
        p[0]!=23||p[1]!=3||p[2]!=3||p[3]*256u+p[4]!=n-5){
        pas_log_err("pas_tls13_decode: invalid record or key limit\n");
        return NULL;
    }
    unsigned char nonce[12];
    pas_tls13_nonce(nonce,keys);
    size_t size;
    unsigned char *plain=pas_cipher_decode(&keys->cipher,p+5,n-5,nonce,p,5,&size);
    if(!plain){
        pas_log_err("pas_tls13_decode: authentication failed\n");
        return NULL;
    }
    while(size&&!plain[size-1]){
        size--;
    }
    if(!size||size>16385||plain[size-1]<21||plain[size-1]>23||(size==1&&plain[0]!=23)){
        pas_log_err("pas_tls13_decode: invalid inner plaintext\n");
        pas_wipe(plain,n-21);
        free(plain);
        return NULL;
    }
    keys->seq++;
    *type=plain[size-1];
    *len=size-1;
    return plain;
}

/* 仅处理完整分组，TLS 的 MAC 和 padding 由记录层负责。 */
static void pas_inverse_block(const pas_aes_t *ctx,unsigned char s[16]){
    for(unsigned i=0;i<16;i++){
        s[i]^=ctx->keys[16*ctx->rounds+i];
    }
    for(size_t r=ctx->rounds;r--;){
        unsigned char t[16];
        for(unsigned i=0;i<16;i++){
            unsigned x=s[(i+16-4*(i%4))%16]*257U;
            unsigned v=((x>>7)^(x>>5)^(x>>2)^5)&255;
            unsigned y=1;
            for(unsigned j=0;j<7;j++){
                v=pas_gf_mul(v,v);
                y=pas_gf_mul(y,v);
            }
            t[i]=y^ctx->keys[16*r+i];
        }
        if(!r){
            memcpy(s,t,16);
            break;
        }
        for(unsigned i=0;i<16;i++){
            unsigned j=i&12;
            s[i]=pas_gf_mul(t[i],14)^pas_gf_mul(t[j+(i+1)%4],11)^
                pas_gf_mul(t[j+(i+2)%4],13)^pas_gf_mul(t[j+(i+3)%4],9);
        }
    }
}

static int pas_cbc(const void *data,size_t n,const unsigned char *key,const unsigned char *iv,unsigned char *out,int decrypt){
    if(!data||!key||!iv||!out||n%16){
        pas_log_err("pas_cbc: invalid input\n");
        return 0;
    }
    const unsigned char *p=data;
    unsigned char prev[16],block[16];
    pas_aes_t ctx;
    pas_expand(&ctx,key,16);
    memcpy(prev,iv,16);
    for(size_t i=0;i<n;i+=16){
        memcpy(block,p+i,16);
        if(decrypt){
            pas_inverse_block(&ctx,block);
        }
        for(unsigned j=0;j<16;j++){
            block[j]^=prev[j];
        }
        if(!decrypt){
            pas_aes_block(&ctx,block);
        }
        memcpy(prev,decrypt?p+i:block,16);
        memcpy(out+i,block,16);
    }
    pas_wipe(&ctx,sizeof ctx);
    pas_wipe(block,16);
    return 1;
}

int pas_aes128_cbc_encode(const void *data,size_t n,const unsigned char key[16],const unsigned char iv[16],unsigned char *out){
    return pas_cbc(data,n,key,iv,out,0);
}

int pas_aes128_cbc_decode(const void *data,size_t n,const unsigned char key[16],const unsigned char iv[16],unsigned char *out){
    return pas_cbc(data,n,key,iv,out,1);
}

#ifdef NUMBER_H
static const unsigned char pas_prime[32]={
    0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
};

static const unsigned char pas_order[32]={
    0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xbc,0xe6,0xfa,0xad,0xa7,0x17,0x9e,0x84,0xf3,0xb9,0xca,0xc2,0xfc,0x63,0x25,0x51,
};

static const unsigned char pas_curve_b[32]={
    0x5a,0xc6,0x35,0xd8,0xaa,0x3a,0x93,0xe7,0xb3,0xeb,0xbd,0x55,0x76,0x98,0x86,0xbc,
    0x65,0x1d,0x06,0xb0,0xcc,0x53,0xb0,0xf6,0x3b,0xce,0x3c,0x3e,0x27,0xd2,0x60,0x4b,
};

static const unsigned char pas_gx[32]={
    0x6b,0x17,0xd1,0xf2,0xe1,0x2c,0x42,0x47,0xf8,0xbc,0xe6,0xe5,0x63,0xa4,0x40,0xf2,
    0x77,0x03,0x7d,0x81,0x2d,0xeb,0x33,0xa0,0xf4,0xa1,0x39,0x45,0xd8,0x98,0xc2,0x96,
};

static const unsigned char pas_gy[32]={
    0x4f,0xe3,0x42,0xe2,0xfe,0x1a,0x7f,0x9b,0x8e,0xe7,0xeb,0x4a,0x7c,0x0f,0x9e,0x16,
    0x2b,0xce,0x33,0x57,0x6b,0x31,0x5e,0xce,0xcb,0xb6,0x40,0x68,0x37,0xbf,0x51,0xf5,
};

typedef struct {
    num_bn_t x,y,z;
}pas_point_t;

static void pas_point_select(pas_point_t *a,const pas_point_t *b,unsigned bit){
    num_bn_select(&a->x,&b->x,bit,8);
    num_bn_select(&a->y,&b->y,bit,8);
    num_bn_select(&a->z,&b->z,bit,8);
}

/* Jacobian 坐标，曲线系数 a=-3。 */
static void pas_double(const num_mod_t *f,pas_point_t *p){
    num_bn_t s,m,t,u;

    num_mont_mul(f,&t,&p->z,&p->z);
    num_mod_add(f,&u,&p->x,&t);
    num_mod_sub(f,&m,&p->x,&t);
    num_mont_mul(f,&m,&m,&u);
    num_mod_add(f,&t,&m,&m);
    num_mod_add(f,&m,&m,&t);
    num_mont_mul(f,&t,&p->y,&p->y);
    num_mont_mul(f,&s,&t,&p->x);
    num_mod_add(f,&s,&s,&s);
    num_mod_add(f,&s,&s,&s);
    num_mont_mul(f,&u,&t,&t);
    num_mod_add(f,&u,&u,&u);
    num_mod_add(f,&u,&u,&u);
    num_mod_add(f,&u,&u,&u);
    num_mont_mul(f,&p->z,&p->z,&p->y);
    num_mod_add(f,&p->z,&p->z,&p->z);
    num_mont_mul(f,&p->x,&m,&m);
    num_mod_sub(f,&p->x,&p->x,&s);
    num_mod_sub(f,&p->x,&p->x,&s);
    num_mod_sub(f,&p->y,&s,&p->x);
    num_mont_mul(f,&p->y,&p->y,&m);
    num_mod_sub(f,&p->y,&p->y,&u);
}

/* q 是仿射点。零点、重合和互逆情形也经过相同的运算步骤。 */
static void pas_add_affine(const num_mod_t *f,pas_point_t *p,const pas_point_t *q,const pas_point_t *dbl){
    num_bn_t u,v,h,r,t;
    unsigned empty=num_bn_is_zero(&p->z,8);
    num_mont_mul(f,&u,&p->z,&p->z);
    num_mont_mul(f,&v,&u,&p->z);
    num_mont_mul(f,&h,&q->x,&u);
    num_mod_sub(f,&h,&h,&p->x);
    num_mont_mul(f,&r,&q->y,&v);
    num_mod_sub(f,&r,&r,&p->y);
    unsigned same=num_bn_is_zero(&h,8)&num_bn_is_zero(&r,8);
    num_mont_mul(f,&p->z,&p->z,&h);
    num_mont_mul(f,&t,&h,&h);
    num_mont_mul(f,&u,&p->x,&t);
    num_mont_mul(f,&v,&h,&t);
    num_mont_mul(f,&p->x,&r,&r);
    num_mod_sub(f,&p->x,&p->x,&v);
    num_mod_sub(f,&p->x,&p->x,&u);
    num_mod_sub(f,&p->x,&p->x,&u);
    num_mod_sub(f,&t,&u,&p->x);
    num_mont_mul(f,&t,&t,&r);
    num_mont_mul(f,&v,&p->y,&v);
    num_mod_sub(f,&p->y,&t,&v);
    pas_point_select(p,dbl,same);
    pas_point_select(p,q,empty);
}
static void pas_affine(const num_mod_t *f,pas_point_t *p){
    num_bn_t t;
    num_mont_inv_prime(f,&p->z);
    num_mont_mul(f,&t,&p->z,&p->z);
    num_mont_mul(f,&p->x,&p->x,&t);
    num_mont_mul(f,&t,&t,&p->z);
    num_mont_mul(f,&p->y,&p->y,&t);
    num_bn_select(&p->z,&f->one,1^num_bn_is_zero(&p->z,8),8);
}

static void pas_scalar(const num_mod_t *f,pas_point_t *p,const num_bn_t *k){
    pas_point_t a={0};
    for(unsigned i=256;i--;){
        pas_double(f,&a);
        pas_point_t sum=a;
        /* 非零前缀翻倍后为偶数且小于阶，不可能等于基点。 */
        pas_add_affine(f,&sum,p,&a);
        pas_point_select(&a,&sum,(k->d[i/32]>>(i%32))&1);
    }
    pas_affine(f,&a);
    *p=a;
}

static int pas_point_init(const num_mod_t *f,pas_point_t *p,const unsigned char *pub){
    p->x=num_bn_read_be(pub?pub+1:pas_gx,32);
    p->y=num_bn_read_be(pub?pub+33:pas_gy,32);
    p->z=f->one;
    num_bn_t a,b,c=num_bn_read_be(pas_curve_b,32);
    if(pub&&(pub[0]!=4||!num_bn_sub(&a,&p->x,&f->m,8)||!num_bn_sub(&a,&p->y,&f->m,8))){
        pas_log_err("pas_point_init: invalid coordinates\n");
        return 0;
    }
    num_mont_mul(f,&p->x,&p->x,&f->rr);
    num_mont_mul(f,&p->y,&p->y,&f->rr);
    num_mont_mul(f,&c,&c,&f->rr);
    num_mont_mul(f,&a,&p->x,&p->x);
    num_mont_mul(f,&a,&a,&p->x);
    for(unsigned i=0;i<3;i++){
        num_mod_sub(f,&a,&a,&p->x);
    }
    num_mod_add(f,&a,&a,&c);
    num_mont_mul(f,&b,&p->y,&p->y);
    num_mod_sub(f,&a,&a,&b);
    if(!num_bn_is_zero(&a,8)){
        pas_log_err("pas_point_init: point off curve\n");
        return 0;
    }
    return 1;
}

static int pas_ec_mul(const unsigned char *priv,const unsigned char *peer,unsigned char *out){
    num_mod_t f;
    pas_point_t p;
    if(!priv||!out){
        pas_log_err("pas_ec_mul: NULL input\n");
        return 0;
    }
    num_mod_init(&f,pas_order,32);
    num_bn_t k=num_bn_read_be(priv,32);
    if(!num_mod_valid(&f,&k)){
        pas_log_err("pas_ec_mul: invalid scalar\n");
        return 0;
    }
    num_mod_init(&f,pas_prime,32);
    if(!pas_point_init(&f,&p,peer)){
        return 0;
    }
    pas_scalar(&f,&p,&k);
    num_mont_decode(&f,&p.x);
    if(!peer){
        *out++=4;
        num_mont_decode(&f,&p.y);
        num_bn_write_be(out+32,32,&p.y);
    }
    num_bn_write_be(out,32,&p.x);
    pas_wipe(&k,sizeof k);
    pas_wipe(&p,sizeof p);
    return 1;
}

int pas_p256_public(const unsigned char priv[32],unsigned char pub[65]){
    return pas_ec_mul(priv,NULL,pub);
}

static int pas_scalar_random(const num_mod_t *order,num_bn_t *k){
    unsigned char raw[32];
    for(unsigned i=0;i<64;i++){
        if(!pas_random_secure(raw,32)){
            break;
        }
        *k=num_bn_read_be(raw,32);
        pas_wipe(raw,32);
        if(num_mod_valid(order,k)){
            return 1;
        }
    }
    pas_log_err("pas_scalar_random: random source failed\n");
    return 0;
}

int pas_p256_keygen(unsigned char priv[32],unsigned char pub[65]){
    num_mod_t order;
    num_bn_t k;
    if(!priv||!pub){
        pas_log_err("pas_p256_keygen: NULL output\n");
        return 0;
    }
    num_mod_init(&order,pas_order,32);
    if(!pas_scalar_random(&order,&k)){
        return 0;
    }
    num_bn_write_be(priv,32,&k);
    pas_wipe(&k,sizeof k);
    return pas_p256_public(priv,pub);
}

int pas_p256_ecdh(const unsigned char priv[32],const unsigned char peer[65],unsigned char out[32]){
    if(!peer){
        pas_log_err("pas_p256_ecdh: NULL peer\n");
        return 0;
    }
    return pas_ec_mul(priv,peer,out);
}

static unsigned pas_der_put(unsigned char *out,const num_bn_t *v){
    unsigned char raw[33]={0};
    num_bn_write_be(raw+1,32,v);
    unsigned i=1;
    while(i<32&&!raw[i]){
        i++;
    }
    i-=raw[i]>>7;
    out[0]=2;
    out[1]=(unsigned char)(33-i);
    memcpy(out+2,raw+i,33-i);
    return 35-i;
}

static unsigned pas_der_get(const unsigned char *s,size_t n,num_bn_t *v){
    if(n<3||s[0]!=2||!s[1]||s[1]>33||s[1]>n-2||s[2]>=128||
        (s[1]>1&&!s[2]&&s[3]<128)||(s[1]==33&&s[2])){
        pas_log_err("pas_der_get: invalid integer\n");
        return 0;
    }
    unsigned skip=s[1]==33;
    *v=num_bn_read_be(s+2+skip,s[1]-skip);
    return s[1]+2;
}

int pas_ecdsa_sha256_sign(const unsigned char priv[32],const void *data,size_t n,unsigned char sig[72],size_t *len){
    unsigned char hash[32];
    if(!priv||!sig||!len||!pas_sha256_raw(data,n,hash)){
        pas_log_err("pas_ecdsa_sha256_sign: invalid input\n");
        return 0;
    }
    num_mod_t f,o;
    num_mod_init(&f,pas_prime,32);
    num_mod_init(&o,pas_order,32);
    num_bn_t d=num_bn_read_be(priv,32),z=num_bn_read_be(hash,32),k,r,s;
    if(!num_mod_valid(&o,&d)||!pas_scalar_random(&o,&k)){
        pas_log_err("pas_ecdsa_sha256_sign: invalid key or nonce\n");
        return 0;
    }
    pas_point_t p;
    pas_point_init(&f,&p,NULL);
    pas_scalar(&f,&p,&k);
    r=p.x;
    num_mont_decode(&f,&r);
    num_mod_reduce_once(&o,&r,0);
    num_mod_reduce_once(&o,&z,0);
    num_mont_mul(&o,&k,&k,&o.rr);
    num_mont_inv_prime(&o,&k);
    num_mont_mul(&o,&d,&d,&o.rr);
    num_mont_mul(&o,&s,&d,&r);
    num_mod_add(&o,&s,&s,&z);
    num_mont_mul(&o,&s,&s,&k);
    pas_wipe(&k,sizeof k);
    pas_wipe(&d,sizeof d);
    if(num_bn_is_zero(&r,8)||num_bn_is_zero(&s,8)){
        pas_log_err("pas_ecdsa_sha256_sign: zero component\n");
        return 0;
    }
    unsigned pos=2+pas_der_put(sig+2,&r);
    pos+=pas_der_put(sig+pos,&s);
    sig[0]=48;
    sig[1]=(unsigned char)(pos-2);
    *len=pos;
    return 1;
}

int pas_ecdsa_sha256_verify(const unsigned char pub[65],const void *data,size_t n,const unsigned char *sig,size_t len){
    unsigned char hash[32];
    if(!pub||!sig||len<8||len>72||sig[0]!=48||sig[1]!=len-2||!pas_sha256_raw(data,n,hash)){
        pas_log_err("pas_ecdsa_sha256_verify: invalid input\n");
        return 0;
    }
    num_mod_t f,o;
    num_mod_init(&f,pas_prime,32);
    num_mod_init(&o,pas_order,32);
    num_bn_t r,s,u=num_bn_read_be(hash,32),v;
    unsigned pos=2+pas_der_get(sig+2,len-2,&r);
    pas_point_t p,q;
    if(pos==2||pos>=len||pos+pas_der_get(sig+pos,len-pos,&s)!=len||
        !num_mod_valid(&o,&r)||!num_mod_valid(&o,&s)||!pas_point_init(&f,&q,pub)){
        pas_log_err("pas_ecdsa_sha256_verify: invalid signature or public key\n");
        return 0;
    }
    num_mod_reduce_once(&o,&u,0);
    num_mont_mul(&o,&s,&s,&o.rr);
    num_mont_inv_prime(&o,&s);
    num_mont_mul(&o,&u,&u,&s);
    num_mont_mul(&o,&v,&r,&s);
    pas_point_init(&f,&p,NULL);
    pas_scalar(&f,&p,&u);
    pas_scalar(&f,&q,&v);
    pas_point_t dbl=p;
    pas_double(&f,&dbl);
    pas_add_affine(&f,&p,&q,&dbl);
    pas_affine(&f,&p);
    num_mont_decode(&f,&p.x);
    num_mod_reduce_once(&o,&p.x,0);
    num_mod_sub(&o,&v,&p.x,&r);
    if(num_bn_is_zero(&p.z,8)||!num_bn_is_zero(&v,8)){
        pas_log_err("pas_ecdsa_sha256_verify: mismatch\n");
        return 0;
    }
    return 1;
}

/* TLS 的 PSS 固定使用 SHA-256、MGF1-SHA256 和 32 字节盐。 */
static void pas_mgf_xor(unsigned char *db,unsigned n,const unsigned char *hash){
    unsigned char input[36]={0},digest[32];
    memcpy(input,hash,32);
    for(unsigned i=0;i<n;i++){
        if(i%32==0){
            input[35]=(unsigned char)(i/32);
            pas_raw_digest(input,36,32,digest);
        }
        db[i]^=digest[i%32];
    }
}

static int pas_pss(unsigned char *em,unsigned n,const unsigned char *hash,int sign){
    unsigned char input[72]={0},digest[32];
    unsigned char *h=em+n-33;
    memcpy(input+8,hash,32);
    if(sign){
        if(!pas_random_secure(input+40,32)){
            return 0;
        }
        memset(em,0,n-66);
        em[n-66]=1;
        memcpy(em+n-65,input+40,32);
        pas_raw_digest(input,72,32,h);
        pas_mgf_xor(em,n-33,h);
        em[0]&=127;
        em[n-1]=188;
        return 1;
    }
    unsigned diff=(em[0]&128)|(em[n-1]^188);
    pas_mgf_xor(em,n-33,h);
    em[0]&=127;
    for(unsigned i=0;i<n-66;i++){
        diff|=em[i];
    }
    diff|=em[n-66]^1;
    memcpy(input+40,em+n-65,32);
    pas_raw_digest(input,72,32,digest);
    return !diff&&!memcmp(h,digest,32);
}

static void pas_pkcs1(unsigned char *em,unsigned n,const unsigned char *hash){
    static const unsigned char prefix[]={
        0x30,0x31,0x30,0x0d,0x06,0x09,0x60,0x86,0x48,0x01,
        0x65,0x03,0x04,0x02,0x01,0x05,0x00,0x04,0x20
    };
    em[0]=0;
    em[1]=1;
    memset(em+2,255,n-54);
    em[n-52]=0;
    memcpy(em+n-51,prefix,19);
    memcpy(em+n-32,hash,32);
}

static int pas_rsa_init(num_mod_t *f,const unsigned char *mod,size_t bytes,uint32_t e){
    if(!mod||bytes<256||bytes>512||bytes%4||mod[0]<128||!(mod[bytes-1]&1)||e<3||!(e&1)){
        pas_log_err("pas_rsa_init: invalid key\n");
        return 0;
    }
    return num_mod_init(f,mod,bytes)==0;
}

static void pas_public_power(const num_mod_t *f,num_bn_t *value,uint32_t e){
    num_bn_t exponent={{e}};
    num_mont_mul(f,value,value,&f->rr);
    num_mont_pow(f,value,&exponent,32);
    num_mont_decode(f,value);
}

static int pas_rsa_verify(const unsigned char *mod,size_t bytes,uint32_t e,const void *data,size_t len,const unsigned char *sig,size_t slen,int pss){
    num_mod_t f;
    unsigned char em[512],expected[512],hash[32];
    if(!sig||slen!=bytes||!pas_rsa_init(&f,mod,bytes,e)||!pas_sha256_raw(data,len,hash)){
        pas_log_err("pas_rsa_verify: invalid input\n");
        return 0;
    }
    unsigned n=(unsigned)bytes;
    num_bn_t a=num_bn_read_be(sig,n);
    if(!num_mod_valid(&f,&a)){
        pas_log_err("pas_rsa_verify: invalid representative\n");
        return 0;
    }
    pas_public_power(&f,&a,e);
    num_bn_write_be(em,n,&a);
    if(!pss){
        pas_pkcs1(expected,n,hash);
    }
    if(pss?!pas_pss(em,n,hash,0):memcmp(expected,em,n)!=0){
        pas_log_err("pas_rsa_verify: mismatch\n");
        return 0;
    }
    return 1;
}

static int pas_rsa_sign(const unsigned char *mod,size_t bytes,uint32_t e,const unsigned char *priv,const void *data,size_t len,unsigned char *sig,int pss){
    num_mod_t f;
    unsigned char em[512],hash[32];
    if(!sig||!priv||!pas_rsa_init(&f,mod,bytes,e)||!pas_sha256_raw(data,len,hash)){
        pas_log_err("pas_rsa_sign: invalid input\n");
        return 0;
    }
    unsigned n=(unsigned)bytes;
    if(pss){
        if(!pas_pss(em,n,hash,1)){
            return 0;
        }
    }else{
        pas_pkcs1(em,n,hash);
    }
    num_bn_t d=num_bn_read_be(priv,n),a=num_bn_read_be(em,n);
    if(!num_mod_valid(&f,&d)){
        pas_wipe(&d,sizeof d);
        pas_log_err("pas_rsa_sign: invalid exponent\n");
        return 0;
    }
    num_mont_mul(&f,&a,&a,&f.rr);
    num_mont_pow(&f,&a,&d,8*n);
    pas_wipe(&d,sizeof d);
    num_mont_decode(&f,&a);
    /* 在交付签名前通过公钥复核，防止密钥不匹配或计算故障。 */
    num_bn_t check=a;
    pas_public_power(&f,&check,e);
    unsigned char buf[512];
    num_bn_write_be(buf,n,&check);
    if(memcmp(buf,em,n)){
        pas_log_err("pas_rsa_sign: self-check failed\n");
        return 0;
    }
    num_bn_write_be(sig,n,&a);
    return 1;
}

int pas_rsa_pss_sha256_sign(const unsigned char *mod,size_t bytes,uint32_t e,const unsigned char *priv,const void *data,size_t len,unsigned char *sig){
    return pas_rsa_sign(mod,bytes,e,priv,data,len,sig,1);
}

int pas_rsa_pss_sha256_verify(const unsigned char *mod,size_t bytes,uint32_t e,const void *data,size_t len,const unsigned char *sig,size_t slen){
    return pas_rsa_verify(mod,bytes,e,data,len,sig,slen,1);
}

int pas_rsa_pkcs1_sha256_sign(const unsigned char *mod,size_t bytes,uint32_t e,const unsigned char *priv,const void *data,size_t len,unsigned char *sig){
    return pas_rsa_sign(mod,bytes,e,priv,data,len,sig,0);
}

int pas_rsa_pkcs1_sha256_verify(const unsigned char *mod,size_t bytes,uint32_t e,const void *data,size_t len,const unsigned char *sig,size_t slen){
    return pas_rsa_verify(mod,bytes,e,data,len,sig,slen,0);
}

#endif /* NUMBER_H */

#ifndef DARRAY_H
#undef da_init
#undef da_add
#undef da_clear
#endif
#undef pas_log_err

#endif
#endif
