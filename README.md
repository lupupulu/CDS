# CDS

这是一个小型的C语言工具库，采用C99标准

**开发中**

**注意⚠️：函数声明，结构体等仍可能变化，请不要随意更新版本，这可能导致您的项目无法编译**

## 功能

1. darray.h：动态数组
2. confc.h：提供对ini、toml、yaml、json的解析和一些用于寻找配置文件的函数
   - json严格遵循RFC 8259：注释、尾逗号、单引号、NaN/Infinity、字符串里的裸控制字符和非法UTF-8都不接受；语法错误时整棵树作废，`json_load` / `json_load_from_memory` 返回`root`为`NULL`的空树（打开`CONFC_DEBUG_OUTPUT`可以看到出错位置）
   - toml / yaml / json共用一套树：`confc_type_t` / `confc_pair_t` / `confc_array_t` / `confc_table_t` / `confc_t`，查找用`confc_find(root,"a.b.0")`，存取用`confc_take_*` / `confc_is_null` / `confc_lookup_table` / `confc_add_pair`（返回0成功、1失败，value失败时也会被释放）；`toml_type_t` / `yaml_type_t` / `json_type_t`等旧名字是它们的别名，`TOML_STRING` / `YAML_MAPPING` / `JSON_OBJECT`等标签是宏
   - 表里的键统一按key升序保存、查找用二分：yaml / json不再保持插入顺序，`yaml_add_pair` / `json_add_pair`插入的位置由key决定
   - 统一枚举有9个值：旧代码里覆盖了本格式全部标签、又没有`default`的`switch`会多出`-Wswitch`提示
   - ini可以转成共用的树：`confc_from_ini(&ini)`——每个段一个子表，根层的键直接放根表，值一律是字符串（INI没有类型）；结果持有自己的拷贝，用完`confc_unload(&doc)`
   - json的已知限制：嵌套最多256层；重复键保留最后一个；放不进`long`的整数按浮点保存；开头的UTF-8 BOM会被忽略
   - 带缓存的查找（可选）：要先`#include "rbtree.h"`再`#include "confc.h"`（直接使用时在同一个`.c`里定义`RBTREE_IMPLEMENTATION`，链接libcds时不用），此时ini / toml / yaml / json各有一组`init_cache` / `find_with_cache` / `free_cache` / `cache_trim`；缓存里没有的键才去文档里找，查过文档的键都会存进缓存（没找到的记成空值），下次连文档都不用再查
   - 缓存淘汰（默认不淘汰）：`xxx_init_cache(cache, capacity, max_age)` 里`capacity`是条目数上限（超了从最久没被查的删起）、`max_age`是"多少次查找没被查过就算超期"（逻辑时钟，每次查找加1），0表示不限制；`xxx_cache_trim(cache)`显式清一次超期条目并返回删掉的条数，存新条目时也会顺带清一次；上限和期限只能在init时给，要改先`free_cache`再`init_cache`
   - 缓存类型`xxx_cache_t`是`{rbtree_t tree; clock; capacity; max_age}`（不是裸的`rbtree_t`）；缓存里存的是指向文档里那个值的指针，文档被改动或卸载之后缓存就失效了（缓存里的"没找到"也一样：文档后来补上了这个键，也要`free_cache`或等它被淘汰之后才会重新查）；缓存必须先`init_cache`再用，要复用或改上限先`free_cache`；`file`为`NULL`时没有文档可查，不往缓存里记
3. input.h：输入模块，部分兼容readline（需手动开启）
4. bitmap.h：位图
5. rbtree.h：红黑树，按键排序的键值对容器
   - 用法：`typedef rbtree_key_t(int,char *) kv_t;` 声明键值结构（key 必须排在前面），`rbtree_init(&t,sizeof(kv.key),sizeof(kv.value),cmp)` 传入键/值的字节数和比较函数；节点里存的是键值的拷贝，查找、插入、删除都是O(log n)
   - 返回码：`rbtree_insert` 0新增 / 1键已存在并覆盖了value / 127参数非法或分配失败；`rbtree_erase` 0成功 / 1键不存在；`rbtree_init`、`rbtree_clear` 0成功 / 1参数为NULL
   - `rbtree_find` 和 `rbtree_at` 返回节点里那份键值对的地址（归树所有，不要free）；`rbtree_size` 是节点总数，`rbtree_at(t,i)` 按比较函数的顺序取第i个（从0起）
   - 已知限制：键值负载按`size_t`对齐（64位下是8字节），对齐要求更高的类型不要直接当键值；没有迭代器，按名次取用`rbtree_at`

## 安装及使用

首先，确保电脑上有可用的git和可以连接至[github](https://github.com)的网络

然后，执行以下命令获取CDS
```sh
git clone https://github.com/lupupulu/CDS.git
```

CDS可以选择编译成静态库、共享库或直接使用

但无论如何，都必须将头文件（即darray.h confc.h input.h bitmap.h rbtree.h）放到一个可以被识别的文件夹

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

### 直接使用

对于小型项目建议直接使用，在需要的地方写入
```c
#define DARRAY_IMPLEMENTATION
#include "darray.h"

#define RBTREE_IMPLEMENTATION
#include "rbtree.h"

#define CONFC_IMPLEMENTATION
#include "confc.h"

#define INPUT_IMPLEMENTATION
#include "input.h"

#define BITMAP_IMPLEMENTATION
#include "bitmap.h"
```

当然并不是全部的文件都需要被包含，可以按照需求把一对define和include包含到项目，如果担心链接问题，请将以上部分单独写入一个文件中并将include改成头文件所在路径

其中confc.h、input.h建议先定义
```c
#define DARRAY_IMPLEMENTATION
#include "darray.h"
```
如果需要同时用到多个功能，务必先定义以上部分，除非你知道你在做什么

### 文档

仓库的 `docs/` 下保留了生成好的 HTML 和 CHM：

- `docs/html/index.html`：HTML 入口
- `docs/CDS.chm`：CHM 参考手册，每个 `.h` 一个页面

需要重新生成时执行：

```sh
make docs   # 生成 HTML 和 CHM 工程文件
make chm    # 生成 HTML 并编译 docs/CDS.chm
```

生成文档需要 python3 和 doxygen；编译 CHM 还需要 chmcmd（Free Pascal）。没有安装 chmcmd 时可以用 `CHMCMD=/path/to/chmcmd make chm` 指定。

## 兼容性

开发平台是Arch Linux，macOS上也测试过，优先保证以上平台

对于Windows，input的绝大部分功能不兼容，confc部分功能不兼容，只保证darray、bitmap和rbtree的兼容性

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
