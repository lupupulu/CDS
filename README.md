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

## 功能

1. darray.h：动态数组
2. confc.h：提供对ini、toml、yaml、json的解析、XML转换和一些用于寻找配置文件的函数
   - `confc_load(const char *filename)` 按最后一个后缀加载，忽略大小写。`.json`、`.toml`、`.yaml`、`.yml` 调用对应解析器；在 `confc.h` 前包含 `markuplang.h` 时，`.xml` 按 XML 解析并转换为共用树；其他后缀和无后缀文件按 INI 读取，值保留为字符串。已识别的格式解析失败时不会重试 INI。返回 `confc_t`，读取或解析失败时 `root` 为 `NULL`，空 INI 返回空表。用 `confc_unload(&doc)` 释放。
   - `confc_find_path` 和 `confc_ex_find_path` 在 Windows 上仅用 `;` 分隔目录列表，盘符中的冒号保留。同一路径内可混用 `\` 和 `/`，例如 `confc_find_path("C:\\cfg;D:/app\\cfg","app.toml")`。目标含路径分隔符或带盘符时直接检查目标。其他平台用 `:` 分隔目录，绝对路径直接检查。返回路径由调用者 free。
   - json严格遵循RFC 8259：注释、尾逗号、单引号、NaN/Infinity、字符串里的裸控制字符和非法UTF-8都不接受；语法错误时整棵树作废，`json_load` / `json_load_from_memory` 返回`root`为`NULL`的空树（打开`CONFC_DEBUG_OUTPUT`可以看到出错位置）
   - toml / yaml / json共用一套树：`confc_type_t` / `confc_pair_t` / `confc_array_t` / `confc_table_t` / `confc_t`，查找用`confc_find(root,"a.b[0]")`（JS风格路径：对象键用`.`分段，数组用`[下标]`，负数从末尾倒数；数组也兼容旧版`.0`这种非负下标写法，不支持`*` / `?`通配符），存取用`confc_take_*` / `confc_is_null` / `confc_lookup_table` / `confc_add_pair`（返回0成功、1失败，value失败时也会被释放）；`toml_type_t` / `yaml_type_t` / `json_type_t`等旧**类型**名字是它们的别名，`TOML_STRING` / `YAML_MAPPING` / `JSON_OBJECT`等标签是宏；函数别名已去掉，查找 / 存取 / 加键 / 卸载一律用`confc_*`；`toml_t` / `yaml_t` / `json_t` 都是`confc_t`的别名，根一律放在`root`里，卸载统一用`confc_unload`
   - 表里的键统一按key升序保存、查找用二分：yaml / json不再保持插入顺序，`confc_add_pair`插入的位置由key决定
   - INI、TOML、YAML 读写时保留注释，JSON 写出时忽略注释。首行开始的连续注释归文件，遇空行结束。之后的整行注释归下一个键，行尾注释归当前键，末尾无后继键的注释归文件。文件头和文件尾分别在 `doc.comment.before`、`doc.comment.eol`。内联容器中的注释可能移到容器前。INI 也接受分号开头的整行注释和空白后的分号行尾注释。
   - 共用树中的 `CONFC_COMMENT` 节点排在同名值之前，计入 `confc_table_t.size`。`confc_add_pair` 可单独插入或替换注释，`confc_find` 仍返回普通值。用 `confc_find_comment(root,"server.port")` 读取注释，遍历时用 `confc_take_comment` 检查节点。数组项的注释存放在 `comments` 中，不改变元素下标。
   - `confc_comment_t note={CONFC_COMMENT,"# 端口\n","# 默认值"};` 配合 `confc_set_comment(&doc,"server.port",&note)` 可为已有键设置注释。接口复制内容，键名传 `NULL` 表示文件，注释传 `NULL` 表示清除。INI 使用 `ini_find_comment`、`ini_set_comment`。升级后请重新编译库和调用方，手工构造结构体时请零初始化。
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

5. markuplang.h：HTML 文档和片段解析、XML 原地解析

6. qjson.h：在可写缓冲区中原地解析 JSON

7. arena.h：按生命周期分块分配的内存池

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

## 安装及使用

首先，确保电脑上有可用的git和可以连接至[github](https://github.com)的网络

然后，执行以下命令获取CDS
```sh
git clone https://github.com/lupupulu/CDS.git
```

CDS可以选择编译成静态库、共享库或直接使用

但无论如何，都必须将头文件（即 arena.h、darray.h、confc.h、input.h、rbtree.h、markuplang.h、qjson.h）放到一个可以被识别的文件夹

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

把目录下的 libcds.so 和 libcds.a 文件复制到你想要的位置。链接时用 `-L<库目录> -lcds`；如果使用共享库，运行时还需要让动态链接器找到它（例如设置 `LD_LIBRARY_PATH`，或安装到 /usr/local/lib 后执行 `ldconfig`）。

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
| `libcds.a` | 静态链接，例如 `gcc main.c build/windows/libcds.a -o app.exe` |
| `libcds.dll.a` | DLL 导入库，例如 `gcc main.c build/windows/libcds.dll.a -o app.exe` |
| `cds.dll` | 动态链接时放到 app.exe 同目录或 PATH 中 |

`clean` 会删除整个 build 和 docs 目录，包括两种平台的中间文件及已生成的文档。

### 直接使用

对于小型项目建议直接使用，在需要的地方写入
```c
#define DARRAY_IMPLEMENTATION
#include "darray.h"

#define RBTREE_IMPLEMENTATION
#include "rbtree.h"

#define MARKUPLANG_IMPLEMENTATION
#include "markuplang.h"

#define CONFC_IMPLEMENTATION
#include "confc.h"

#ifndef _WIN32
#define INPUT_IMPLEMENTATION
#include "input.h"
#endif
```

当然并不是全部的文件都需要被包含，可以按照需求把一对define和include包含到项目，如果担心链接问题，请将以上部分单独写入一个文件中并将include改成头文件所在路径

其中confc.h、input.h建议先定义
```c
#define DARRAY_IMPLEMENTATION
#include "darray.h"
```
如果需要同时用到多个功能，务必先定义以上部分，除非你知道你在做什么

要用 `confc_from_xml` 或让 `confc_load` 识别 `.xml`，必须让 `markuplang.h` 在 `confc.h` 之前被包含（`cds.c` 已按这个顺序写）；反过来包含时 `.xml` 会和其他未识别后缀一样按 INI 读取。

### 文档

仓库的 `docs/` 下保留了生成好的 HTML 和 CHM：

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

已在 Windows 10 x64 虚拟机中使用 MinGW-w64 GCC 16.2 和 mingw32-make 4.4.1 构建库及文档，并分别运行了原生和 Linux 交叉编译的静态、动态链接测试程序。`cds.c` 保留 arena、darray、rbtree、qjson、confc 和 markuplang。Windows 下的限制如下。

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
