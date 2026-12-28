# 核心分支解析：`feature/huffman-core`

本文档详细说明 `feature/huffman-core` 分支完成的工作，以及其中用到的核心数据结构、算法方法和工程防错设计。

## 1. 这个分支的提交脉络

下表按开发顺序列出四次核心实现提交。源码链接固定到 `cf63caf`，方便从任意分支对照阅读。

| 提交 | 内容概括 | 新增/涉及的关键文件 |
| :--- | :--- | :--- |
| `6f976b0` | 各工作分支共同起点：恢复全部 5 个头文件，以及频度统计、最小堆、哈夫曼建树和三组单元测试 | `include/*.h`、`src/freq.c`、`src/min_heap.c`、`src/huffman.c`、`tests/test_{freq,min_heap,huffman}.c` |
| `a3be211` | 实现高位优先（MSB-first）的位流读写及末尾零填充校验 | `src/bitstream.c`、`tests/test_bitstream.c` |
| `f21fff0` | 实现 HUF1 `freq` 模式归档、独立解压、统计分析与逐字节比对 | `src/codec.c`、`tests/test_codec.c` |
| `cf63caf` | 新增 HUF1 `tree`（前序树位流）模式，并与 `freq` 共享正文编解码 | `src/codec.c`、`include/codec.h`、`tests/test_codec.c` |

目前该分支尚未包含命令行入口 `src/main.c`、CMake 构建文件和日志基准测试脚本，这些内容按分工留给其他分支完成。

## 2. 五大核心模块原理详解

### 2.1 频度统计：`freq`

对应文件：[freq.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/freq.h)、[freq.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/freq.c)

- **核心数据结构**：`FreqTable` 内含一个固定长度的数组 `uint32_t count[256]`。因为 1 字节的取值范围恰好是 `0..255`，所以可以直接把**字节值本身当作数组下标**（类似计数排序/桶统计），每次统计只需一次数组访问，时间复杂度是 $O(N)$，额外空间是 $O(1)$（固定 1 KiB）。
- **为什么分块读取？**：`build_freq_table` 每次最多读取 `4096` 字节到局部栈缓冲区 `buffer[4096]`，而不是把整个文件一次性读入内存。这样即使面对几个 GiB 的大日志，内存占用也几乎不变。
- **二进制模式与防溢出**：
  - 使用 `"rb"` 打开文件，按原始字节处理，遇到 `'\0'` 或换行符都不会出错。
  - 单项计数用 `uint32_t`（上限 `UINT32_MAX` = 4,294,967,295），每次自增前先检查是否已达上限，避免无符号整数回绕成 `0`；如果溢出，返回 `FREQ_OVERFLOW`。
  - 文件总长度 `orig_size` 用 `uint64_t` 累加。因为 256 项计数之和最大也不超过 `256 * UINT32_MAX`，`uint64_t` 一定能安全装下。
  - 读取结束后同时检查 `ferror(input)` 和 `fclose(input)` 的返回值，确保不会把磁盘错误误认为正常文件结束；只有在全部成功后才把结果写回调用方的输出参数。

### 2.2 二叉最小堆：`min_heap`

对应文件：[min_heap.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/min_heap.h)、[min_heap.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/min_heap.c)

- **为什么需要最小堆？**：建哈夫曼树时，每一步都要从剩余节点中取出频度最小的 2 个节点合并，再把新生成的父节点放回去。如果每次都从头线性扫一遍数组找最小值，总复杂度是 $O(k^2)$；用二叉最小堆每次 `pop` 和 `push` 只需要 $O(\log k)$，建树总复杂度降到 $O(k \log k)$（这里 $k \le 256$ 是文件中不同字节的种数）。
- **数组表示与下标规则**：
  - 堆用固定数组 `items[256]` 实现完全二叉树，下标从 `0` 开始。
  - 对于位置 `pos`：父节点下标是 `(pos - 1) / 2`，左孩子是 `2 * pos + 1`，右孩子是 `2 * pos + 2`。
  - `min_heap_push`（上浮）：把新元素放在末尾，只要它比父节点小就把父节点下移，直到满足堆序。
  - `min_heap_pop`（下沉）：取出堆顶 `items[0]`，把末尾元素提到根附近，每轮和较小的孩子比较，让较小的孩子上移，直到满足堆序。
- **为什么容量 256 就够了？**：建树开始时最多放进 256 个叶子节点；之后每一轮合并都会弹出 2 个、压回 1 个，堆内元素数量严格净减 1，因此堆大小永远不会超过 256。
- **资源所有权设计（重要）**：
  - `HuffTree` 才是真正存放所有节点数据的地方（拥有节点池）。
  - `MinHeap` 只是“借用”了 `const HuffTree *tree` 的地址，数组 `items[]` 里只存节点在节点池里的下标 `HuffIndex`。
  - 这样入堆、出堆和交换位置时只需搬运 2 字节的下标，不用复制整个结构体，也没有指针悬垂或重复释放问题。
- **同频决胜规则（确定性排序）**：
  - 比较函数 `precedes(tree, a, b)` 先比较 `weight`；如果两个节点权重相等，再比较 `order_id` 升序。
  - 这样做非常关键：同一份输入无论在哪个平台、哪个进程建树，甚至在 `freq` 模式下压缩端和解压端分别建树，都能得到**完全一模一样的哈夫曼树和码表**。

### 2.3 哈夫曼树与码表：`huffman`

对应文件：[huffman.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/huffman.h)、[huffman.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/huffman.c)

- **静态节点池（不用 `malloc`）**：
  - 一棵有 $k$ 个叶子节点的满二叉树（每个内部节点恰好有两个孩子），内部节点恰好有 $k - 1$ 个，节点总数是 $2k - 1$。
  - 因为字节种数最多 256，所以节点总数最多 `2 * 256 - 1 = 511`（`HUFF_MAX_NODES`）。
  - `HuffTree` 直接内置 `HuffNode nodes[511]` 数组，用 `HUFF_NONE`（`UINT16_MAX`）表示“空孩子”或“空树根”。整个建树和生成码表过程**零动态内存分配**，彻底避免内存泄漏和碎片。
- **建树步骤（`build_huffman_tree`）**：
  1. 清空 `tree->count = 0`、`tree->root = HUFF_NONE`，初始化借用该树的 `MinHeap`。
  2. 遍历 `0..255`：跳过频度为 `0` 的字节；每遇到非零字节，先在 `tree->nodes[index]` 填好叶子信息（`weight`、`order_id = b`、`symbol = b`、左右孩子为 `HUFF_NONE`）并更新 `count`，再调用 `min_heap_push` 入堆。
  3. 只要堆内节点数大于 `1`，就弹出两个最小节点：**先弹出的作为 `left`，后弹出的作为 `right`**，合并出一个新内部节点，其 `weight` 为两者之和、`order_id` 从 `256` 起递增，然后把新节点压回堆中。
  4. 最后若堆中还剩 1 个节点，弹出作为 `tree->root`；若堆原本为空（空文件），则保持空树状态返回成功。
- **DFS 生成码表（`generate_codes`）**：
  - 从 `tree->root` 开始深度优先遍历，递归时在 `path[255]` 数组里记录根到当前节点的路径：走左孩子记 `0`，走右孩子记 `1`。
  - 走到叶子时，把当前路径拷贝到 `map->codes[node->symbol].bits[0..len)`，其中 `len` 为路径长度。注意 `bits` 的每一项存的是**数字 `0` 或 `1`**，而不是字符 `'0'` 或 `'1'`，也不使用 `'\0'` 结尾。
  - 极端情况下树退化为斜树时，256 个叶子的最大深度是 `255`（`HUFF_MAX_BITS`），因此 `bits` 数组长度为 `255`。
  - **结构合法性防御**：遍历时用 `seen[]` 检测是否出现环或共享子树，检查 `code->len != 0` 防止重复叶子字节，检查是否只有一个孩子为 `HUFF_NONE`，并在最后确认 `state.visited == tree->count`（没有不可达的孤立节点）。
- **两个重要边界**：
  - **空文件（空树）**：`count == 0` 且 `root == HUFF_NONE`，生成全空码表（所有字节 `len == 0`）。
  - **只有 1 种字节的文件（单叶树）**：如果按普通深度计算，根就是叶子，深度为 `0`；若码长为 `0` 位，解压时就无法消耗任何比特而陷入死循环。因此代码强制把单叶树的码长设为 `1`，码字为一位 `0`。

### 2.4 按位流读写：`bitstream`

对应文件：[bitstream.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/bitstream.h)、[bitstream.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/bitstream.c)

C 标准库的文件读写最小单位是**字节（8 位）**，没有“写入 1 个比特”的函数。`bitstream` 的作用就是在 `FILE *` 之上搭一座桥：

- **写端（`BitWriter`）**：维护一个 1 字节缓冲区 `buffer` 和已填入位数 `used`。
  - 采用 **MSB-first（最高位优先）** 顺序：第 1 位放到 bit 7（`1 << 7`），第 2 位放到 bit 6，以此类推，第 `used` 位放到 `7 - used`。
  - 一旦凑满 8 位（`used == 8`），立即调用 `bit_writer_align` 把这个字节用 `fputc` 写到文件，并清零缓冲和计数。
  - 全部写完后手动调用 `bit_writer_align`：如果 `used > 0`，低位本来就是 `0`，直接写出这最后一个不满 8 位的字节；如果已经整字节对齐，则什么都不写。
- **读端（`BitReader`）**：维护一个 1 字节缓冲区 `buffer` 和尚未读取的低位数量 `remaining`。
  - 当 `remaining == 0` 时，从文件 `fgetc` 读入一个新字节，把 `remaining` 设为 `8`。
  - 每次读位时先把 `remaining` 减 1，再取 `(buffer >> remaining) & 1u`，恰好也是从最高位到最低位的顺序。
  - 区分“文件正常读完”（`BIT_EOF`）和“底层 I/O 报错”（`BIT_IO_ERROR`），避免把磁盘错误吞掉。
  - `bit_reader_align` 检查当前字节剩余未读的低位是否**全部为 `0`**（`(buffer & ((1u << remaining) - 1u)) != 0`）；若混入了非零填充位，返回 `BIT_INVALID_PADDING`，不预读下一字节。
- **使用约束**：`BitWriter` / `BitReader` 只借用 `FILE *`，不负责打开、定位或关闭文件；而且在位缓冲未对齐之前，不能混用普通的字节读写函数。

### 2.5 编解码、分析与比对：`codec`

对应文件：[codec.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/codec.h)、[codec.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/codec.c)

`codec` 是对外暴露的统一业务层，提供 5 个函数：`encode_file`、`decode_file`、`analyze_file`、`verify_files`、`codec_status_message`。

- **双模式共享正文逻辑**：
  - 压缩时，`write_header` 按 `HEADER_FREQ` 或 `HEADER_TREE` 写出各自的头部，之后的 `encode_stream` 正文编码循环完全共用。
  - 解压时，`read_header` 按归档头部的模式字节分支：
    - `freq` 模式读取 256 个小端 `uint32_t`，核对总和等于 `orig_size`，再调用同一个 `build_huffman_tree` 重建树；
    - `tree` 模式直接用 `read_node` 按前序位流还原节点（检查深度、重复叶子、节点容量，以及叶子数不超过 `orig_size`），然后校验头部字节对齐；
    - 两条路径都产出一棵 `HuffTree`，随后汇合到同一个 `decode_stream` 正文解码循环。
- **解码为何不用再生成码表？**：解压时直接持有 `tree`，每读 1 个比特就从 `tree.root` 向左或向右移动一步，走到叶子立刻写出 `symbol` 并回到根，效率高且省去码表空间。遇到单叶树时，每输出 1 个字节也必须读到一位 `0`，读到 `1` 就报 `CODEC_INVALID_PAYLOAD`。
- **工程防错与安全机制**：
  - **防止覆盖已有文件**：打开输出文件使用 C11 的 `"wbx"` 排他创建模式；如果目标路径已存在，直接失败，不会覆盖用户的原有文件。
  - **拒绝输入输出指向同一文件**：先用 `strcmp` 比较路径字符串；在 POSIX 系统（macOS/Linux）下还会用 `stat` 比较 `st_dev` 和 `st_ino`，识别硬链接或不同写法的同一个文件。
  - **失败自动清理**：只有在压缩/解压逻辑、输入关闭和输出关闭全部成功后才返回统计结果；只要中间任意一步出错，就会 `remove(target)` 删除本次新建的不完整文件。
  - **防止两遍读取期间文件变化**：压缩第 2 遍读原文件时，每读一个字节都会把首遍统计的计数减 1，若发现未出现过的字节或文件长度变了，立刻报 `CODEC_IO_ERROR`。
  - **状态码隔离**：不同模块的错误枚举值不能直接强转，全部由 `codec` 显式翻译成 `CodecStatus`，再由 `codec_status_message` 提供可读说明。
  - **额外一致性检查**：`HEADER_FREQ` 解压时也会逐字节扣减读取到的频度表；`HEADER_TREE` 解压时会检查 `orig_size <= 256 * UINT32_MAX` 且叶子数不超过 `orig_size`；正文读满 `orig_size` 字节后，还会检查剩余填充位全零且后面没有多余整字节。

## 3. 测试体系验证了什么

当前 [Makefile](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/Makefile) 使用严格编译选项 `-std=c11 -Wall -Wextra -Wpedantic -Werror` 提供三个测试目标，每次运行都在 `Temp/` 下创建独立临时目录并在退出时自动清理：

| 命令 | 验证内容 |
| :--- | :--- |
| `make test` | 依次编译并运行 `min_heap`、`freq`、`huffman`、`bitstream`、`codec` 五组单元测试，覆盖正常、边界和错误路径；最后还会**单独再启动一次进程**执行 `./test_codec --restore`，验证两种归档都能脱离压缩进程独立解压并逐字节一致 |
| `make sanitize` | 启用 AddressSanitizer 和 UndefinedBehaviorSanitizer 运行常规测试，专门抓数组越界、内存错误和未定义行为 |
| `make test-large` | 额外验证 64 位文件长度和单项频度溢出边界（逻辑文件大小为 4 GiB 加 1 字节，建议在支持稀疏文件的 64 位文件系统上运行） |

各模块测试的重点覆盖如下：
- `test_min_heap`：空堆、满堆、无效参数、同频按 `order_id` 排序、64 位大权重、建树时动态追加节点。
- `test_freq`：全部 256 种二进制字节、4096 分块边界、读取失败路径，以及可选的 4 GiB 溢出边界。
- `test_huffman`：从文件统计到编码的联合测试、同频排序、最大权重、最长 255 位码字、非法树（环/重复叶子/孤立节点）检测。
- `test_bitstream`：核对实际写出的字节值、跨字节读写、补齐位与零填充校验、`BIT_EOF` 及非法参数。
- `test_codec`：核对 `freq` 与 `tree` 归档字节、双模式独立进程解压、篡改/截断等损坏样例、已有文件保护和 `verify_files` 差异定位。
