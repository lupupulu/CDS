#ifndef MARKUPLANG_H
#define MARKUPLANG_H

#include <stddef.h>

typedef enum {
    HTML_NULL,
    HTML_STRING,
    HTML_ELEMENTS
}html_type_t;

typedef struct {
    char *key;
    char *content;  /* 没有等号的属性为 NULL，显式空值为 ""。 */
}html_attribute_t;

typedef struct html_element_t {
    char *tag;
    html_attribute_t *attr;
    size_t size;  /* 属性数 */

    html_type_t type;
    char *text;  /* HTML_STRING 节点。 */
    struct html_element_t *content;  /* HTML_ELEMENTS 节点的有序子节点，可混合元素和文本。 */
    size_t content_size;
}html_element_t;

typedef struct {
    html_element_t *elements;  /* 有序根节点，可混合元素和文本。 */
    size_t size;
}html_t;

/* 从文件或以 '\0' 结尾的内存解析 HTML 片段。支持 p、li、dt、dd 的隐式闭合，最多嵌套 256 层。
   成功返回独立持有数据的树，失败返回 NULL。用 html_unload 释放整棵树。 */
html_t *html_load(const char *filename);
html_t *html_load_from(const char *file);
void html_unload(html_t *file);

typedef enum {
    XML_NULL,
    XML_STRING,
    XML_ELEMENT
}xml_type_t;

typedef struct {
    xml_type_t tp;
    char *str;     /* 借用 xml_load 的输入缓冲区。 */
    size_t size;   /* 字节数，不含末尾终止符 */
}xml_string_t;

typedef struct {
    char *key;     /* 借用输入缓冲区 */
    xml_type_t *value;  /* XML_STRING 节点 */
    size_t key_size;
}xml_attribute_t;

typedef struct xml_element_t {
    xml_type_t tp;
    char *tag;     /* 借用输入缓冲区 */
    size_t tag_size;
    xml_attribute_t *attrs;  /* 按源顺序保存属性 */
    size_t attr_size;
    xml_type_t **items;  /* 按源顺序保存子节点，可为文本或元素 */
    size_t size;
}xml_element_t;

typedef struct {
    xml_type_t *root;
}xml_t;

/* 原地解析以 '\0' 结尾的可写 XML 文本，标签、属性、文本都借用 file 缓冲区，
   实体原地解码，节点和容器单独分配。解析失败时 root 为 NULL，输入仍可能被修改。
   保留源顺序（子节点和属性都不排序），卸载前须保持输入缓冲区有效且不修改。
   用 xml_unload 释放，不释放输入缓冲区。 */
xml_t xml_load(char *file);
xml_t xml_load_from(char *file);
xml_type_t *xml_find(xml_type_t *root,const char *key);
void xml_unload(xml_t *doc);

#ifdef RBTREE_H
typedef struct {
    rbtree_t tree;
    size_t clock;      /* 逻辑时钟：每次查找加 1 */
    size_t capacity;   /* 条目数上限，0 表示不限制 */
    size_t max_age;    /* 多少次查找没被查过就淘汰，0 表示不按期限淘汰 */
}xml_cache_t;
void xml_init_cache(xml_cache_t *cache,size_t capacity,size_t max_age);
xml_type_t *xml_find_with_cache(xml_t *file,xml_cache_t *cache,const char *key);
void xml_free_cache(xml_cache_t *cache);
size_t xml_cache_trim(xml_cache_t *cache);
#endif

/* 从文件或以 '\0' 结尾的字符串解析 Markdown 子集，返回独立的 HTML 节点树。
   支持 # 标题、段落、单层列表和引用、分隔线、围栏代码及常见行内标记。
   原始 HTML 作为文本。失败返回 NULL，成功后用 html_unload 释放。 */
html_t *markdown_load(const char *filename);
html_t *markdown_load_from(const char *file);

#ifdef MARKUPLANG_IMPLEMENTATION

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef MARKUPLANG_DEBUG_OUTPUT
#define html_log_err(...) fprintf(stderr,__VA_ARGS__)
#else
#define html_log_err(...) ((void)0)
#endif

#define HTML_MAX_DEPTH 256
#define HTML_SPACE " \t\r\n\f"
/* 字符和指针参数只传入没有副作用的表达式。 */
#define HTML_ASCII_LOWER(c) ((c)>='A'&&(c)<='Z'?(c)+('a'-'A'):(c))
#define HTML_IS_ALPHA(c) (((c)>='A'&&(c)<='Z')||((c)>='a'&&(c)<='z'))
#define HTML_IS_NAME_CHAR(c) (HTML_IS_ALPHA(c)||((c)>='0'&&(c)<='9')||\
    (c)=='-'||(c)=='_'||(c)==':'||(c)=='.'||(c)>=0x80)
#define HTML_IS_MARKUP(p) ((p)[0]=='<'&&\
    ((p)[1]=='!'||(p)[1]=='/'||HTML_IS_ALPHA((unsigned char)(p)[1])))

static void *html_reserve(void *items,size_t *capacity,size_t count,size_t width){
    if(count<=*capacity){
        return items;
    }
    size_t limit=(size_t)PTRDIFF_MAX/width;
    if(count>limit){
        html_log_err("html_reserve: size overflow\n");
        return NULL;
    }
    size_t next=*capacity<=limit/2?*capacity*2:limit;
    if(next<count){
        next=count;
    }
    void *result=realloc(items,next*width);
    if(result==NULL){
        html_log_err("html_reserve: out of memory\n");
        return NULL;
    }
    *capacity=next;
    return result;
}

static void html_free_nodes(html_element_t *nodes,size_t size){
    for(size_t i=0;i<size;i++){
        html_element_t *node=&nodes[i];
        for(size_t j=0;j<node->size;j++){
            free(node->attr[j].key);
            free(node->attr[j].content);
        }
        free(node->attr);
        free(node->tag);
        free(node->text);
        html_free_nodes(node->content,node->content_size);
    }
    free(nodes);
}

void html_unload(html_t *file){
    if(file!=NULL){
        html_free_nodes(file->elements,file->size);
        free(file);
    }
}

/* 仅折叠 ASCII 大小写，其他字节原样比较。 */
static const char *html_match_prefix(const char *p,const char *name){
    while(*name!='\0'){
        if(HTML_ASCII_LOWER((unsigned char)*p)!=(unsigned char)*name){
            return NULL;
        }
        p++;
        name++;
    }
    return p;
}

static char *html_copy_name(const char *begin,const char *end){
    size_t length=(size_t)(end-begin);
    char *name=malloc(length+1);
    if(name==NULL){
        html_log_err("html_copy_name: out of memory\n");
        return NULL;
    }
    for(size_t i=0;i<length;i++){
        ((unsigned char *)name)[i]=HTML_ASCII_LOWER((unsigned char)begin[i]);
    }
    name[length]='\0';
    return name;
}

static size_t html_encode_utf8(unsigned long code,unsigned char *out){
    if(code<0x80){
        out[0]=(unsigned char)code;
        return 1;
    }
    if(code<0x800){
        out[0]=(unsigned char)(0xc0|(code>>6));
        out[1]=(unsigned char)(0x80|(code&0x3f));
        return 2;
    }
    if(code<0x10000){
        out[0]=(unsigned char)(0xe0|(code>>12));
        out[1]=(unsigned char)(0x80|((code>>6)&0x3f));
        out[2]=(unsigned char)(0x80|(code&0x3f));
        return 3;
    }
    out[0]=(unsigned char)(0xf0|(code>>18));
    out[1]=(unsigned char)(0x80|((code>>12)&0x3f));
    out[2]=(unsigned char)(0x80|((code>>6)&0x3f));
    out[3]=(unsigned char)(0x80|(code&0x3f));
    return 4;
}

static const char *html_numeric_entity(const char *p,const char *end,unsigned long *code){
    unsigned long base=10;
    if(p<end&&(*p=='x'||*p=='X')){
        base=16;
        p++;
    }
    const char *begin=p;
    unsigned long value=0;
    while(p<end){
        unsigned char c=HTML_ASCII_LOWER((unsigned char)*p);
        unsigned long digit;
        if(c>='0'&&c<='9'){
            digit=(unsigned long)(c-'0');
        }else if(base==16&&c>='a'&&c<='f'){
            digit=(unsigned long)(c-'a'+10);
        }else{
            break;
        }
        if(value<=0x10ffff){
            value=value*base+digit;
        }
        p++;
    }
    if(p==begin||p==end||*p!=';'){
        return NULL;
    }
    if(value==0||value>0x10ffff||(value>=0xd800&&value<=0xdfff)){
        value=0xfffd;
    }
    *code=value;
    return p+1;
}

static const char *html_read_entity(const char *p,const char *end,unsigned long *code){
    static const struct {
        const char *name;
        unsigned long code;
    } named[]={
        {"amp;",'&'},{"lt;",'<'},{"gt;",'>'},{"quot;",'"'},{"apos;",'\''},
        {"nbsp;",0xa0},{"copy;",0xa9},{"reg;",0xae},{"trade;",0x2122},
        {"ndash;",0x2013},{"mdash;",0x2014},{"hellip;",0x2026}
    };
    if(p<end&&*p=='#'){
        return html_numeric_entity(p+1,end,code);
    }
    for(size_t i=0;i<sizeof(named)/sizeof(named[0]);i++){
        size_t length=strlen(named[i].name);
        if((size_t)(end-p)>=length&&memcmp(p,named[i].name,length)==0){
            *code=named[i].code;
            return p+length;
        }
    }
    return NULL;
}

static char *html_copy_text(const char *begin,const char *end,int decode){
    size_t length=(size_t)(end-begin);
    char *text=malloc(length+1);
    if(text==NULL){
        html_log_err("html_copy_text: out of memory\n");
        return NULL;
    }
    size_t used=0;
    /* 支持的引用写成 UTF-8 后始终短于原引用，输出不会超过输入长度。 */
    while(begin<end){
        if(decode&&*begin=='&'){
            unsigned long code;
            const char *after=html_read_entity(begin+1,end,&code);
            if(after!=NULL){
                used+=html_encode_utf8(code,(unsigned char *)text+used);
                begin=after;
                continue;
            }
        }
        text[used++]=*begin++;
    }
    text[used]='\0';
    return text;
}

static int html_read_attr_value(const char **cursor,const char **begin,const char **end){
    const char *p=*cursor+strspn(*cursor,HTML_SPACE);
    char quote=*p;
    if(quote=='\''||quote=='"'){
        *begin=++p;
        p=strchr(p,quote);
        if(p==NULL){
            return 0;
        }
        *end=p++;
    }else{
        *begin=p;
        p+=strcspn(p,HTML_SPACE ">\"'`=<");
        if(p==*begin){
            return 0;
        }
        *end=p;
    }
    *cursor=p;
    return 1;
}

static int html_parse_attribute(const char **cursor,html_element_t *node,size_t *capacity){
    const char *begin=*cursor;
    const char *end=begin+strcspn(begin,HTML_SPACE "=/>\"'`<");
    if(begin==end){
        return 0;
    }
    const char *p=end+strspn(end,HTML_SPACE);
    const char *value=NULL;
    const char *value_end=NULL;
    if(*p=='='){
        p++;
        if(!html_read_attr_value(&p,&value,&value_end)){
            return 0;
        }
        *cursor=p;
    }else{
        *cursor=end;
    }

    for(size_t i=0;i<node->size;i++){
        if(html_match_prefix(begin,node->attr[i].key)==end){
            return 1;  /* 重复属性保留第一次出现的值。 */
        }
    }
    html_attribute_t *attrs=html_reserve(node->attr,capacity,node->size+1,sizeof(*attrs));
    if(attrs==NULL){
        return 0;
    }
    node->attr=attrs;
    html_attribute_t *attr=&attrs[node->size++];
    attr->content=NULL;
    attr->key=html_copy_name(begin,end);
    if(attr->key==NULL){
        return 0;
    }
    if(value!=NULL){
        attr->content=html_copy_text(value,value_end,1);
        return attr->content!=NULL;
    }
    return 1;
}

static const char *html_tag_in(const char *p,const char *const names[],size_t count){
    for(size_t i=0;i<count;i++){
        const char *end=html_match_prefix(p,names[i]);
        if(end!=NULL&&!HTML_IS_NAME_CHAR((unsigned char)*end)){
            return end;
        }
    }
    return NULL;
}

#define HTML_TAG_IN(p,names) html_tag_in(p,names,sizeof(names)/sizeof((names)[0]))
static const char *const html_void_names[]={
    "area","base","br","col","embed","hr","img","input","link","meta",
    "param","source","track","wbr"
};

static int html_parse_start(const char **cursor,html_element_t *node,int *closed){
    const char *begin=*cursor+1;
    const char *p=begin;
    while(HTML_IS_NAME_CHAR((unsigned char)*p)){
        p++;
    }
    node->tag=html_copy_name(begin,p);
    if(node->tag==NULL){
        return 0;
    }

    size_t capacity=0;
    for(;;){
        const char *next=p+strspn(p,HTML_SPACE);
        if(*next=='>'){
            *cursor=next+1;
            break;
        }
        if(*next=='/'&&next[1]=='>'){
            /* HTML 按钮的文字一直延续到结束标签。 */
            *closed=strcmp(node->tag,"button")!=0;
            *cursor=next+2;
            return 1;
        }
        if((next==p&&(p[-1]!='"'&&p[-1]!='\''))||!html_parse_attribute(&next,node,&capacity)){
            return 0;
        }
        p=next;
    }

    *closed=HTML_TAG_IN(node->tag,html_void_names)!=NULL;
    return 1;
}

static const char *html_after_close(const char *p,const char *tag){
    if(tag==NULL||p[0]!='<'||p[1]!='/'){
        return NULL;
    }
    p=html_match_prefix(p+2,tag);
    if(p!=NULL){
        p+=strspn(p,HTML_SPACE);
        if(*p=='>'){
            return p+1;
        }
    }
    return NULL;
}

static const char *html_skip_declaration(const char *p){
    if(strncmp(p,"<!--",4)==0){
        p=strstr(p+4,"-->");
        return p==NULL?NULL:p+3;
    }
    p=html_match_prefix(p+2,"doctype");
    if(p==NULL||strspn(p,HTML_SPACE)==0){
        return NULL;
    }
    while(*p!='\0'){
        if(*p=='>'){
            return p+1;
        }
        if(*p=='\''||*p=='"'){
            p=strchr(p+1,*p);
            if(p==NULL){
                return NULL;
            }
        }
        p++;
    }
    return NULL;
}

static html_element_t *html_add_node(html_element_t **nodes,size_t *size,size_t *capacity,html_type_t type){
    html_element_t *items=html_reserve(*nodes,capacity,*size+1,sizeof(*items));
    if(items==NULL){
        return NULL;
    }
    *nodes=items;
    html_element_t *node=&items[(*size)++];
    *node=(html_element_t){.type=type};
    return node;
}

static int html_parse_raw(const char **cursor,html_element_t *node,int decode){
    const char *begin=*cursor;
    const char *end=begin;
    const char *after=NULL;
    while(*end!='\0'){
        after=html_after_close(end,node->tag);
        if(after!=NULL){
            break;
        }
        end++;
    }
    if(after==NULL){
        return 0;
    }
    *cursor=after;
    if(begin==end){
        return 1;
    }
    size_t capacity=0;
    html_element_t *text=html_add_node(&node->content,&node->content_size,&capacity,HTML_STRING);
    if(text==NULL){
        return 0;
    }
    text->text=html_copy_text(begin,end,decode);
    return text->text!=NULL;
}

static int html_parse_nodes(const char **cursor,const char *tag,html_element_t **nodes,size_t *size,size_t depth){
    static const char *const paragraph_end[]={
        "address","article","aside","blockquote","details","div","dl","dt","dd","fieldset",
        "figcaption","figure","footer","form","h1","h2","h3","h4","h5","h6","header","hgroup",
        "hr","li","main","menu","nav","ol","p","pre","search","section","table","ul"
    };
    static const char *const definition_tags[]={"dt","dd"};
    int definition=tag!=NULL&&HTML_TAG_IN(tag,definition_tags)!=NULL;
    int paragraph=tag!=NULL&&strcmp(tag,"p")==0;
    int list_item=tag!=NULL&&strcmp(tag,"li")==0;
    size_t capacity=0;
    while(**cursor!='\0'){
        const char *p=*cursor;
        if(!HTML_IS_MARKUP(p)){
            do{
                p++;
            }while(*p!='\0'&&!HTML_IS_MARKUP(p));
            html_element_t *text=html_add_node(nodes,size,&capacity,HTML_STRING);
            if(text==NULL){
                return 0;
            }
            text->text=html_copy_text(*cursor,p,1);
            if(text->text==NULL){
                return 0;
            }
            *cursor=p;
            continue;
        }
        if(p[1]=='/'){
            const char *after=html_after_close(p,tag);
            if(after!=NULL){
                *cursor=after;
                return 1;
            }
            const char *end=HTML_TAG_IN(p+2,html_void_names);
            if(end!=NULL){
                end+=strspn(end,HTML_SPACE);
                if(*end=='>'){
                    *cursor=end+1;
                    continue;
                }
            }
            return paragraph||list_item||definition;
        }
        if(p[1]=='!'){
            p=html_skip_declaration(p);
            if(p==NULL){
                return 0;
            }
            *cursor=p;
            continue;
        }
        const char *li_end=list_item?html_match_prefix(p+1,"li"):NULL;
        if((definition&&HTML_TAG_IN(p+1,definition_tags)!=NULL)||
            (paragraph&&HTML_TAG_IN(p+1,paragraph_end)!=NULL)||
            (li_end!=NULL&&!HTML_IS_NAME_CHAR((unsigned char)*li_end))){
            return 1;
        }
        if(depth==HTML_MAX_DEPTH){
            html_log_err("html_parse_nodes: nesting limit exceeded\n");
            return 0;
        }
        html_element_t *node=html_add_node(nodes,size,&capacity,HTML_ELEMENTS);
        int closed=0;
        if(node==NULL||!html_parse_start(cursor,node,&closed)){
            return 0;
        }
        if(closed){
            continue;
        }
        const char *name=node->tag;
        int decode=strcmp(name,"title")==0||strcmp(name,"textarea")==0;
        int raw=decode||strcmp(name,"script")==0||strcmp(name,"style")==0||strcmp(name,"xmp")==0||
            strcmp(name,"iframe")==0||strcmp(name,"noembed")==0||strcmp(name,"noframes")==0;
        int ok=raw?html_parse_raw(cursor,node,decode)
            :html_parse_nodes(cursor,name,&node->content,&node->content_size,depth+1);
        if(!ok){
            return 0;
        }
    }
    return tag==NULL||paragraph||list_item||definition;
}

html_t *html_load_from(const char *file){
    if(file==NULL){
        html_log_err("html_load_from: file is NULL\n");
        return NULL;
    }
    html_t *doc=malloc(sizeof(*doc));
    if(doc==NULL){
        html_log_err("html_load_from: out of memory\n");
        return NULL;
    }
    *doc=(html_t){0};
    const char *p=strncmp(file,"\xef\xbb\xbf",3)==0?file+3:file;
    if(!html_parse_nodes(&p,NULL,&doc->elements,&doc->size,0)){
        html_log_err("html_load_from: parsing failed at byte %zu\n",(size_t)(p-file));
        html_unload(doc);
        return NULL;
    }
    return doc;
}

static char *html_read_file(FILE *fp){
    char *file=NULL;
    size_t size=0;
    size_t capacity=0;
    char chunk[4096];
    size_t count;
    do{
        count=fread(chunk,1,sizeof(chunk),fp);
        if(ferror(fp)||memchr(chunk,'\0',count)!=NULL||count>(size_t)-1-size-1){
            html_log_err("html_read_file: read error, embedded NUL or size overflow\n");
            free(file);
            return NULL;
        }
        char *next=html_reserve(file,&capacity,size+count+1,sizeof(*file));
        if(next==NULL){
            free(file);
            return NULL;
        }
        file=next;
        memcpy(file+size,chunk,count);
        size+=count;
    }while(count==sizeof(chunk));
    file[size]='\0';
    return file;
}

html_t *html_load(const char *filename){
    if(filename==NULL){
        html_log_err("html_load: filename is NULL\n");
        return NULL;
    }
    FILE *fp=fopen(filename,"rb");
    if(fp==NULL){
        html_log_err("html_load: cannot open %s\n",filename);
        return NULL;
    }
    char *file=html_read_file(fp);
    fclose(fp);
    if(file==NULL){
        return NULL;
    }
    html_t *doc=html_load_from(file);
    free(file);
    return doc;
}

/* ---------- XML ---------- */

#define XML_MAX_DEPTH 256
#define XML_SPACE " \t\r\n"

static void xml_free_value(xml_type_t *value);

static int xml_is_name_start(unsigned char c){
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_'||c==':'||c>=0x80;
}

static int xml_is_name_char(unsigned char c){
    return xml_is_name_start(c)||(c>='0'&&c<='9')||c=='-'||c=='.';
}

static int xml_is_space(char c){
    return c==' '||c=='\t'||c=='\r'||c=='\n';
}

static int xml_valid_char(unsigned long code){
    return code==0x9||code==0xa||code==0xd||(code>=0x20&&code<=0xd7ff)||
        (code>=0xe000&&code<=0xfffd)||(code>=0x10000&&code<=0x10ffff);
}

static void *xml_reserve(void *items,size_t *capacity,size_t count,size_t width){
    if(count<=*capacity){
        return items;
    }
    size_t limit=(size_t)PTRDIFF_MAX/width;
    if(count>limit){
        html_log_err("xml_reserve: size overflow\n");
        return NULL;
    }
    size_t next=*capacity<=limit/2?*capacity*2:limit;
    if(next<count){
        next=count;
    }
    void *result=realloc(items,next*width);
    if(result==NULL){
        html_log_err("xml_reserve: out of memory\n");
        return NULL;
    }
    *capacity=next;
    return result;
}

static xml_type_t *xml_new_string(char *str,size_t size){
    xml_string_t *node=malloc(sizeof(*node));
    if(node==NULL){
        html_log_err("xml_new_string: out of memory\n");
        return NULL;
    }
    node->tp=XML_STRING;
    node->str=str;
    node->size=size;
    return (xml_type_t *)node;
}

static xml_element_t *xml_new_element(void){
    xml_element_t *node=calloc(1,sizeof(*node));
    if(node==NULL){
        html_log_err("xml_new_element: out of memory\n");
        return NULL;
    }
    node->tp=XML_ELEMENT;
    return node;
}

static void xml_free_value(xml_type_t *value){
    if(value==NULL){
        return;
    }
    if(*value==XML_STRING){
        free(value);
        return;
    }
    if(*value!=XML_ELEMENT){
        free(value);
        return;
    }
    xml_element_t *node=(xml_element_t *)value;
    for(size_t i=0;i<node->attr_size;i++){
        xml_free_value(node->attrs[i].value);
    }
    free(node->attrs);
    for(size_t i=0;i<node->size;i++){
        xml_free_value(node->items[i]);
    }
    free(node->items);
    free(node);
}

/* 解析结束后把借用缓冲区的字符串就地补上终止符，避免解析时破坏后面的标签。 */
static void xml_terminate(xml_type_t *value){
    if(value==NULL){
        return;
    }
    if(*value==XML_STRING){
        xml_string_t *s=(xml_string_t *)value;
        s->str[s->size]='\0';
        return;
    }
    if(*value!=XML_ELEMENT){
        return;
    }
    xml_element_t *node=(xml_element_t *)value;
    node->tag[node->tag_size]='\0';
    for(size_t i=0;i<node->attr_size;i++){
        xml_attribute_t *attr=&node->attrs[i];
        attr->key[attr->key_size]='\0';
        xml_terminate(attr->value);
    }
    for(size_t i=0;i<node->size;i++){
        xml_terminate(node->items[i]);
    }
}

static int xml_digit_value(unsigned char c,unsigned long base,unsigned long *digit){
    if(c>='0'&&c<='9'){
        *digit=(unsigned long)(c-'0');
        return 1;
    }
    if(base==16&&c>='a'&&c<='f'){
        *digit=(unsigned long)(c-'a'+10);
        return 1;
    }
    if(base==16&&c>='A'&&c<='F'){
        *digit=(unsigned long)(c-'A'+10);
        return 1;
    }
    return 0;
}

/* p 指向 '&'；返回分号之后的位置，不是合法数字引用时返回 NULL。 */
static const char *xml_decode_numeric(const char *p,const char *end,
    unsigned char bytes[4],size_t *count){
    const char *q=p+2;
    unsigned long base=10;
    if(q<end&&(*q=='x'||*q=='X')){
        base=16;
        q++;
    }
    const char *digits=q;
    unsigned long value=0;
    while(q<end){
        unsigned long digit;
        if(!xml_digit_value((unsigned char)*q,base,&digit)){
            break;
        }
        if(value<=0x10ffff){
            value=value*base+digit;
        }
        q++;
    }
    if(q==digits||q==end||*q!=';'){
        return NULL;
    }
    if(!xml_valid_char(value)){
        value=0xfffd;
    }
    *count=html_encode_utf8(value,bytes);
    return q+1;
}

/* p 指向 '&'；返回分号之后的位置，不认识的名字返回 NULL。 */
static const char *xml_decode_named(const char *p,const char *end,
    unsigned char bytes[4],size_t *count){
    static const struct {
        const char *name;
        char ch;
    } named[]={
        {"amp;",'&'},{"lt;",'<'},{"gt;",'>'},{"quot;",'"'},{"apos;",'\''}
    };
    for(size_t i=0;i<sizeof(named)/sizeof(named[0]);i++){
        size_t length=strlen(named[i].name);
        if((size_t)(end-(p+1))>=length&&memcmp(p+1,named[i].name,length)==0){
            bytes[0]=(unsigned char)named[i].ch;
            *count=1;
            return p+1+length;
        }
    }
    return NULL;
}

/* 把 [begin,end) 里的 XML 字符引用原地解码，输出不会比输入长；未知引用原样保留。 */
static char *xml_decode(char *begin,char *end){
    char *p=begin;
    char *out=begin;
    while(p<end){
        if(*p!='&'){
            *out++=*p++;
            continue;
        }
        unsigned char bytes[4];
        size_t count=0;
        const char *after;
        if(p+1<end&&p[1]=='#'){
            after=xml_decode_numeric(p,end,bytes,&count);
        }else{
            after=xml_decode_named(p,end,bytes,&count);
        }
        if(after==NULL){
            *out++=*p++;
            continue;
        }
        for(size_t i=0;i<count;i++){
            *out++=(char)bytes[i];
        }
        p=(char *)after;
    }
    return out;
}

static char *xml_skip_comment(char *p){
    char *end=strstr(p+4,"-->");
    if(end==NULL){
        html_log_err("xml: unterminated comment\n");
        return NULL;
    }
    return end+3;
}

static char *xml_skip_pi(char *p){
    char *end=strstr(p+2,"?>");
    if(end==NULL){
        html_log_err("xml: unterminated processing instruction\n");
        return NULL;
    }
    return end+2;
}

/* 跳过 DOCTYPE 等 <!...> 声明；内部子集里的 '>' 靠方括号层数区分。 */
static char *xml_skip_declaration(char *p){
    p+=2;
    int brackets=0;
    while(*p!='\0'){
        if(*p=='\''||*p=='"'){
            char quote=*p++;
            p=strchr(p,quote);
            if(p==NULL){
                html_log_err("xml: unterminated declaration\n");
                return NULL;
            }
            p++;
            continue;
        }
        if(*p=='['){
            brackets++;
            p++;
            continue;
        }
        if(*p==']'&&brackets>0){
            brackets--;
            p++;
            continue;
        }
        if(*p=='>'&&brackets==0){
            return p+1;
        }
        p++;
    }
    html_log_err("xml: unterminated declaration\n");
    return NULL;
}

static int xml_append_item(xml_element_t *node,xml_type_t *item,size_t *capacity){
    xml_type_t **items=xml_reserve(node->items,capacity,node->size+1,sizeof(*items));
    if(items==NULL){
        return 0;
    }
    node->items=items;
    items[node->size++]=item;
    return 1;
}

static xml_attribute_t *xml_attribute_find(xml_element_t *node,const char *name,size_t length){
    for(size_t i=0;i<node->attr_size;i++){
        xml_attribute_t *attr=&node->attrs[i];
        if(attr->key_size==length&&memcmp(attr->key,name,length)==0){
            return attr;
        }
    }
    return NULL;
}

static int xml_parse_attribute(char **cursor,xml_element_t *node,size_t *capacity){
    char *p=*cursor;
    if(!xml_is_name_start((unsigned char)*p)){
        html_log_err("xml_parse_attribute: invalid attribute name\n");
        return 0;
    }
    char *key_begin=p++;
    while(xml_is_name_char((unsigned char)*p)){
        p++;
    }
    size_t key_size=(size_t)(p-key_begin);
    p+=strspn(p,XML_SPACE);
    if(*p!='='){
        html_log_err("xml_parse_attribute: missing '='\n");
        return 0;
    }
    p++;
    p+=strspn(p,XML_SPACE);
    char quote=*p;
    if(quote!='"'&&quote!='\''){
        html_log_err("xml_parse_attribute: attribute value is not quoted\n");
        return 0;
    }
    p++;
    char *value_begin=p;
    char *value_end=strchr(p,quote);
    if(value_end==NULL){
        html_log_err("xml_parse_attribute: unterminated attribute value\n");
        return 0;
    }
    if(xml_attribute_find(node,key_begin,key_size)!=NULL){
        html_log_err("xml_parse_attribute: duplicate attribute\n");
        return 0;
    }
    char *decoded_end=xml_decode(value_begin,value_end);
    xml_type_t *value=xml_new_string(value_begin,(size_t)(decoded_end-value_begin));
    if(value==NULL){
        return 0;
    }
    xml_attribute_t *attrs=xml_reserve(node->attrs,capacity,node->attr_size+1,sizeof(*attrs));
    if(attrs==NULL){
        xml_free_value(value);
        return 0;
    }
    node->attrs=attrs;
    xml_attribute_t *attr=&attrs[node->attr_size++];
    attr->key=key_begin;
    attr->key_size=key_size;
    attr->value=value;
    *cursor=value_end+1;
    return 1;
}

static int xml_parse_start(char **cursor,xml_element_t **out,int *closed){
    char *p=*cursor+1;
    if(!xml_is_name_start((unsigned char)*p)){
        html_log_err("xml_parse_start: invalid tag name\n");
        return 0;
    }
    char *tag_begin=p++;
    while(xml_is_name_char((unsigned char)*p)){
        p++;
    }
    xml_element_t *node=xml_new_element();
    if(node==NULL){
        return 0;
    }
    node->tag=tag_begin;
    node->tag_size=(size_t)(p-tag_begin);
    size_t capacity=0;
    for(;;){
        size_t spaces=strspn(p,XML_SPACE);
        p+=spaces;
        if(*p=='>'){
            *cursor=p+1;
            *closed=0;
            *out=node;
            return 1;
        }
        if(*p=='/'&&p[1]=='>'){
            *cursor=p+2;
            *closed=1;
            *out=node;
            return 1;
        }
        if(*p=='\0'||spaces==0){
            html_log_err("xml_parse_start: malformed start tag\n");
            xml_free_value((xml_type_t *)node);
            return 0;
        }
        char *next=p;
        if(!xml_parse_attribute(&next,node,&capacity)){
            xml_free_value((xml_type_t *)node);
            return 0;
        }
        p=next;
    }
}

static int xml_add_text(xml_element_t *node,char *begin,char *end,size_t *capacity,int decode){
    if(decode){
        end=xml_decode(begin,end);
    }
    if(end==begin){
        return 1;
    }
    xml_type_t *text=xml_new_string(begin,(size_t)(end-begin));
    if(text==NULL){
        return 0;
    }
    if(!xml_append_item(node,text,capacity)){
        xml_free_value(text);
        return 0;
    }
    return 1;
}

static int xml_parse_text(char **cursor,xml_element_t *node,size_t *capacity){
    char *p=*cursor;
    char *begin=p;
    while(*p!='\0'&&*p!='<'){
        p++;
    }
    if(*p=='\0'){
        html_log_err("xml_parse_text: unclosed element\n");
        return 0;
    }
    *cursor=p;
    return xml_add_text(node,begin,p,capacity,1);
}

static int xml_parse_end_tag(char **cursor,xml_element_t *node){
    char *p=*cursor+2;
    if(!xml_is_name_start((unsigned char)*p)){
        html_log_err("xml_parse_end_tag: invalid end tag\n");
        return 0;
    }
    char *name_begin=p++;
    while(xml_is_name_char((unsigned char)*p)){
        p++;
    }
    char *name_end=p;
    p+=strspn(p,XML_SPACE);
    if(*p!='>'||(size_t)(name_end-name_begin)!=node->tag_size||
        memcmp(name_begin,node->tag,node->tag_size)!=0){
        html_log_err("xml_parse_end_tag: mismatched end tag\n");
        return 0;
    }
    *cursor=p+1;
    return 1;
}

static int xml_parse_declaration(char **cursor,xml_element_t *node,size_t *capacity){
    char *p=*cursor;
    if(strncmp(p,"<!--",4)==0){
        p=xml_skip_comment(p);
        if(p==NULL){
            return 0;
        }
        *cursor=p;
        return 1;
    }
    if(strncmp(p,"<![CDATA[",9)==0){
        char *begin=p+9;
        char *end=strstr(begin,"]]>");
        if(end==NULL){
            html_log_err("xml_parse_declaration: unterminated CDATA\n");
            return 0;
        }
        *cursor=end+3;
        return xml_add_text(node,begin,end,capacity,0);
    }
    html_log_err("xml_parse_declaration: unexpected declaration\n");
    return 0;
}

static xml_element_t *xml_parse_element(char **cursor,int depth){
    xml_element_t *node=NULL;
    int closed=0;
    if(!xml_parse_start(cursor,&node,&closed)){
        return NULL;
    }
    if(closed){
        return node;
    }
    size_t capacity=0;
    char *p=*cursor;
    for(;;){
        if(*p=='\0'){
            html_log_err("xml_parse_element: unclosed element\n");
            xml_free_value((xml_type_t *)node);
            return NULL;
        }
        if(*p!='<'){
            char *next=p;
            if(!xml_parse_text(&next,node,&capacity)){
                xml_free_value((xml_type_t *)node);
                return NULL;
            }
            p=next;
            continue;
        }
        if(p[1]=='/'){
            char *next=p;
            if(!xml_parse_end_tag(&next,node)){
                xml_free_value((xml_type_t *)node);
                return NULL;
            }
            *cursor=next;
            return node;
        }
        if(p[1]=='!'){
            char *next=p;
            if(!xml_parse_declaration(&next,node,&capacity)){
                xml_free_value((xml_type_t *)node);
                return NULL;
            }
            p=next;
            continue;
        }
        if(p[1]=='?'){
            p=xml_skip_pi(p);
            if(p==NULL){
                xml_free_value((xml_type_t *)node);
                return NULL;
            }
            continue;
        }
        if(depth>=XML_MAX_DEPTH){
            html_log_err("xml_parse_element: nesting limit exceeded\n");
            xml_free_value((xml_type_t *)node);
            return NULL;
        }
        char *child_cursor=p;
        xml_element_t *child=xml_parse_element(&child_cursor,depth+1);
        if(child==NULL||!xml_append_item(node,(xml_type_t *)child,&capacity)){
            xml_free_value((xml_type_t *)child);
            xml_free_value((xml_type_t *)node);
            return NULL;
        }
        p=child_cursor;
    }
}

static xml_type_t *xml_parse_document(char *file){
    char *p=file;
    if(strncmp(p,"\xef\xbb\xbf",3)==0){
        p+=3;
    }
    for(;;){
        p+=strspn(p,XML_SPACE);
        if(*p=='\0'){
            html_log_err("xml_parse_document: missing root element\n");
            return NULL;
        }
        if(strncmp(p,"<?",2)==0){
            p=xml_skip_pi(p);
        }else if(strncmp(p,"<!--",4)==0){
            p=xml_skip_comment(p);
        }else if(strncmp(p,"<!",2)==0){
            p=xml_skip_declaration(p);
        }else if(*p=='<'){
            break;
        }else{
            html_log_err("xml_parse_document: unexpected content before root\n");
            return NULL;
        }
        if(p==NULL){
            return NULL;
        }
    }
    if(p[1]=='/'||p[1]=='!'||p[1]=='?'||!xml_is_name_start((unsigned char)p[1])){
        html_log_err("xml_parse_document: invalid root element\n");
        return NULL;
    }
    xml_element_t *root=xml_parse_element(&p,1);
    if(root==NULL){
        return NULL;
    }
    for(;;){
        p+=strspn(p,XML_SPACE);
        if(*p=='\0'){
            break;
        }
        if(strncmp(p,"<?",2)==0){
            p=xml_skip_pi(p);
        }else if(strncmp(p,"<!--",4)==0){
            p=xml_skip_comment(p);
        }else{
            html_log_err("xml_parse_document: unexpected content after root\n");
            xml_free_value((xml_type_t *)root);
            return NULL;
        }
        if(p==NULL){
            xml_free_value((xml_type_t *)root);
            return NULL;
        }
    }
    xml_terminate((xml_type_t *)root);
    return (xml_type_t *)root;
}

xml_t xml_load_from(char *file){
    xml_t doc={NULL};
    if(file==NULL){
        html_log_err("xml_load_from: file is NULL\n");
        return doc;
    }
    doc.root=xml_parse_document(file);
    return doc;
}

xml_t xml_load(char *file){
    return xml_load_from(file);
}

void xml_unload(xml_t *doc){
    if(doc==NULL){
        return;
    }
    xml_free_value(doc->root);
    doc->root=NULL;
}

/* 解析 [ 之后的下标；规则与 qjson_find 相同，支持一个前导 '-' 从末尾倒数。 */
static const char *xml_parse_index(const char *p,size_t size,size_t *idx){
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

static const char *xml_segment_end(const char *p){
    while(*p!='\0'&&*p!='.'&&*p!='['){
        p++;
    }
    return p;
}

/* tag_size 为 0 时匹配任意元素；index 为 (size_t)-1 时只统计数量。 */
static xml_type_t *xml_select_child(xml_element_t *node,const char *tag,size_t tag_size,
    size_t index,size_t *count){
    size_t seen=0;
    xml_type_t *found=NULL;
    for(size_t i=0;i<node->size;i++){
        xml_type_t *item=node->items[i];
        if(item==NULL||*item!=XML_ELEMENT){
            continue;
        }
        if(tag_size>0){
            xml_element_t *child=(xml_element_t *)item;
            if(child->tag_size!=tag_size||memcmp(child->tag,tag,tag_size)!=0){
                continue;
            }
        }
        if(index!=(size_t)-1&&seen==index){
            found=item;
        }
        seen++;
    }
    if(count!=NULL){
        *count=seen;
    }
    return found;
}

static xml_type_t *xml_text_node(xml_element_t *node){
    xml_type_t *first=NULL;
    for(size_t i=0;i<node->size;i++){
        xml_type_t *item=node->items[i];
        if(item==NULL||*item!=XML_STRING){
            continue;
        }
        if(first==NULL){
            first=item;
        }
        xml_string_t *s=(xml_string_t *)item;
        int blank=1;
        for(size_t j=0;j<s->size;j++){
            if(!xml_is_space(s->str[j])){
                blank=0;
                break;
            }
        }
        if(!blank){
            return item;
        }
    }
    return first;
}

static int xml_find_segment(xml_type_t **current,const char **cursor){
    xml_type_t *cur=*current;
    const char *p=*cursor;
    if(cur==NULL){
        return 0;
    }
    if(*p=='['){
        if(*cur!=XML_ELEMENT){
            return 0;
        }
        xml_element_t *node=(xml_element_t *)cur;
        size_t count=0;
        xml_select_child(node,NULL,0,(size_t)-1,&count);
        size_t idx;
        const char *after=xml_parse_index(p+1,count,&idx);
        if(after==NULL){
            return 0;
        }
        xml_type_t *next=xml_select_child(node,NULL,0,idx,NULL);
        if(next==NULL){
            return 0;
        }
        *current=next;
        *cursor=after;
        return 1;
    }
    if(*p=='@'){
        const char *name=p+1;
        const char *end=xml_segment_end(name);
        if(end==name||*cur!=XML_ELEMENT){
            return 0;
        }
        xml_attribute_t *attr=xml_attribute_find(
            (xml_element_t *)cur,name,(size_t)(end-name));
        if(attr==NULL){
            return 0;
        }
        *current=attr->value;
        *cursor=end;
        return 1;
    }
    if(*p=='#'){
        const char *end=xml_segment_end(p);
        if((size_t)(end-p)!=5||memcmp(p,"#text",5)!=0||*cur!=XML_ELEMENT){
            return 0;
        }
        xml_type_t *next=xml_text_node((xml_element_t *)cur);
        if(next==NULL){
            return 0;
        }
        *current=next;
        *cursor=end;
        return 1;
    }
    const char *end=xml_segment_end(p);
    size_t length=(size_t)(end-p);
    if(length==0||*cur!=XML_ELEMENT){
        return 0;
    }
    xml_element_t *node=(xml_element_t *)cur;
    size_t count=0;
    xml_select_child(node,p,length,(size_t)-1,&count);
    if(*end=='['){
        size_t idx;
        const char *after=xml_parse_index(end+1,count,&idx);
        if(after==NULL){
            return 0;
        }
        xml_type_t *next=xml_select_child(node,p,length,idx,NULL);
        if(next==NULL){
            return 0;
        }
        *current=next;
        *cursor=after;
        return 1;
    }
    if(count>0){
        *current=xml_select_child(node,p,length,count-1,NULL);
        *cursor=end;
        return 1;
    }
    xml_attribute_t *attr=xml_attribute_find(node,p,length);
    if(attr==NULL){
        return 0;
    }
    *current=attr->value;
    *cursor=end;
    return 1;
}

static const char *xml_skip_root_tag(xml_type_t *root,const char *key,int *matched){
    *matched=0;
    if(root==NULL||*root!=XML_ELEMENT){
        return key;
    }
    xml_element_t *node=(xml_element_t *)root;
    const char *end=xml_segment_end(key);
    if((size_t)(end-key)!=node->tag_size||memcmp(key,node->tag,node->tag_size)!=0||
        (*end!='\0'&&*end!='.'&&*end!='[')){
        return key;
    }
    *matched=1;
    if(*end=='\0'){
        return end;
    }
    if(*end=='.'){
        if(end[1]=='\0'||end[1]=='.'||end[1]=='['){
            return NULL;
        }
        return end+1;
    }
    return end;
}

xml_type_t *xml_find(xml_type_t *root,const char *key){
    if(root==NULL||key==NULL||key[0]=='\0'){
        return NULL;
    }
    int matched=0;
    const char *p=xml_skip_root_tag(root,key,&matched);
    if(p==NULL){
        return NULL;
    }
    xml_type_t *cur=root;
    if(matched&&*p=='\0'){
        return cur;
    }
    for(;;){
        if(!xml_find_segment(&cur,&p)){
            return NULL;
        }
        if(*p=='\0'){
            return cur;
        }
        if(*p=='.'){
            p++;
            if(*p=='\0'||*p=='.'||*p=='['){
                return NULL;
            }
            continue;
        }
        if(*p=='['){
            continue;
        }
        return NULL;
    }
}

#ifdef RBTREE_H
typedef struct {
    void *ptr;
    size_t last;
}xml_cache_entry_t;

typedef rbtree_key_t(char *,xml_cache_entry_t) xml_cache_pair_t;

static int xml_cache_cmp(void *a,void *b){
    return strcmp(*(char **)a,*(char **)b);
}

static void xml_cache_init(xml_cache_t *cache,size_t capacity,size_t max_age){
    if(cache==NULL){
        html_log_err("xml_cache_init: cache is NULL\n");
        return;
    }
    if(rbtree_init(&cache->tree,sizeof(char *),sizeof(xml_cache_entry_t),xml_cache_cmp)!=0){
        html_log_err("xml_cache_init: init failed\n");
    }
    cache->clock=0;
    cache->capacity=capacity;
    cache->max_age=max_age;
}

static int xml_cache_get(xml_cache_t *cache,const char *key,void **out){
    if(cache==NULL||key==NULL){
        return 0;
    }
    cache->clock++;
    char *k=(char *)key;
    xml_cache_pair_t *pair=(xml_cache_pair_t *)rbtree_find(&cache->tree,&k);
    if(pair==NULL){
        return 0;
    }
    pair->value.last=cache->clock;
    *out=pair->value.ptr;
    return 1;
}

static void xml_cache_erase(xml_cache_t *cache,char *k){
    rbtree_erase(&cache->tree,&k);
    free(k);
}

static size_t xml_cache_drop_expired(xml_cache_t *cache){
    if(cache==NULL||cache->max_age==0){
        return 0;
    }
    size_t removed=0;
    for(size_t i=0;i<rbtree_size(&cache->tree);){
        xml_cache_pair_t *pair=(xml_cache_pair_t *)rbtree_at(&cache->tree,i);
        if(pair==NULL){
            break;
        }
        if(cache->clock-pair->value.last>cache->max_age){
            xml_cache_erase(cache,pair->key);
            removed++;
        }else{
            i++;
        }
    }
    return removed;
}

static void xml_cache_enforce_capacity(xml_cache_t *cache){
    if(cache==NULL){
        return;
    }
    while(cache->capacity>0&&rbtree_size(&cache->tree)>cache->capacity){
        xml_cache_pair_t *oldest=NULL;
        for(size_t i=0;i<rbtree_size(&cache->tree);i++){
            xml_cache_pair_t *pair=(xml_cache_pair_t *)rbtree_at(&cache->tree,i);
            if(pair!=NULL&&(oldest==NULL||pair->value.last<oldest->value.last)){
                oldest=pair;
            }
        }
        if(oldest==NULL){
            break;
        }
        xml_cache_erase(cache,oldest->key);
    }
}

static void xml_cache_put(xml_cache_t *cache,const char *key,void *value){
    if(cache==NULL||key==NULL){
        return;
    }
    xml_cache_drop_expired(cache);
    xml_cache_pair_t pair;
    pair.key=malloc(strlen(key)+1);
    if(pair.key==NULL){
        html_log_err("xml_cache_put: malloc %zu bytes failed\n",strlen(key)+1);
        return;
    }
    strcpy(pair.key,key);
    pair.value.ptr=value;
    pair.value.last=cache->clock;
    int rc=rbtree_insert(&cache->tree,&pair);
    if(rc==127){
        html_log_err("xml_cache_put: insert failed\n");
    }
    if(rc!=0){
        free(pair.key);
    }
    xml_cache_enforce_capacity(cache);
}

static void xml_cache_free(xml_cache_t *cache){
    if(cache==NULL){
        html_log_err("xml_cache_free: cache is NULL\n");
        return;
    }
    size_t size=rbtree_size(&cache->tree);
    for(size_t i=0;i<size;i++){
        xml_cache_pair_t *pair=(xml_cache_pair_t *)rbtree_at(&cache->tree,i);
        free(pair->key);
    }
    rbtree_clear(&cache->tree);
}

void xml_init_cache(xml_cache_t *cache,size_t capacity,size_t max_age){
    xml_cache_init(cache,capacity,max_age);
}

xml_type_t *xml_find_with_cache(xml_t *file,xml_cache_t *cache,const char *key){
    void *hit=NULL;
    if(xml_cache_get(cache,key,&hit)){
        return (xml_type_t *)hit;
    }
    xml_type_t *value=file==NULL?NULL:xml_find(file->root,key);
    if(file!=NULL){
        xml_cache_put(cache,key,value);
    }
    return value;
}

void xml_free_cache(xml_cache_t *cache){
    xml_cache_free(cache);
}

size_t xml_cache_trim(xml_cache_t *cache){
    return xml_cache_drop_expired(cache);
}
#endif

/* 节点一创建就挂到父节点上，解析中途失败也能统一释放。 */
static html_element_t *markdown_add(html_element_t *parent,size_t *capacity,const char *tag){
    html_element_t *node=html_add_node(
        &parent->content,&parent->content_size,capacity,tag?HTML_ELEMENTS:HTML_STRING
    );
    if(node&&tag){
        node->tag=html_copy_text(tag,tag+strlen(tag),0);
        if(!node->tag){
            return NULL;
        }
    }
    return node;
}

static int markdown_text(html_element_t *parent,size_t *capacity,const char *p,const char *end){
    if(p==end){
        return 1;
    }
    html_element_t *node=markdown_add(parent,capacity,NULL);
    if(!node){
        return 0;
    }
    node->text=html_copy_text(p,end,0);
    return node->text!=NULL;
}

static int markdown_attr(html_element_t *node,const char *key,const char *p,const char *end){
    size_t capacity=node->size;
    html_attribute_t *items=html_reserve(node->attr,&capacity,node->size+1,sizeof(*items));
    if(!items){
        return 0;
    }
    node->attr=items;
    html_attribute_t *attr=&items[node->size++];
    attr->key=html_copy_text(key,key+strlen(key),0);
    attr->content=html_copy_text(p,end,0);
    return attr->key&&attr->content;
}

static const char *markdown_find(const char *p,const char *end,char marker,int width){
    while(end-p>=width){
        if(*p=='\\'&&marker!='`'&&end-p>=2){
            p+=2;
            continue;
        }
        if(*p==marker&&(width==1||p[1]==marker)){
            return p;
        }
        p++;
    }
    return NULL;
}

static int markdown_inline(html_element_t *parent,size_t *capacity,const char *p,const char *end,size_t depth){
    const char *start=p;
    while(p<end){
        if(*p=='\\'&&end-p>=2&&strchr("\\`*_[]()!#>+-~",p[1])){
            if(!markdown_text(parent,capacity,start,p)){
                return 0;
            }
            start=p+1;
            p+=2;
            continue;
        }
        int image=*p=='!'&&end-p>=2&&p[1]=='[';
        int link=image||*p=='[';
        int code=*p=='`';
        int width=image||(!code&&!link&&end-p>=2&&p[1]==*p)?2:1;
        if(!link&&!code&&*p!='*'&&*p!='_'&&(*p!='~'||width!=2)){
            p++;
            continue;
        }
        const char *body=p+width;
        const char *close=markdown_find(body,end,link?']':*p,link?1:width);
        if(!close||(!link&&close==body)){
            p=body;
            continue;
        }
        const char *after=close+1;
        const char *tag=code?"code":*p=='~'?"del":width==2?"strong":"em";
        if(link){
            if(after==end||*after!='('||!(after=markdown_find(after+1,end,')',1))){
                p=body;
                continue;
            }
            tag=image?"img":"a";
            after++;
        }else{
            after=close+width;
        }
        if(depth>=HTML_MAX_DEPTH||!markdown_text(parent,capacity,start,p)){
            return 0;
        }
        html_element_t *node=markdown_add(parent,capacity,tag);
        if(!node||(link&&!markdown_attr(node,image?"src":"href",close+2,after-1))){
            return 0;
        }
        size_t children=0;
        if(image){
            if(!markdown_attr(node,"alt",body,close)){
                return 0;
            }
        }else if(code){
            if(!markdown_text(node,&children,body,close)){
                return 0;
            }
        }else if(!markdown_inline(node,&children,body,close,depth+1)){
            return 0;
        }
        start=p=after;
    }
    return markdown_text(parent,capacity,start,end);
}

static const char *markdown_skip_space(const char *p,const char *end){
    while(p<end&&(*p==' '||*p=='\t')){
        p++;
    }
    return p;
}

static int markdown_fence(html_element_t *root,size_t *capacity,const char **cursor,const char *marker,size_t width){
    html_element_t *pre=markdown_add(root,capacity,"pre");
    size_t children=0;
    html_element_t *code=pre?markdown_add(pre,&children,"code"):NULL;
    if(!code){
        return 0;
    }
    const char *start=*cursor;
    const char *p=start;
    while(*p){
        const char *end=p+strcspn(p,"\n");
        const char *q=markdown_skip_space(p,end);
        const char *run=q;
        while(q<end&&*q==*marker){
            q++;
        }
        *cursor=end+(*end!=0);
        if((size_t)(q-run)>=width&&markdown_skip_space(q,end)==end){
            break;
        }
        p=*cursor;
    }
    children=0;
    return markdown_text(code,&children,start,p);
}

static int markdown_rule(const char *p,const char *end){
    if(!strchr("-*_",*p)){
        return 0;
    }
    char marker=*p;
    size_t count=0;
    while(p<end&&*p==marker){
        count++;
        p=markdown_skip_space(p+1,end);
    }
    return count>=3&&p==end;
}

static int markdown_blocks(html_element_t *root,const char *p){
    static const char newline[]="\n";
    size_t capacity=0,children=0;
    html_element_t *active=NULL;
    while(*p){
        const char *end=p+strcspn(p,"\n");
        const char *line=markdown_skip_space(p,end);
        p=end+(*end!=0);
        if(line==end){
            active=NULL;
            continue;
        }
        const char *q=line;
        while(q<end&&*q==*line){
            q++;
        }
        size_t width=(size_t)(q-line);
        if((*line=='`'||*line=='~')&&width>=3){
            active=NULL;
            if(!markdown_fence(root,&capacity,&p,line,width)){
                return 0;
            }
            continue;
        }
        if(markdown_rule(line,end)){
            active=NULL;
            if(!markdown_add(root,&capacity,"hr")){
                return 0;
            }
            continue;
        }
        if(*line=='#'&&width<=6&&(q==end||*q==' '||*q=='\t')){
            char heading[]="h1";
            heading[1]=(char)('0'+width);
            html_element_t *node=markdown_add(root,&capacity,heading);
            children=0;
            if(!node||!markdown_inline(node,&children,markdown_skip_space(q,end),end,1)){
                return 0;
            }
            active=NULL;
            continue;
        }
        const char *tag="p";
        q=line;
        while(q<end&&*q>='0'&&*q<='9'){
            q++;
        }
        if(*line=='>'){
            tag="blockquote";
            line=markdown_skip_space(line+1,end);
        }else if(end-line>=2&&strchr("-*+",*line)&&strchr(" \t",line[1])){
            tag="ul";
            line=markdown_skip_space(line+1,end);
        }else if(q>line&&end-q>=2&&*q=='.'&&strchr(" \t",q[1])){
            tag="ol";
            line=markdown_skip_space(q+1,end);
        }
        if(!active||strcmp(active->tag,tag)!=0){
            active=markdown_add(root,&capacity,tag);
            children=0;
            if(!active){
                return 0;
            }
        }
        if(strcmp(tag,"ul")==0||strcmp(tag,"ol")==0){
            html_element_t *item=markdown_add(active,&children,"li");
            size_t count=0;
            if(!item||!markdown_inline(item,&count,line,end,2)){
                return 0;
            }
        }else{
            if(active->content_size&&!markdown_text(active,&children,newline,newline+1)){
                return 0;
            }
            if(!markdown_inline(active,&children,line,end,1)){
                return 0;
            }
        }
    }
    return 1;
}

html_t *markdown_load_from(const char *file){
    if(!file){
        html_log_err("markdown_load_from: file is NULL\n");
        return NULL;
    }
    const char *p=strncmp(file,"\xef\xbb\xbf",3)==0?file+3:file;
    char *buffer=html_copy_text(p,p+strlen(p),0);
    if(!buffer){
        return NULL;
    }
    /* 统一换行符，代码块也保留行尾换行。 */
    char *out=buffer;
    for(char *s=buffer;*s;s++){
        char c=*s;
        *out++=c=='\r'?'\n':c;
        if(c=='\r'&&s[1]=='\n'){
            s++;
        }
    }
    *out='\0';
    html_element_t root={0};
    html_t *doc=malloc(sizeof(*doc));
    if(!doc||!markdown_blocks(&root,buffer)){
        html_log_err("markdown_load_from: allocation failed or nesting too deep\n");
        html_free_nodes(root.content,root.content_size);
        free(doc);
        doc=NULL;
    }else{
        *doc=(html_t){root.content,root.content_size};
    }
    free(buffer);
    return doc;
}

html_t *markdown_load(const char *filename){
    FILE *fp=filename?fopen(filename,"rb"):NULL;
    if(!fp){
        html_log_err("markdown_load: cannot open file\n");
        return NULL;
    }
    char *file=html_read_file(fp);
    fclose(fp);
    if(!file){
        return NULL;
    }
    html_t *doc=markdown_load_from(file);
    free(file);
    return doc;
}

#undef HTML_TAG_IN
#undef HTML_IS_MARKUP
#undef HTML_IS_NAME_CHAR
#undef HTML_IS_ALPHA
#undef HTML_ASCII_LOWER
#undef HTML_SPACE
#undef HTML_MAX_DEPTH
#undef XML_SPACE
#undef XML_MAX_DEPTH
#undef html_log_err

#endif
#endif
