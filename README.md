<p align="center">
  <picture>
    <source srcset="assets/cds.svg" type="image/svg+xml">
    <img src="assets/cds.png" alt="CDS 项目图标" width="140" height="140">
  </picture>
</p>

# CDS

这是一个小型的C语言工具库，采用C99标准

**开发中**

**注意⚠️：函数声明，结构体等仍可能变化，请不要随意更新版本，这可能导致您的项目无法编译**

## v0.5.3-2 更新

- 修复 ABI：`confc_t` 恢复为只含 `root` 指针，大小与 v0.5.0 相同。
- 文件级注释改为保存在根表中键为 `"\0"` 的注释节点里。TOML、INI 和 YAML 映射根支持文件级注释；YAML 的序列/标量根或空根没有根表，不保存文件级注释。

## v0.5.3 更新

- 新增 `chttp.h`，支持 HTTP 消息和 HTTP/2 帧、阻塞式客户端、简易服务器、DNS 和离线证书验证。
- 新增 `number.h` 与 `passwd.h`，提供多字整数、固定宽度运算、编码、摘要、认证加密和 TLS 密码算法。
- `markuplang.h` 新增 Markdown 子集解析，生成的 HTML 树用 `html_unload` 释放。原有 XML 原地解析接口保留。

## 功能

1. darray.h：动态数组
2. confc.h：提供对ini、toml、yaml、json的解析、XML转换和一些用于寻找配置文件的函数
   - `confc_load(const char *filename)` 按最后一个后缀加载，忽略大小写。`.json`、`.toml`、`.yaml`、`.yml` 调用对应解析器；在 `confc.h` 前包含 `markuplang.h` 时，`.xml` 按 XML 解析并转换为共用树；其他后缀和无后缀文件按 INI 读取，值保留为字符串。已识别的格式解析失败时不会重试 INI。返回 `confc_t`，读取或解析失败时 `root` 为 `NULL`，空 INI 返回空表。用 `confc_unload(&doc)` 释放。
   - `confc_find_path` 和 `confc_ex_find_path` 在 Windows 上仅用 `;` 分隔目录列表，盘符中的冒号保留。同一路径内可混用 `\` 和 `/`，例如 `confc_find_path("C:\\cfg;D:/app\\cfg","app.toml")`。目标含路径分隔符或带盘符时直接检查目标。其他平台用 `:` 分隔目录，绝对路径直接检查。返回路径由调用者 free。
   - json严格遵循RFC 8259：注释、尾逗号、单引号、NaN/Infinity、字符串里的裸控制字符和非法UTF-8都不接受；语法错误时整棵树作废，`json_load` / `json_load_from_memory` 返回`root`为`NULL`的空树（打开`CONFC_DEBUG_OUTPUT`可以看到出错位置）
   - toml / yaml / json共用一套树：`confc_type_t` / `confc_pair_t` / `confc_array_t` / `confc_table_t` / `confc_t`，查找用`confc_find(root,"a.b[0]")`（JS风格路径：对象键用`.`分段，数组用`[下标]`，负数从末尾倒数；数组也兼容旧版`.0`这种非负下标写法，不支持`*` / `?`通配符），存取用`confc_take_*` / `confc_is_null` / `confc_lookup_table` / `confc_add_pair`（返回0成功、1失败，value失败时也会被释放）；`toml_type_t` / `yaml_type_t` / `json_type_t`等旧**类型**名字是它们的别名，`TOML_STRING` / `YAML_MAPPING` / `JSON_OBJECT`等标签是宏；函数别名已去掉，查找 / 存取 / 加键 / 卸载一律用`confc_*`；`toml_t` / `yaml_t` / `json_t` 都是`confc_t`的别名，根一律放在`root`里，卸载统一用`confc_unload`
   - 表里的键统一按key升序保存、查找用二分：yaml / json不再保持插入顺序，`confc_add_pair`插入的位置由key决定
   - INI、TOML、YAML 读写时保留注释，JSON 写出时忽略注释。首行开始的连续注释归文件，遇空行结束。之后的整行注释归下一个键，行尾注释归当前键，末尾无后继键的注释归文件。文件头和文件尾分别是根表中键为 `"\0"` 的注释节点的 `before`、`eol`，用 `confc_find_comment(root,"\0")` 读取；根不是表时不保存文件级注释。内联容器中的注释可能移到容器前。INI 也接受分号开头的整行注释和空白后的分号行尾注释。
   - 共用树中的 `CONFC_COMMENT` 节点排在同名值之前，计入 `confc_table_t.size`。`confc_add_pair` 可单独插入或替换注释，`confc_find` 仍返回普通值。用 `confc_find_comment(root,"server.port")` 读取注释，遍历时用 `confc_take_comment` 检查节点。根表中键为 `"\0"` 的注释节点保存文件级注释。数组项的注释存放在 `comments` 中，不改变元素下标。
   - `confc_comment_t note={CONFC_COMMENT,"# 端口\n","# 默认值"};` 配合 `confc_set_comment(&doc,"server.port",&note)` 可为已有键设置注释。文件级注释的键传 `NULL` 或 `"\0"`：根为表时写入根表的 `"\0"` 节点，根为 `NULL` 时会创建空表，序列/标量根不支持。接口复制内容，注释传 `NULL` 表示清除。INI 使用 `ini_find_comment`、`ini_set_comment`。升级后请重新编译库和调用方，手工构造结构体时请零初始化。
   - 统一枚举有10个值：旧代码里覆盖了本格式全部标签、又没有`default`的`switch`会多出`-Wswitch`提示
   - 写出：`confc_write_toml` / `confc_write_yaml` / `confc_write_json(FILE *fp,confc_t *doc)`；JSON另有`confc_write_json_to_memory(confc_t *doc)`，返回malloc出来的字符串（调用者free），失败或根类型写不出去时返回NULL，内容和写到文件的一致。这四个函数还各有一个格式前缀的等价写法：`toml_write` / `yaml_write` / `json_write` / `json_write_to_memory`，直接转调对应的`confc_write_*`。目标格式表达不了的节点**直接跳过并记一条日志**（需`CONFC_DEBUG_OUTPUT`才看得到）：TOML没有null，YAML / JSON没有日期时间，JSON还写不了inf / nan。TOML的根必须是表，子表写成`[path]`、数组表写成`[[path]]`；YAML的字符串和键一律双引号包起来，免得被当成数字 / 布尔 / null
   - TOML 解析时，向内联表插入键值若分配失败，会丢弃整张内联表。写出时，构造表头路径若分配失败，会跳过该子表或数组表，继续写出同级表。开启 `CONFC_DEBUG_OUTPUT` 可查看错误日志。
   - ini可以转成共用的树：`confc_from_ini(&ini)`——每个段一个子表，根层的键直接放根表，值一律是字符串（INI没有类型）；结果持有自己的拷贝，用完`confc_unload(&doc)`
   - `confc_string_t.size` 是解码后的字节数，包含内嵌 NUL，不含末尾终止符。JSON 的 `"a\u0000b"` 解码后占 3 字节，写出时按长度处理。手工构造节点也要填写 size。confc 的键使用 C 字符串，JSON 键含 NUL 时解析失败。
   - 整数节点 `confc_integer_t.v` 和 `confc_take_integer`、`confc_str_to_int`、`confc_ex_str_to_int` 的返回值统一为 `int64_t`。Windows x64 上请用 `int64_t` 接收结果，使用 `<inttypes.h>` 的 `PRId64` 输出。升级后请重新编译库和调用方。浮点数仍为 `double`。
   - json的已知限制：嵌套最多256层；重复键保留最后一个；放不进`int64_t`的整数按浮点保存；开头的UTF-8 BOM会被忽略
   - 带缓存的查找（可选）：要先`#include "rbtree.h"`再`#include "confc.h"`（直接使用时在同一个`.c`里定义`RBTREE_IMPLEMENTATION`，链接libcds时不用），此时ini / toml / yaml / json各有一组`init_cache` / `find_with_cache` / `free_cache` / `cache_trim`；缓存里没有的键才去文档里找，查过文档的键都会存进缓存（没找到的记成空值），下次连文档都不用再查
   - 缓存淘汰（默认不淘汰）：`xxx_init_cache(cache, capacity, max_age)` 里`capacity`是条目数上限（超了从最久没被查的删起）、`max_age`是"多少次查找没被查过就算超期"（逻辑时钟，每次查找加1），0表示不限制；`xxx_cache_trim(cache)`显式清一次超期条目并返回删掉的条数，存新条目时也会顺带清一次；上限和期限只能在init时给，要改先`free_cache`再`init_cache`
   - 缓存类型`xxx_cache_t`是`{rbtree_t tree; clock; capacity; max_age}`（不是裸的`rbtree_t`）；缓存里存的是指向文档里那个值的指针，文档被改动或卸载之后缓存就失效了（缓存里的"没找到"也一样：文档后来补上了这个键，也要`free_cache`或等它被淘汰之后才会重新查）；缓存必须先`init_cache`再用，要复用或改上限先`free_cache`；`file`为`NULL`时没有文档可查，不往缓存里记
3. input.h：输入模块，部分兼容readline（需手动开启）
4. rbtree.h：红黑树，按键排序的键值对容器
   - 用法：`typedef rbtree_key_t(int,char *) kv_t;` 声明键值结构（key 必须排在前面），`rbtree_init(&t,sizeof(kv.key),sizeof(kv.value),cmp)` 传入键/值的字节数和比较函数；节点里存的是键值的拷贝，查找、插入、删除都是O(log n)
   - 返回码：`rbtree_insert` 0新增 / 1键已存在并覆盖了value / 127参数非法或分配失败；`rbtree_erase` 0成功 / 1键不存在；`rbtree_init`、`rbtree_clear` 0成功 / 1参数为NULL
   - `rbtree_find` 和 `rbtree_at` 返回节点里那份键值对的地址（归树所有，不要free）；`rbtree_size` 是节点总数，`rbtree_at(t,i)` 按比较函数的顺序取第i个（从0起）
   - 已知限制：键值负载按`size_t`对齐（64位下是8字节），对齐要求更高的类型不要直接当键值；没有迭代器，按名次取用`rbtree_at`

5. markuplang.h：HTML 文档和片段解析、Markdown 转 HTML、XML 原地解析

6. qjson.h：在可写缓冲区中原地解析 JSON

7. arena.h：按生命周期分块分配的内存池

8. number.h：无符号大端读写与模运算、多字补码整数 `num_t` 和固定宽度 `num128_t` / `num256_t` / `num512_t`

9. passwd.h：编码转换、摘要、CRC、AES-GCM 和随机数

10. chttp.h：HTTP 消息解析与生成、HTTP/2 帧解析、阻塞式客户端与简易 HTTP/1.1 和 HTTP/2 服务器（定义 `CHTTP_IMPLEMENTATION` 启用实现）
   - `chttp_parse_message(&out,data,len)` 取代 `chttp_parse_request` 和 `chttp_parse_response`。调用前设 `out.response`，正数强制响应，负数强制请求，0 按开头是否为 `HTTP/` 自动判断。成功回填 1（响应）或 -1（请求），失败保留原值。复用时要重新自动判断，先设 `out.response=0`。
   - 请求行以 `HTTP/数字.数字` 结尾（各一位），响应行如 `HTTP/1.1 200 OK`，仅支持 HTTP/1.x 响应，`status_code` 范围为 100–599，`reason_phrase` 可为空，状态码后的空格仍须保留。各行用 CRLF 结束，头部以空行结束。解析时去掉字段值两端的空格和制表符。
   - 自动分配时用 `chttp_t out={0};` 初始化。传入的 `header_count_real` 为 0 时按需分配，成功后回填容量。再次直接调用会复用这块固定容量的数组。用完调用 `free(out.headers)`，如需重新自动分配，释放后将 `out` 清零。
   - 预分配示例：`chttp_header_t buf[16]; chttp_t out={.headers=buf,.header_count_real=16};`。非零容量按元素计，解析器不会扩容或释放数组。成功返回 0，`header_count` 为实际字段数，字符串和正文借用输入缓冲区，按长度读取。
   - 容量不足、参数无效、首行或头部格式错误、头部不完整、分配失败时返回 1，清空解析结果，保留传入的固定数组指针和容量。数组内容可能已部分改写。可定义 `CHTTP_DEBUG_OUTPUT` 查看日志。
   - 调用者负责确定单条消息的边界。1xx、204、304 响应的 `body_len` 为 0。解析 HEAD 响应或成功的 CONNECT 响应时，传入的长度应止于头部空行。其余情况下空行后所有字节都计入正文，不校验 Content-Length，不解码分块传输。
   - 生成时 `response` 正负含义同上，0 时按 `status_code` 非零判断为响应。填写版本号、请求方法和目标或状态码和原因短语，协议名固定输出 `HTTP`。字段按数组顺序写成 `名称: 值`，正文按 `body_len` 原样复制，1xx、204、304 不接受非空正文。不会自动添加 Content-Length。
   - `char storage[1024]; chttp_str_t buf={storage,sizeof storage};` 初始化输出区，再调用 `chttp_generate_message(&buf,&msg)`。尽管切片的 `data` 类型为 `const char *`，输出区必须可写且与输入不重叠。成功返回 0，`buf.len` 回填不含末尾 NUL 的消息字节数。复用前需将 `buf.len` 恢复为容量。消息无效或空间不足返回 1，缓冲区和长度保持不变。
   - 只测长时用 `chttp_str_t buf={0};` 调用同一接口，成功后所需容量为 `buf.len+1`。
   - `chttp_str_t text=chttp_create_message(&msg);` 用 malloc 生成完整消息，失败返回 `{NULL,0}`。成功时 `text.len` 是可直接发送的字节数，包含正文中的 NUL，不含末尾 NUL。用完调用 `free((void *)text.data);`，解析得到的借用切片无需释放。

### HTTP/2 二进制帧

单帧信息由 `chttp_frame_t` 保存，`chttp_t` 不再含有 `frame` 字段。三个接口成功返回 0，失败返回 1 且保持输出不变。

| 接口 | 行为 |
|---|---|
| `chttp_parse_frame_raw(&frame,data,len)` | 将恰好一帧（9 字节帧头及所声明的载荷）解析到 `chttp_frame_t`。不分配内存。 |
| `chttp_frame_to_message(&msg,&frame)` | 将已解析的 DATA、可独立解码的 HEADERS 或 PUSH_PROMISE 转为版本 2.0 的 `chttp_t`。 |
| `chttp_parse_frame(&msg,data,len)` | 依次执行上面两步，直接取得消息。保留原函数签名。 |

```c
chttp_frame_t frame;
chttp_t msg={0};
if(chttp_parse_frame_raw(&frame,data,len)){
    return 1;
}
/* 此处可检查 frame.type、frame.flags 和 frame.stream_id。 */
if(chttp_frame_to_message(&msg,&frame)){
    return 1;
}
/* 读取 msg 后释放头字段；DATA 的 headers 为 NULL。 */
free(msg.headers);
```

- 只需要消息时可直接调用 `chttp_parse_frame(&msg,data,len)`。原来通过 `msg.frame` 读取元数据的代码改用 `chttp_parse_frame_raw`。所有帧切片均借用输入。原始载荷为 `frame.payload` 和 `frame.length`，去掉填充和可选前缀后，DATA 数据在 `frame.body` 和 `frame.body_len`，头块片段在 `frame.header_block`，PUSH_PROMISE 的承诺流编号在 `frame.promised_stream_id`。
- DATA 转换只填本帧正文，借用原始字节，`response=0`。带 END_HEADERS 的完整请求头会填充 method、request_target、headers 和 `response=-1`，将 `:authority` 映射为 host。响应头会填充 status_code、headers 和 `response=1`。解码后的头字段和伪首部文本独立于输入，一次 `free(msg.headers)` 即可释放。转换成功会覆盖输出，复用前须先释放旧的动态 headers。
- 单帧转换从空的 HPACK 动态表开始，不拼接多帧。控制帧、CONTINUATION、未结束的头块或依赖前帧动态表的头块可以单独解析，但不能直接转成消息。服务器在连接内保留动态表并拼接头块。协议格式见 [RFC 9113 §4](https://www.rfc-editor.org/rfc/rfc9113.html#section-4)。

## chttp 地址与阻塞式客户端

编译实现时使用 `-std=c99 -D_POSIX_C_SOURCE=200809L -pthread`。明文 HTTP 只需要 `CHTTP_IMPLEMENTATION` 和 `chttp.h`。HTTPS 沿用下方服务器的单头文件包含顺序，依次启用 `number.h`、`passwd.h`、`chttp.h`，也可直接链接 libcds。

```c
#include <stdio.h>
#include <stdlib.h>
#include "chttp.h"

int main(void){
    chttp_client_t client={0};
    if(chttp_parse_address(&client.address,"127.0.0.1:8080",80)){
        return 1;
    }
    char text[264];
    chttp_str_t address={text,sizeof(text)};
    if(chttp_format_address(&address,&client.address)){
        return 1;
    }
    int status=chttp_client_head(&client,"/hello",3000);
    printf("%s HEAD %d\n",text,status);

    chttp_str_t body={0};
    status=chttp_client_get(&client,"/hello",&body,3000);
    if(body.len){
        fwrite(body.data,1,body.len,stdout);
    }
    free((void *)body.data);
    return status==200?0:1;
}
```

- `chttp_parse_address(&addr,text,default_port)` 接收以 NUL 结尾的 ASCII 域名、IPv4 或 IPv6，不含协议、路径和用户信息。缺省端口时使用传入值。显式端口范围为 0 到 65535，客户端要求非零。裸 IPv6 使用默认端口，指定端口写成 `[::1]:8080`。结构体自带主机名存储，不保留方括号。
- `chttp_format_address(&buf,&addr)` 总是输出端口，为 IPv6 添加方括号。缓冲区容量包含末尾 NUL，成功后长度不含 NUL，传入 `buf.data=NULL` 只测长。两个转换函数成功返回 0，失败返回 1 并保留输出。
- HEAD 读到最终响应头就返回。GET 还会读完整个正文。两者返回实际 HTTP 状态码，包括 4xx 和 5xx。超时、连接或校验失败、响应不完整等错误返回 0，并保留正文输出。非空正文额外补 NUL，按 `body.len` 读取二进制内容。空正文为 `{NULL,0}`，复用前释放旧正文。
- `chttp_client_send(&client,&request,&body,timeout_ms)` 接受 `chttp_t` 请求，设置方法、以 `/` 开头的目标以及可选请求头和正文。第三个参数可传 NULL 丢弃结果正文。客户端使用 HTTP/1.1，自动管理 Host、Connection、Content-Length，拒绝手动传入这些字段或 Transfer-Encoding。每次调用新建连接，不跟随重定向。支持定长、chunked 和关闭连接结束的响应，不解压内容。单个响应头最多 64 KiB，正文整体放入内存。
- 超时按毫秒计，DNS、建连、握手、发送和接收共用一次等待预算。传 `-1` 无限等待，0 或小于 -1 立即失败。超时后未结束的系统 DNS 调用在后台自行释放资源。同步证书回调、本地文件读取和计算无法被计时器中断。
- HTTPS 需设置 `client.https=1`，解析时通常指定默认端口 443。默认回调 `chttp_default_cert_search` 按顺序查找常见 POSIX 系统的 PEM 信任库，包括 Debian、Red Hat 系列、BSD 和 `/etc/ssl/cert.pem`。使用首个可读文件，找不到则失败。未直接访问 Windows 证书存储或 macOS 钥匙串。
- 可设置 `client.cert_search` 和 `client.context`。回调 `int search(const chttp_address_t *address,const char **file,void *context)` 按目标提供替代 PEM 信任库路径，路径在本次调用期间须有效。返回 0 继续验证，非零拒绝连接。可在回调中调用默认函数。
- TLS 1.3 支持 P-256 密钥交换、AES-128/256-GCM、P-256 ECDSA 或 RSA-PSS 的 SHA-256 握手签名。验证 SAN 域名或 IP、有效期、用途和有序证书链，最多 8 张对端证书，握手转录最多 48 KiB。支持 P-256 ECDSA 和 RSA PKCS#1 v1.5 的 SHA-256 证书签名，RSA 要求指数 65537、2048 至 4096 位且位数为 32 的倍数。仅实现部分 X.509 功能，不支持吊销检查、自动下载中间证书或构建替代路径。遇到不支持的链可能无法连接。

### 独立解析 DNS 和验证证书

这三个接口可以在不建立 HTTP 连接的情况下调用。成功返回 0，失败返回 1。

```c
chttp_address_t target;
chttp_address_t *addresses=NULL;
size_t count=0;
if(!chttp_parse_address(&target,"example.org",443)&&
    !chttp_resolve(&addresses,&count,&target,3000)){
    for(size_t i=0;i<count;i++){
        puts(addresses[i].host);
    }
    free(addresses);
}
```

- `chttp_resolve(&addresses,&count,&target,timeout_ms)` 按系统顺序返回 IPv4 和 IPv6 数字地址，每项保留原端口。跳过需要作用域 ID 的 IPv6 地址。传 `-1` 无限等待，失败时两个输出保持不变。成功后只需释放一次数组。
- `chttp_verify_certificate(&target,leaf,file)` 验证单张 DER 证书。若需要中间证书，调用 `chttp_verify_certificate_chain(&target,chain,count,file)`，其中 `chain` 是从叶证书到签发者排列的 `chttp_str_t` 数组。每个切片借用一张完整 DER 证书的字节，长度不含额外终止符。
- `file` 传 NULL 使用系统默认信任库，也可以指定 PEM 文件路径。验证时保留原始目标域名，只有目标本身为 IP 时才用 IP 匹配 SAN。端口不参与验证。两个接口沿用上面的 HTTPS 验证范围，未启用 TLS 时返回 1。离线验证无法证明远端持有对应私钥。

## chttp 简易 HTTP/1.1 和 HTTP/2 服务器

单头文件模式下，编译实现所在的源文件时启用 POSIX.1-2008 和 pthread。将下面的示例保存为 `server.c`，用 `cc -std=c99 -D_POSIX_C_SOURCE=200809L -pthread server.c -o server` 编译。链接已构建的 libcds 时省略 `CHTTP_IMPLEMENTATION`。仅使用消息解析和生成时无需启用 POSIX。

```c
#define CHTTP_IMPLEMENTATION
#include "chttp.h"
#include <stdio.h>

static int hello(chttp_str_t *out,chttp_str_t target){
    (void)target;
    *out=(chttp_str_t){"hello\n",6};
    return 0;
}

int main(void){
    const char *hosts[]={"localhost","127.0.0.1"};
    chttp_server_rule_t rules[]={{{"/hello",6},hello}};
    chttp_server_t server={
        .host=hosts,
        .host_cnt=sizeof(hosts)/sizeof(hosts[0]),
        .rules=rules,
        .rule_cnt=sizeof(rules)/sizeof(rules[0]),
        .root="./public"
    };
    if(chttp_server_start(&server,"127.0.0.1",8080)){
        return 1;
    }
    /* 主线程可继续处理其他任务，这里等待回车。 */
    getchar();
    return chttp_server_stop(&server);
}
```

先创建 `public` 目录再运行 `./server`。访问 `http://127.0.0.1:8080/hello` 会得到回调正文，访问 `/` 则读取 `public/index.html`。按回车停止服务。

- `chttp_server_start` 完成地址解析、绑定监听和四个 pthread 工作线程的创建后返回 0，失败返回 1 并回收已分配的资源。主线程可继续工作。监听地址传 NULL 会绑定通配地址。配置及其引用的数据在停止前须保持有效且只读。
- `chttp_server_run` 适用于需要阻塞等待的调用方。启动失败返回 1，由其他线程停止后返回 0。两种启动方式都使用 POSIX poll 等待监听事件，工作线程以阻塞方式收发客户端数据，单次收发超时 10 秒。HTTP/1.1 响应后关闭连接，HTTP/2 可在同一连接上顺序处理多个请求。
- `chttp_server_stop(&server)` 使用启动时的同一个配置对象地址。它通过 pthread_cancel 请求取消所有工作线程，等待 pthread_join 完成，释放连接、请求头、文件和监听资源后返回 0。正在传输的响应可能被截断。未启动、已在停止或从本服务的回调中调用时返回 1。不要在信号处理函数中调用。
- 工作线程采用延迟取消。回调应保持该模式，用 pthread_cleanup_push 和 pthread_cleanup_pop 管理跨取消点持有的资源和锁。长时间计算时可定期调用 pthread_testcancel，否则停止操作可能一直等到回调返回。
- 仅处理 GET 和 HEAD，其他普通方法返回 405。HTTP/1.1 请求行和头部共限 16 KiB，其他文本协议版本返回 505。不支持请求正文或分块传输。HEAD 也调用处理函数以取得 GET 对应的 Content-Length，但不发送正文。
- HTTP/1.1 必须提供唯一的 Host。HTTP/2 优先使用 `:authority`，如同时提供 Host 则要求两者一致。白名单按主机名忽略大小写匹配，未指定端口的项允许任意端口，IPv6 字面量用方括号。host_cnt 为 0 时不限主机。绝对 URL 的主机也要通过白名单，只取路径和查询串，不转发请求。例如 `http://localhost/hello?a=1` 传给回调的是 `/hello?a=1`，空路径补 `/`。
- 按数组顺序对原始路径或带查询串的目标做区分大小写的精确匹配，首个命中的规则生效。回调可并发执行，返回 0 时服务器以 200 和 text/plain 发送 `out` 的正文，非零返回 500。服务器不释放正文，数据须在发送完成前有效，可借用本次目标或静态数据，不能返回栈上数组。目标按长度读取，仅在本次处理期间有效。
- 未匹配时去掉查询串，解码百分号转义后从 root 逐级查找普通文件。以 `/` 结尾时查找 index.html。拒绝点路径段、编码斜杠和根目录内的符号链接。root 为 NULL 时未匹配请求返回 404。

### 使用 HTTP/2

启动和停止接口不变，回调、Host 白名单、静态文件和 HEAD 的行为与 HTTP/1.1 共用。HTTP/2 处理遵循 [RFC 9113 的连接前言与帧格式](https://www.rfc-editor.org/rfc/rfc9113.html#section-3.4)，头部解码使用 [HPACK](https://www.rfc-editor.org/rfc/rfc7541.html)。

- 明文端口自动识别 HTTP/2 连接前言（prior knowledge），不处理 HTTP/1.1 Upgrade。HTTPS 通过 ALPN 优先选择 `h2`，只提供 `http/1.1` 或未发送 ALPN 时使用 HTTP/1.1。
- 支持 HEADERS 与 CONTINUATION 拼接、HPACK 静态表、4 KiB 动态表及 Huffman 解码。每帧载荷和每个压缩头块各限 16 KiB，解码后最多 256 个字段，含每字段 32 字节开销共限 16 KiB。单独调用 `chttp_parse_frame` 仍只解析一帧，不保留连接状态。
- 每条连接声明 `SETTINGS_MAX_CONCURRENT_STREAMS=1`，允许复用连接，暂不并行处理同一连接上的多个流。支持 SETTINGS、PING、WINDOW_UPDATE、RST_STREAM、GOAWAY 和响应 DATA 流量控制。不支持服务器推送、请求正文或尾部字段。空闲的 HTTP/2 连接会占用一个工作线程，直至连接关闭或收发超时。

在前面的示例运行期间，用支持 HTTP/2 的 curl 测试明文连接。输出首行应为 `HTTP/2 200`。

```sh
curl --http2-prior-knowledge -i http://127.0.0.1:8080/hello
```

### 启用 HTTPS

单头文件模式下，用下面的顺序替换上例的实现宏和头文件。编译参数相同，不链接外部 TLS 库。链接项目的 libcds 时只需包含 `chttp.h`，库内已按此顺序编译。

```c
#define NUMBER_IMPLEMENTATION
#include "number.h"
#define PASSWD_IMPLEMENTATION
#include "passwd.h"
#define CHTTP_IMPLEMENTATION
#include "chttp.h"
```

在调用 `chttp_server_start` 或 `chttp_server_run` 前，将 `server.tls` 指向 `chttp_tls_config_t` 数组，`server.tls_cnt` 为元素数。链接 libcds 并显式指定套件时还需包含 `passwd.h`。示例中每个 `der` 为单张 DER 证书，`key_a` 和 `key_b` 分别是对应的 32 字节大端私钥标量，不能传入整个 PEM、SEC1 或 PKCS#8 文件。

```c
chttp_tls_config_t tls[]={
    {
        .certificate={(const char *)der_a,der_a_len},
        .server_name="api.example.org",
        .suite=&pas_tls13_aes256_gcm_sha384
    },
    {
        .certificate={(const char *)der_b,der_b_len},
        .server_name=NULL,
        .suite=&pas_tls13_aes128_gcm_sha256
    }
};
for(size_t i=0;i<32;i++){
    tls[0].private_key[i]=key_a[i];
    tls[1].private_key[i]=key_b[i];
}
server.tls=tls;
server.tls_cnt=sizeof(tls)/sizeof(tls[0]);
if(chttp_server_start(&server,"127.0.0.1",8443)){
    return 1;
}
getchar();
return chttp_server_stop(&server);
```

- 按 ClientHello 的 [SNI](https://www.rfc-editor.org/rfc/rfc6066.html#section-3) 匹配 `server_name`，忽略大小写，使用不含端口、通配符和尾点的 ASCII 域名。缺少 SNI 或域名未匹配时使用唯一的 NULL 默认项，未配置默认项则拒绝握手。重复名称或多个默认项会导致启动失败。HTTP 的 Host 白名单仍独立检查。
- 每项选择一个套件，`suite=NULL` 默认使用 AES-128-GCM/SHA-256。客户端必须支持命中项的套件，服务器不会改用其他证书。非空 `tls` 且 `tls_cnt=0` 兼容旧的单配置写法。明文模式下两个字段均置零。
- 配置、私钥和证书内存在停止前须保持有效且只读。调用者负责保护并在使用后清理私钥。启动时检查证书中的未压缩 P-256 公钥是否与私钥匹配。证书最大 16 KiB，信任链、有效期和主机名由客户端验证。未编译 P-256 支持时，配置 TLS 会导致启动失败。
- 实验性 TLS 1.3 服务端支持 TLS_AES_128_GCM_SHA256、TLS_AES_256_GCM_SHA384、P-256 ECDHE、ECDSA P-256/SHA-256、HelloRetryRequest、HTTP/1.1 和 HTTP/2。客户端提供 ALPN 时必须包含 `h2` 或 `http/1.1`。每个 ClientHello 限 16 KiB。仅发送一张证书，不支持中间证书链、客户端证书、会话恢复、0-RTT 或密钥更新。握手或认证异常时关闭连接。
- 此实现和底层私钥运算未经独立安全审计，主要用于本地开发和互操作测试，不建议用于生产密钥或公网服务。

## 分块内存池与动态数组

单头文件用法是在一个翻译单元中先定义 `ARENA_IMPLEMENTATION` 再包含 `arena.h`。链接 libcds 时只需包含头文件。

- `arena_init(&pool,block_size)` 初始化 `arena_t`，成功返回 0，块大小为 0 时默认 16 KiB。首次分配时才申请内存。
- `arena_alloc(&pool,bytes)`、`arena_calloc(&pool,count,bytes)`、`arena_strdup(&pool,text)` 分别分配、分配并清零、复制字符串。大小为零、溢出或分配失败返回 NULL。普通分配支持基础类型对齐，不支持扩展对齐。
- 分配地址不会随扩容移动。不要单独 free。先释放对象持有的外部资源，再调用 `arena_reset(&pool)` 保留块复用或 `arena_clear(&pool)` 释放全部块。两者都会使旧地址失效，之后可继续分配。同一池的并发访问由调用方同步。
- `da_reserve(sizeof(*a.arr),&a,n)` 保证至少 n 个元素的容量，不改变 size。`da_shrink_to_fit(sizeof(*a.arr),&a)` 收缩到 size，空数组释放存储。`da_reset(&a)` 与 `da_fake_clear(&a)` 等价，保留容量并置空。成功返回 0，分配失败或容量溢出返回 127 并保留原数组。容量变化可能移动底层数组，追加元素时可以用满最后一个位置。

## qjson 原地解析

单头文件用法如下。链接 libcds 时省略实现宏。

~~~c
#define QJSON_IMPLEMENTATION
#include "qjson.h"

int main(void){
    char file[]="{\"items\":[\"a\\u0000b\"]}";
    qjson_t doc=qjson_load(file);
    qjson_type_t *v=qjson_find(doc.root,"items[0]");
    int ok=v&&*v==QJSON_STRING&&((qjson_string_t *)v)->size==3;
    qjson_unload(&doc);
    return ok?0:1;
}
~~~

- `qjson_integer_t.v` 使用 `int64_t`。不带小数点和指数且在有符号 64 位范围内的整数在 Windows x64 上也能精确解析，转为 `confc_t` 时保留原值。超出范围的整数按 `double` 保存，可能舍入。升级后请重新编译库和调用方。
- `qjson_load(char *file)` 接受以 NUL 结尾的可写 JSON 文本。解析失败时 root 为 NULL，输入仍可能被修改。键和字符串值直接指向原缓冲区，转义原地解码。节点和容器单独分配。卸载前请保持缓冲区有效且不修改，`qjson_unload` 不释放缓冲区。
- 对象按输入顺序保存，重复键查找取最后一项。`qjson_find` 用 JS 风格路径：对象键用 `.` 分段，数组元素写成 `[下标]`（如 `items[0]`、`items[-1]`），下标从 0 开始，负数从末尾倒数，不支持 `*` / `?` 通配符，找不到返回 NULL。空键、含 `.` / `[` 或 NUL 的键可遍历 `qjson_object_t.pairs` 并按 `key_size` 比较。字符串值按 `qjson_string_t.size` 读取。
- 在 qjson.h 前包含 rbtree.h 可用 `qjson_cache_t`。用 `qjson_init_cache(&cache,capacity,max_age)` 初始化，`qjson_find_with_cache(&doc,&cache,path)` 查找，`qjson_cache_trim(&cache)` 清理过期项。容量和期限为 0 表示不限。缓存复制查询路径并借用节点，每份文档单独使用，卸载前调用 `qjson_free_cache(&cache)`。
- 在 confc.h 前包含 qjson.h 可用 `confc_from_qjson(&doc)` 深拷贝为独立的 `confc_t`。转换后键有序，重复键取最后一项。键含 NUL 或分配失败时返回空树。用 `confc_unload` 释放副本。

## 固定宽度整数

`number.h` 的 `num128_t` / `num256_t` / `num512_t` 分别保存 2 / 4 / 8 个 64 位字，`v[0]` 是最低字。在一个 `.c` 文件里定义 `NUMBER_IMPLEMENTATION` 后包含该头文件即可使用。

- `num128_add` / `num128_sub` / `num128_mul` / `num128_div`、`num128_left` / `num128_right` 是 128 位的接口；把前缀换成 `num256_` / `num512_` 即对应 256 / 512 位。
- 加减乘按位宽取模，除法向零截断，右移是算术右移。移位数不小于位宽时左移得 0，右移按符号补全 0 或 1。除零返回 1 并保留被除数，其余运算返回 0。
- 通用宽度接口 `num_fixed_zero` / `num_fixed_negative` / `num_fixed_negate`、`num_fixed_add` / `num_fixed_sub` / `num_fixed_mul` / `num_fixed_div`、`num_fixed_left` / `num_fixed_right` 直接操作 `uint64_t` 数组，`n` 为 64 位字个数（1..`NUM_FIXED_MAX_WORDS`，最多 512 位）。`num_fixed_mul` 不分配内存，没有返回值。
- 低层辅助接口也已公开：`num_fixed_mul_word`、`num_fixed_add_product`、`num_fixed_ge` / `num_fixed_sub_ext`、`num_fixed_shift_in`、`num_fixed_udiv`、`num_fixed_left_bits` / `num_fixed_right_bits` 及对应的 `_scalar` 版本。它们要满足头文件注释里的前提：`num_fixed_ge` 的 `a` 有 `n+1` 字、`num_fixed_udiv` 的 `q` 已清零且不能与输入重叠、`y` 非零、移位 `bits` 在 1..63 之间。
- 编译目标支持 SSE2 时，移位使用 128 位 SSE2 向量化；SSE3 / SSE4 / AVX1 目标同样定义 `__SSE2__`，沿用该路径。加减乘除仍为标量实现：SSE2 与 AVX1 没有 64 位多字进位 / 乘除可用的宽整数 SIMD 指令，强行拆成向量反而会变慢。`-U__SSE2__` 或 `-mno-sse2` 可走纯标量路径。

## 无符号大数与大端转换

`number.h` 的 `num_bn_t` 保存最多 4096 位无符号整数，内部 `d[0]` 为最低 32 位字。与外部交换数据时使用大端字节序。

- `num_bn_read_be(p,n)` 读取最多 512 字节，高位补零。`num_bn_write_be(p,n,&x)` 写出低 n 字节，短缓冲区会截去高位。传入空指针或超过 512 字节时读取返回零，写入不操作。
- `num_bn_sub`、`num_bn_is_zero` 和 `num_bn_select` 分别提供带借位返回值的减法、判零和条件选择。宽度 w 以 32 位字计，最多 128 个字。
- `num_mod_init(&f,m,n)` 从无前导零的大端奇数初始化 `num_mod_t`，要求模数大于 1，成功返回 0，非法返回 1。仅在成功后使用上下文。`num_mod_valid` 检查值是否在 1 到模数减 1 之间。`num_mod_add` 和 `num_mod_sub` 要求输入已约减。`num_mod_reduce_once` 只对小于两倍模数的值做一次条件减法。
- `num_mont_mul(&f,&x,&x,&f.rr)` 将已约减的 x 转入 Montgomery 域。在域内用 `num_mont_mul` 乘法、`num_mont_pow` 模幂、`num_mont_inv_prime` 素数模求逆，最后用 `num_mont_decode(&f,&x)` 转回普通整数。指数使用普通表示的低 bits 位，最多 4096 位。求逆要求调用者保证模数为素数，零输入映射为零。

## passwd.h 编码、校验与加密

在一个 `.c` 文件中定义 `PASSWD_IMPLEMENTATION` 后包含 `passwd.h`，链接 libcds 时省略实现宏。旧的 `pwd_` 前缀统一改为 `pas_`。长度以字节计，输入指针不能为空。返回指针的函数失败时返回 NULL，成功时由调用者用 `free` 释放。校验函数匹配返回 1，否则返回 0。

- `pas_hex_encode(s)` 和 `pas_hex_decode(s)` 处理 NUL 结尾的字符串。十六进制输出大写，解码忽略大小写。将 hex 换成 base32、base64、base64url 或 url 可使用其他编码。Base32、Base64 输出带填充，Base64URL 输出无填充，解码接受省略填充并检查尾位。URL 按组件编码，空格编码为 %20，解码保留加号。
- `pas_pem_encode(s,label)` 和 `pas_pem_decode(s,label)` 处理单个 PEM 块，标签如 `CERTIFICATE`。正文每行最多输出 64 个字符，解码接受 LF 和 CRLF，不解析证书内容。
- Base64、Base64URL、URL、PEM 支持二进制输入，如 `pas_base64url_decode_ex(data,len,&out_len)` 和 `pas_pem_encode_ex(data,len,label,&out_len)`。输出附加 NUL，长度不含它，可传 NULL 忽略长度。`pas_base64url_check(data,len)`、`pas_url_check(data,len)` 和 `pas_pem_check(data,len,label)` 检查能否解码。
- `pas_sha256(data,len)` 返回小写十六进制摘要，`pas_sha256_check(data,len,expected)` 接受大小写十六进制。可替换为 md5、sha1、sha224、sha384、sha512。MD5 和 SHA-1 仅供兼容。
- `pas_crc16`、`pas_crc32`、`pas_crc32c`、`pas_crc64` 接受 data 和 len，分别返回 IBM-3740、ISO-HDLC、Castagnoli、ECMA-182 的无符号整数校验值。对应的 `_check` 第三个参数为期望整数。CRC 只检查意外损坏。
- `pas_aes_encode(data,len,key,key_len,nonce,&out_len)` 使用 AES-GCM，密钥为 16、24 或 32 字节。同一密钥下每次加密必须使用不同的 12 字节 nonce，并单独保存。输出为二进制密文后接 16 字节认证标签，不含 nonce，无附加认证数据。`pas_aes_decode` 参数相同，传入含标签的总长度，认证失败返回 NULL。`pas_aes_check` 省略最后一个参数，只验证标签。
- `pas_random_secure(buf,len)` 填满缓冲区返回 1，失败返回 0。x86 GCC/Clang 启用 `-mrdseed` 时先检查 CPU 并尝试 RDSEED，再使用系统随机源（Linux getrandom、Unix /dev/urandom、Windows BCryptGenRandom，Windows 需链接 bcrypt）。`pas_random(buf,len)` 在安全来源全部失败时使用时间种子填充并返回 -1，结果可预测且可能重复。生成密钥时只用安全接口并检查返回值。

### 通用认证加密接口

`pas_cipher_algorithm_t` 保存算法类型 `type`、密钥长度 `key_len` 和 `encode`、`decode` 回调。内置描述为 `pas_aes128_gcm`、`pas_aes192_gcm`、`pas_aes256_gcm`，密钥长度分别为 16、24、32 字节。算法描述在使用期间须保持有效且只读。每个 `pas_cipher_t` 单独保存算法指针和最多 32 字节的密钥副本。

```c
pas_cipher_t cipher={0};
if(!pas_cipher_init(&cipher,&pas_aes256_gcm,key,32)){
    return 1;
}
size_t n=0,m=0;
unsigned char *encrypted=pas_cipher_encode(&cipher,data,len,nonce,NULL,0,&n);
unsigned char *plain=NULL;
if(encrypted){
    plain=pas_cipher_decode(&cipher,encrypted,n,nonce,NULL,0,&m);
}
pas_cipher_clear(&cipher);
free(encrypted);
if(!plain){
    return 1;
}
/* 按 m 字节使用解密结果。 */
free(plain);
```

`pas_cipher_init` 成功返回 1，失败返回 0 且不改变原上下文。加解密结果由调用者 free，失败返回 NULL。示例中的 nonce 为 12 字节，同一密钥下每次加密都必须使用新的值。需要附加认证数据时将两处 `NULL,0` 换成同一份 AAD 和字节长度。`pas_cipher_clear` 清除上下文里的密钥副本，不清理调用者原始密钥。

### TLS 1.2 / 1.3 密码算法

**使用 P-256、ECDH、ECDSA 或 RSA 时，必须在首次包含 `passwd.h` 前包含 `number.h`。** 声明和实现均按这个顺序启用。未包含 `number.h` 时，这些接口不可用，其他算法仍可独立使用。直接编译源码时，在一个 `.c` 中定义 `NUMBER_IMPLEMENTATION` 并包含 `number.h`，允许和 `PASSWD_IMPLEMENTATION` 分处不同文件。联用 `darray.h` 时顺序为 `darray.h` → `number.h` → `passwd.h`。

`passwd.h` 提供 SHA-256 和 SHA-384 套件的基础运算。直接使用基础运算时，调用者负责握手、转录消息、记录序号和 nonce 构造、证书链与身份验证。除 GCM 和 TLS 记录的分配接口外，下列函数由调用者提供独立输出缓冲区，成功返回 1，失败返回 0。失败时丢弃输出。密钥、摘要、签名和共享秘密都按二进制传递。

| 用途 | 接口与约定 |
|---|---|
| TLS 1.3 记录 | `pas_tls13_keys(&keys,secret)` 从 32 字节流量秘密初始化 `pas_tls13_keys_t`（成功 1）。`pas_tls13_encode(&keys,type,data,len,&size)` 生成带 5 字节头的完整记录，`pas_tls13_decode(&keys,&type,record,len,&size)` 认证、解密并去掉内部类型和填充。两者成功返回需 free 的缓冲区，size 为有效字节数，失败返回 NULL。 |
| 记录认证加密 | `pas_aes_encode_ex`、`pas_aes_decode_ex` 在 nonce 后、out_len 前增加 aad、alen。`pas_aes_check_ex` 省略 out_len。无附加数据传 NULL、0。TLS 1.3 的 AAD 包括完整的 5 字节密文记录头。 |
| 摘要和消息认证 | `pas_sha256_raw(data,len,out)`、`pas_hmac_sha256(key,k,data,n,out)` 输出 32 字节。 |
| TLS 1.2 | `pas_tls12_prf(key,k,label,seed,n,out,len)` 使用 P_SHA256。label 为 NUL 结尾字符串，计算时不含末尾 NUL。 |
| HKDF-SHA256 | `pas_hkdf_extract(salt,slen,ikm,n,out)` 输出 32 字节 PRK。`pas_hkdf_expand(prk,info,n,out,len)` 最多输出 8160 字节。 |
| TLS 1.3 | `pas_tls13_expand_label(secret,label,ctx,n,out,len)` 自动添加 `tls13 ` 前缀，ctx 是原始上下文。`pas_tls13_derive_secret(secret,label,messages,n,out)` 对输入的握手转录字节计算 SHA-256，空转录传 `"",0`，输出 32 字节。 |
| ECDHE | 每次握手用 `pas_p256_keygen(priv,pub)` 生成新密钥。私钥为 32 字节大端，公钥为 65 字节未压缩点。`pas_p256_public(priv,pub)` 导出公钥。`pas_p256_ecdh(priv,peer,out)` 检查对端点并输出 32 字节共享秘密。读取网络数据时先检查 peer 长度恰为 65。 |
| ECDSA | `pas_ecdsa_sha256_sign(priv,data,n,sig,&len)` 需要至少 72 字节签名缓冲区，返回实际 DER 长度。`pas_ecdsa_sha256_verify(pub,data,n,sig,len)` 验证 DER 签名。 |
| RSA | `pas_rsa_pss_sha256_sign(mod,bytes,e,priv,data,len,sig)` 和 `pas_rsa_pss_sha256_verify(mod,bytes,e,data,len,sig,slen)` 使用 MGF1-SHA256 和 32 字节盐。将 pss 换成 pkcs1 可处理 PKCS#1 v1.5 签名。模数长度 bytes 为 256 至 512 的 4 字节倍数，最高位置 1。模数、私有指数和签名均为 bytes 字节大端，公有指数为 32 位无符号整数。 |

`pas_tls13_suite_t` 记录套件编号、摘要长度、对称密码描述、摘要和 HMAC 回调。选择内置套件 `&pas_tls13_aes128_gcm_sha256` 或 `&pas_tls13_aes256_gcm_sha384`，分别使用 32 或 48 字节的流量秘密和摘要。套件编号见 [RFC 8446 附录 B.4](https://www.rfc-editor.org/rfc/rfc8446.html#appendix-B.4)。`pas_tls13_keys_ex(&keys,suite,secret)` 初始化对应记录状态。`pas_tls13_expand_label_ex` 和 `pas_tls13_derive_secret_ex` 将 suite 放在原参数列表之前，派生秘密的输出缓冲区至少为 `suite->hash_len` 字节。不带 `_ex` 的原接口继续使用 SHA-256。记录状态的密钥字段由 `keys.key` 移至 `keys.cipher.key`。结构体布局已变化，升级时需重新编译库及使用方。

记录接口的 type 为 unsigned char，取 21（警报）、22（握手）或 23（应用数据）。按 [TLS 1.3 记录格式](https://www.rfc-editor.org/rfc/rfc8446.html#section-5.2) 处理。每个方向、握手阶段和应用阶段分别使用独立的流量秘密和状态，序号从 0 开始，成功后自动递增。不得复制状态重用序号或用同一秘密重新初始化。单条明文最多 16384 字节，每把密钥最多处理 2^24 条记录。失败时终止该连接。

签名接口内部对消息做一次 SHA-256。TLS 1.3 的 CertificateVerify 使用 RSA-PSS 或 ECDSA，PKCS#1 v1.5 仅用于证书签名验证。RSA 接口接收已有密钥参数，不解析 PEM 或生成密钥。私钥运算未经独立侧信道审计，RSA 未实现盲化，避免用于生产密钥。

为兼容历史数据，`pas_hmac_sha1` 输出 20 字节，`pas_aes128_cbc_encode(data,n,key,iv,out)` 和 `pas_aes128_cbc_decode` 处理整块数据，key 和 iv 各 16 字节，输出 n 字节，不负责填充或认证。根据 [RFC 10015 §4](https://www.rfc-editor.org/rfc/rfc10015.html#section-4)，TLS 1.2 不再协商静态 RSA 密钥交换。TLS 1.3 基础算法要求见 [RFC 9846 §9.1](https://www.rfc-editor.org/rfc/rfc9846.html#section-9.1)。

## HTML 解析

在一个 `.c` 文件中定义 `MARKUPLANG_IMPLEMENTATION` 后包含 `markuplang.h`，其他调用文件直接包含头文件。链接 libcds 时直接包含头文件即可。在线阅览可打开 [HTML 解析参考页](docs/html/markuplang.html)。

- `html_load(filename)` 从文件读取，`html_load_from(text)` 从以 `\0` 结尾的字符串读取。成功时返回 `html_t *`，由调用方用 `html_unload` 释放。空输入返回空树。读取失败、语法错误或内存分配失败时返回 `NULL`。可定义 `MARKUPLANG_DEBUG_OUTPUT` 查看错误日志。
- `html_t.elements` 按源文件顺序保存根节点。`HTML_ELEMENTS` 节点用 `tag` 保存标签名、用 `attr` 和 `size` 保存属性、用 `content` 和 `content_size` 保存子节点。`HTML_STRING` 节点用 `text` 保存文本，保留空白。标签名和属性名中的 ASCII 大写字母会转成小写。重复属性保留首项，省略值时属性的 `content` 为 `NULL`，显式空值为 `""`。
- 支持单双引号和无引号属性值、空元素及 `/>`、注释和 DOCTYPE。注释和 DOCTYPE 在解析时跳过。`script`、`style` 等元素的正文保留原文，`title`、`textarea` 的正文仍解码字符引用。文本和属性支持带分号的十进制、十六进制字符引用，以及 `amp`、`lt`、`gt`、`quot`、`apos`、`nbsp`、`copy`、`reg`、`trade`、`ndash`、`mdash`、`hellip`。其余引用原样保留。
- 解析按标签嵌套构建树，最多嵌套 256 层。支持段落、列表项和定义列表项（`p`、`li`、`dt`、`dd`）的常见隐式闭合。带引号的属性值后允许紧接下一个属性，空元素的多余结束标签会被忽略。`<button/>` 按按钮开始标签处理，按钮文字保留到 `</button>`。其余元素仍按显式嵌套解析，尚未实现完整浏览器纠错规则和 SVG/MathML 命名空间。文件按字节读取，支持 UTF-8 BOM，且不做编码转换。

## XML 解析

XML 接口和 qjson 一样在原地解析，字符串不复制：

~~~c
#define MARKUPLANG_IMPLEMENTATION
#include "markuplang.h"
#include <string.h>

int main(void){
    char file[]="<root><item id=\"1\">a &amp; b</item></root>";
    xml_t doc=xml_load(file);
    xml_type_t *v=xml_find(doc.root,"root.item.@id");
    int ok=v&&*v==XML_STRING&&strcmp(((xml_string_t *)v)->str,"1")==0;
    xml_unload(&doc);
    return ok?0:1;
}
~~~

- `xml_load(char *file)` 接受以 NUL 结尾的可写 XML 文本（`xml_load_from` 是它的等价别名）。解析失败时 `root` 为 `NULL`，输入仍可能被修改。标签、属性名、属性值和文本都直接指向原缓冲区，字符引用原地解码；节点、属性和子节点数组单独分配。卸载前须保持缓冲区有效且不修改，`xml_unload` 不释放缓冲区。
- 元素节点的 `items` 按源顺序保存子元素和文本节点，`attrs` 按源顺序保存属性；标签和属性名区分大小写，不做小写转换。文本节点包含源文件里的空白。支持 XML 声明、注释、DOCTYPE、处理指令、CDATA、单双引号属性、`&amp;` / `&lt;` / `&gt;` / `&quot;` / `&apos;` 和十进制 / 十六进制字符引用；未知引用原样保留，非法数字引用替换为 U+FFFD。最多嵌套 256 层。
- `xml_find(root,path)` 的路径用 `.` 分段：段是子元素标签名（重复标签用 `[下标]` 选，负数从末尾倒数；不带下标取最后一个），`@属性名` 取属性值（没有同名子元素时也可直接写属性名），`#text` 取文本节点。路径开头可以省略根元素自己的标签名。找不到返回 `NULL`。
- 在 `markuplang.h` 前包含 `rbtree.h` 可用 `xml_cache_t`，接口与 `qjson_cache_t` 相同：`xml_init_cache` / `xml_find_with_cache` / `xml_free_cache` / `xml_cache_trim`。
- 在 `confc.h` 前包含 `markuplang.h` 可用 `confc_from_xml(&doc)` 深拷贝为独立的 `confc_t`：根元素作为根表里的一个键，属性作为键，重复子元素合并为数组；元素只有文本（无属性和子元素）时直接转为字符串，混合内容里的非空白文本放在 `"#text"`。空元素转为空字符串。用 `confc_unload` 释放副本。`confc_load` 也据此把 `.xml` 文件按扩展名加载为 `confc_t`。

## Markdown 解析

与 HTML 共用 `markuplang.h` 和 `MARKUPLANG_IMPLEMENTATION`。`markdown_load(filename)` 读取文件，`markdown_load_from(text)` 读取以 `\0` 结束的字符串。成功返回独立的 `html_t *`，空输入返回空树。参数为空指针、文件读取失败、文件含 NUL、分配失败或元素嵌套超过 256 层时返回 `NULL`。

```c
html_t *doc=markdown_load_from("# 标题\n\n正文含 **粗体**");
if(doc){
    /* 两个根节点分别为 h1 和 p，p 的第二个子节点为 strong。 */
    html_unload(doc);
}
```

- 支持一到六个 `#` 的标题、段落、分隔线（`---`、`***`、`___`）、单层引用（`>`）和列表（`-`、`+`、`*` 或数字加点）。连续同类列表行生成一个 `ul` 或 `ol`，每行一个 `li`，忽略起始编号。连续段落行或引用行用换行符连接，引用内容直接放在 `blockquote` 下。
- 三个以上反引号或波浪号围起的代码生成 `pre` 下的 `code`，忽略语言标记，未闭合时读取到末尾。支持 UTF-8 BOM，CRLF 和 CR 统一为 LF。
- 行内支持星号或下划线强调和加粗、双波浪号删除线、单反引号代码、`[文字](地址)` 和 `![说明](地址)`，分别映射为 `em`、`strong`、`del`、`code`、`a[href]` 和 `img[src,alt]`。可用反斜杠转义常用标记。原始 HTML 和实体保留为文本，链接地址未经安全过滤。
- 仅支持上述子集。行内标记按行寻找首个匹配的结束符，不处理复杂嵌套、链接标题、嵌套括号地址、表格、缩进层级或完整 CommonMark 规则。

## 安装及使用

首先，确保电脑上有可用的git和可以连接至[github](https://github.com)的网络

然后，执行以下命令获取CDS
```sh
git clone https://github.com/lupupulu/CDS.git
```

CDS可以选择编译成静态库、共享库或直接使用

但无论如何，都必须将头文件（即 arena.h、darray.h、confc.h、input.h、rbtree.h、markuplang.h、qjson.h、number.h、passwd.h、chttp.h）放到一个可以被识别的文件夹

*建议直接复制CDS文件夹到项目源码目录下，而如果需要全局的支持的话，对于linux，建议在/usr/local/include内创建CDS文件夹并复制头文件到其中，或者也可以复制到/usr/include，当然不建议用户那么做*

### 编译

如需编译，首先确保电脑上已经安装好支持C99的C编译器和用于创建档案的工具，如果不确定，执行
```sh
cc -v
```
如果输出版本信息则已经安装

*有必要说明的是：开发者所用的编译器为gcc 16.2.1，如果后续出现编译问题尝试切换到最新的gcc解决，尝试后若还是无法解决，请具体描述问题提交到[github页面](https://github.com/lupupulu/CDS/issues)*

然后执行

```sh
make          # 同时生成 libcds.a 和 libcds.so
make static   # 只生成 libcds.a
make shared   # 只生成 libcds.so
make clean    # 删除库文件、docs/ 和 build/
```

把目录下的 libcds.so 和 libcds.a 文件复制到你想要的位置。链接时用 `-L<库目录> -lcds -pthread`；如果使用共享库，运行时还需要让动态链接器找到它（例如设置 `LD_LIBRARY_PATH`，或安装到 /usr/local/lib 后执行 `ldconfig`）。

*对于linux，一般在/usr/local/lib，或者也可以复制到/usr/lib或/lib，当然不建议用户那么做*

### Windows 库

使用 GNU Make 4.3 或更高版本。Linux 下安装 MinGW-w64 交叉工具链后执行

```sh
make windows          # 同时生成静态库、DLL 和导入库
make windows-static   # 只生成静态库
make windows-shared   # 生成 DLL 和导入库
```

默认工具为 `x86_64-w64-mingw32-gcc` 和 `x86_64-w64-mingw32-ar`。可设置 `MINGW_PREFIX` 或分别指定 `WIN_CC`、`WIN_AR`。切换目标架构或工具链前先移走旧的 `build/windows/`。本机和交叉编译可以同时执行，例如 `make -j4 libs windows`。

在 Windows 的 cmd.exe 中，将 MinGW-w64 的 bin 目录加入 PATH，确认 `gcc`、`ar`、`mingw32-make` 可用。在仓库根目录执行

```bat
mingw32-make
mingw32-make static
mingw32-make shared
mingw32-make docs
```

Windows 上默认目标和 `libs` 等价于 `windows`，直接调用本机 GCC 和 ar。库构建无需 Python 或 MSYS Bash。两种构建方式都输出到 `build/windows/`。

| 文件 | 用途 |
|---|---|
| `libcds.a` | 静态链接，例如 `gcc main.c build/windows/libcds.a -lbcrypt -o app.exe` |
| `libcds.dll.a` | DLL 导入库，例如 `gcc main.c build/windows/libcds.dll.a -o app.exe` |
| `cds.dll` | 动态链接时放到 app.exe 同目录或 PATH 中 |

`clean` 会删除整个 build 和 docs 目录，包括两种平台的中间文件及已生成的文档。

### 直接使用

**与 `confc.h`、`input.h`、`number.h` 或 `passwd.h` 联用时，必须把 `darray.h` 放在这些头文件最前面。** 这些模块看到 `darray.h` 的声明后就会调用公共的 `da_*` 函数。直接使用源码时，在且仅在一个 `.c` 文件中先定义 `DARRAY_IMPLEMENTATION` 再包含 `darray.h`，否则链接时会缺少实现。其他文件只需先包含 `darray.h`。链接 libcds 时无需定义实现宏。

在 POSIX 系统上使用全部模块时，编译参数包含 `-D_POSIX_C_SOURCE=200809L -pthread`。

```c
#define ARENA_IMPLEMENTATION
#include "arena.h"

#define DARRAY_IMPLEMENTATION
#include "darray.h"

#define RBTREE_IMPLEMENTATION
#include "rbtree.h"

#define QJSON_IMPLEMENTATION
#include "qjson.h"

#define MARKUPLANG_IMPLEMENTATION
#include "markuplang.h"

#define CONFC_IMPLEMENTATION
#include "confc.h"

#define NUMBER_IMPLEMENTATION
#include "number.h"

#define PASSWD_IMPLEMENTATION
#include "passwd.h"

#ifndef _WIN32
#define INPUT_IMPLEMENTATION
#include "input.h"
#endif

#define CHTTP_IMPLEMENTATION
#include "chttp.h"
```

要用 `confc_from_xml` 或让 `confc_load` 识别 `.xml`，必须让 `markuplang.h` 在 `confc.h` 之前被包含（`cds.c` 已按这个顺序写）；反过来包含时 `.xml` 会和其他未识别后缀一样按 INI 读取。

### 文档

仓库跟踪 HTML 和 CHM 工程文件，运行 `make docs` 后可在本地打开 CHM。

- `docs/html/index.html`：HTML 入口
- `docs/html/<header>.html`：每个头文件的总览页
- `docs/html/<header>/<symbol>.html`：每个函数 / 结构体 / 枚举 / typedef / 宏一页
- `docs/CDS.chm`：CHM 参考手册，目录层次和 HTML 页面一致

需要重新生成时执行：

```sh
make docs   # 生成 HTML 并编译 docs/CDS.chm
make html   # 只生成 HTML 和 CHM 工程文件
make chm    # 必要时生成 HTML，然后编译 CHM
```

生成文档需要 Python 3.11+（使用标准库 tomllib）和 Doxygen。编译 CHM 还需要 Free Pascal 的 chmcmd。Windows 下将上述命令中的 `make` 换成 `mingw32-make`，默认调用 `python`，其他平台默认调用 `python3`。可用 `PYTHON`、`DOXYGEN`、`CHMCMD` 指定程序路径，例如 `mingw32-make docs CHMCMD=C:/FPC/3.2.2/bin/i386-win32/chmcmd.exe`。没有 chmcmd 时可单独构建 `html`。

## 兼容性

开发平台是Arch Linux，macOS上也测试过，优先保证以上平台

已在 Windows 10 x64 虚拟机中使用 MinGW-w64 GCC 16.2 和 mingw32-make 4.4.1 构建库及文档，并分别运行了原生和 Linux 交叉编译的静态、动态链接测试程序。`cds.c` 保留 arena、darray、rbtree、qjson、confc、markuplang、number、passwd 和 chttp 的纯 C99 消息与帧接口。Windows 下的限制如下。

- `chttp.h` 的地址、DNS、证书验证、客户端与服务端接口需要 POSIX.1-2008 和 pthread。Windows 静态链接使用 `-lbcrypt`。
- `input.h` 依赖 POSIX 终端接口（termios、poll），`_WIN32` 构建不编入整个 input 模块。
- `ini_write_fd` 在 Windows 和 BeOS 上默认不声明也不编译（`CONFC_POSIX_IO` 为 0）。可用 `ini_write` 写入 FILE 流。
- 路径中的 `~` 优先展开为 USERPROFILE，未设置或为空时使用 HOME。Windows 不查询其他用户的主目录，`~用户名` 保留原文。仍支持 `$VAR` 和 `${VAR}`。

*Arch Linux执行以下命令获取所需依赖`sudo pacman -S base base-devel`*

## 许可证

采用MIT许可证，具体信息在[LICENSE](LICENSE)中

## 反馈与贡献

如遇到问题，请记录
- 所使用的操作系统及版本
- 使用的C编译器
- 遇到的具体问题（编译不通过/内存溢出/越界/崩溃等）

当然你也可以提供
- cpu型号
- 存在问题的项目

以帮助我们改进

问题提交到[github页面](https://github.com/lupupulu/CDS/issues)

我们欢迎任何开发者的贡献，但请确保您的贡献满足以下要求
- 可以使用MIT许可证分发
- 满足C99标准
- -Wall无警告或错误
- 确保在O2/O3和LTO优化下不发生行为改变
- 明确说明该修改是否会导致原有的函数声明和结构体发生改变
