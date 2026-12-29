# 哈夫曼压缩原理与全链路调用图解

本文档面向课程组员，系统说明 `hufflog` 如何利用哈夫曼树完成无损压缩与解压、每一步涉及哪个源文件与函数，以及背后对应的《数据结构》核心知识点。所有函数签名与实现细节均对照当前核心库源码（`include/*.h` 与 `src/*.c`）编写；命令行入口 `src/main.c` 属于规划中、尚未实现的模块。

> 配套阅读：若想逐位核对字节级示例（含 `ABBA`、空文件、单字节文件），可参阅 [HUF1 格式与手算示例](huf1_format_and_example.md)；若想了解五个模块的工程防错细节与测试体系，可参阅 [核心分支解析](huffman_core.md)。

---

## 1. 一图看懂全链路：从原始文件到 `.huf` 再还原

计算机中每个字节（`0..255`）在未压缩时固定占 **8 位（bit）**。但在日志这类真实文件中，空格、数字、常见字母和换行符的频度远高于冷门符号。哈夫曼压缩的核心目标是**让高频字节用更短的二进制位表示，低频字节用更长的二进制位表示**，从而在数学上最小化整篇正文的**带权路径长度（WPL）**：

$$\mathrm{WPL} = \sum_{i=1}^{k} w_i \cdot l_i$$

其中 $k$ 是文件中出现的不同字节种数（$k \le 256$），$w_i$ 是第 $i$ 种字节的出现次数，$l_i$ 是它的编码位数。

为了做到严格无损，归档程序还必须满足两条约束：

1. **按原始字节（`0..255`）处理**：不假设输入是以 `'\0'` 结尾的文本，ASCII、UTF-8 中文、混合换行符和纯二进制文件均可原样还原。
2. **自包含归档**：`.huf` 文件头部同时保存了足以重建哈夫曼树的信息，解压端只需这一个归档文件即可逐字节还原。

下图展示了五个已实现核心模块在压缩（`encode_file`）与解压（`decode_file`）两端的协作关系：

```mermaid
flowchart TD
    subgraph ENC["压缩流程 · encode_file (src/codec.c)"]
        E1["第 1 遍读取 · build_freq_table (src/freq.c)"]
        E2["构建哈夫曼树 · build_huffman_tree (src/huffman.c)"]
        E3["堆操作支撑 · min_heap_* (src/min_heap.c)"]
        E4["生成前缀码表 · generate_codes (src/huffman.c)"]
        E5["写 HUF1 文件头 · write_header (src/codec.c)"]
        E6["第 2 遍按位写正文 · encode_stream (src/codec.c)"]
        E7["MSB-first 位打包 · bit_writer_* (src/bitstream.c)"]
        E1 --> E2
        E2 <--> E3
        E2 --> E4
        E4 --> E5
        E5 --> E6
        E6 --> E7
    end

    ARC[("HUF1 归档文件 (.huf)")]
    E5 --> ARC
    E7 --> ARC

    subgraph DEC["解压流程 · decode_file (src/codec.c)"]
        D1["读取并校验头部 · read_header (src/codec.c)"]
        D2["freq 模式 · 调 build_huffman_tree (src/huffman.c)"]
        D3["tree 模式 · 调 read_tree / read_node (src/codec.c)"]
        D4["逐位沿树走到叶子 · decode_stream (src/codec.c)"]
        D5["MSB-first 位读取与对齐 · bit_reader_* (src/bitstream.c)"]
        D1 -->|"mode = HEADER_FREQ"| D2
        D1 -->|"mode = HEADER_TREE"| D3
        D2 --> D4
        D3 --> D4
        D3 <--> D5
        D4 <--> D5
    end

    ARC --> D1
    ARC --> D5
```

> 规划中的 `src/main.c` 只需调用 `include/codec.h` 暴露的 `encode_file`、`decode_file`、`analyze_file` 和 `verify_files`，无需直接接触下层四个模块。

---

## 2. 哈夫曼树是怎么“压小”数据的？（以 `"AABC"` 为例逐步演进）

假设原始输入文件只有 4 个字节：`"AABC"`。

- **未压缩（定长 8 位）**：每个字节占 8 位，共 `4 × 8 = 32` 位（4 字节）。
- **变长编码的歧义问题**：如果随便给 `'A'` 编 `0`、`'B'` 编 `1`、`'C'` 编 `01`，解码器读到 `01` 时无法区分它是 `'A' + 'B'` 还是 `'C'`。
- **哈夫曼树的前缀码性质**：所有真实字节只放在**叶子节点**上，内部节点不代表任何字节。因此，从根到任意叶子的路径绝不可能是另一条根到叶路径的前缀。解码器只要从根出发、遇 `0` 向左、遇 `1` 向右，走到叶子就立刻输出字节并回到根，绝无歧义。

### 2.1 确定性建树规则

在 `src/huffman.c` 与 `src/min_heap.c` 中，建树采用严格的**确定性规则**：

1. **叶子节点编号**：出现的每个字节 `b`（`0..255`）生成叶子节点，`weight = count[b]`，`order_id = b`，`symbol = b`。
2. **最小堆比较规则（`precedes`）**：先按 `weight` 升序；权重相同时按 `order_id` 升序。
3. **合并顺序**：每轮弹出两个最小节点，**先弹出的作为 `left`，后弹出的作为 `right`**；新内部节点的 `weight = left.weight + right.weight`，`order_id` 从 `256` 开始递增。

这条规则保证了只要频度表相同，无论在哪个操作系统或进程里建树，得到的树形和码表都**完全一致**。

### 2.2 `"AABC"` 逐步合并推导

统计 `"AABC"` 得到 3 个非零频度字节：`'A'`（ASCII `65`，频度 `2`）、`'B'`（ASCII `66`，频度 `1`）、`'C'`（ASCII `67`，频度 `1`）。

1. **放入叶子节点（`nodes[0..2]`）**：
   - `nodes[0]`：`'A'`，`weight = 2`，`order_id = 65`
   - `nodes[1]`：`'B'`，`weight = 1`，`order_id = 66`
   - `nodes[2]`：`'C'`，`weight = 1`，`order_id = 67`
   - 最小堆中按 `(weight, order_id)` 排列顺序为：`[1 ('B'), 2 ('C'), 0 ('A')]`。
2. **第 1 次合并**：
   - 弹出 `left = 1`（`w=1, id=66`），再弹出 `right = 2`（`w=1, id=67`）。
   - 写入内部节点 `nodes[3]`：`weight = 1 + 1 = 2`，`order_id = 256`，`left = 1`，`right = 2`。
   - 将下标 `3` 压回堆中。此时堆内剩 `0`（`w=2, id=65`）和 `3`（`w=2, id=256`）。
3. **第 2 次合并**：
   - 同频 `w = 2`，比较 `order_id`：`65 < 256`，所以先弹出 `left = 0`（`'A'`），再弹出 `right = 3`。
   - 写入内部节点 `nodes[4]`：`weight = 2 + 2 = 4`，`order_id = 257`，`left = 0`，`right = 3`。
   - 将下标 `4` 压回堆中。此时 `heap.size == 1`，循环结束，弹出 `tree->root = 4`。

最终得到的哈夫曼树如下（左分支记 `0`，右分支记 `1`）：

```mermaid
flowchart TD
    N4["nodes[4] · 内部节点 (root) | w=4, id=257"]
    N0["nodes[0] · 叶子 'A' | w=2, id=65 | 码字: 0"]
    N3["nodes[3] · 内部节点 | w=2, id=256"]
    N1["nodes[1] · 叶子 'B' | w=1, id=66 | 码字: 10"]
    N2["nodes[2] · 叶子 'C' | w=1, id=67 | 码字: 11"]

    N4 -->|"0"| N0
    N4 -->|"1"| N3
    N3 -->|"0"| N1
    N3 -->|"1"| N2
```

### 2.3 压缩效果计算

- **码表（`HuffCodeMap`）**：`'A' -> 0`（1 位）、`'B' -> 10`（2 位）、`'C' -> 11`（2 位）。
- **正文带权路径长度（WPL）**：`2×1 + 1×2 + 1×2 = 6` 位。
- **拼接正文 `"AABC"`**：`0` + `0` + `10` + `11` = `001011`（6 位）。
- **末尾补零对齐到字节**：低位补 2 个 `0` 得到 `00101100`，即十六进制 `0x2C`（仅 **1 字节**，相比原始 4 字节正文缩减了 75%）。

> 注意：这里只算了“正文”大小。归档文件还需要加上 HUF1 文件头，所以对 4 字节的极小文件而言，整个 `.huf` 文件反而会比原文件大（详见第 4 节）。

### 2.4 内存里的真实样子：节点池与堆下标“借用”

`hufflog` **全程不使用 `malloc` / `free`**，而是把节点池直接放在 `HuffTree` 的定长数组里；`MinHeap` 并不复制节点结构体，只保存节点在池中的 `uint16_t` 下标 `HuffIndex`。以 `"AABC"` 建树完成前夕（第 1 次合并后、第 2 次合并前）为例：

```text
HuffTree (拥有全部节点数据)                  MinHeap (只借用 tree 指针，存下标)
+-------+-----------------------------+    +-----------------------------------+
| count | 4                           |    | tree  ---> &HuffTree              |
| root  | HUFF_NONE (建树完成后设为 4) |    | size  = 2                         |
+-------+-----------------------------+    +-----------------------------------+
| idx   | nodes[511] 内容             |    | items[256] (堆序: 0 为堆顶)       |
+-------+-----------------------------+    +-------+---------------------------+
|  [0]  | 'A', w=2, id=65, L=-, R=-   |    |  [0]  |  0   (指向 'A', w=2,id=65)|
|  [1]  | 'B', w=1, id=66, L=-, R=-   |    |  [1]  |  3   (指向内部, w=2,id=256)|
|  [2]  | 'C', w=1, id=67, L=-, R=-   |    +-------+---------------------------+
|  [3]  |  -,  w=2, id=256, L=1, R=2  |
| [4..510] 未使用 (保留待追加)        |    注: '-' 表示 HUFF_NONE (65535)
+-------+-----------------------------+
```

入堆、出堆、上浮、下沉都只搬运 2 字节下标，既节省拷贝开销，也从根源上避免了指针悬垂或内存泄漏。

---

## 3. 压缩全流程：每一步哪个文件调用了什么

下面用时序图展示一次 `encode_file` 调用从 `src/codec.c` 出发，如何逐层调用下层模块：

```mermaid
sequenceDiagram
    autonumber
    participant Caller as 调用方 (如测试 / 未来 main)
    participant Codec as src/codec.c
    participant Freq as src/freq.c
    participant Huff as src/huffman.c
    participant Heap as src/min_heap.c
    participant Bit as src/bitstream.c

    Caller->>Codec: encode_file(src, dst, mode, &stats)
    Codec->>Codec: transform() / same_file() 检查并 fopen("wbx")
    Codec->>Codec: analyze()
    Codec->>Freq: build_freq_table(src, &frequencies, &orig_size)
    Freq-->>Codec: FREQ_OK (第 1 遍扫描完成)
    Codec->>Huff: build_huffman_tree(&frequencies, &tree)
    Huff->>Heap: min_heap_init(&heap, &tree)
    loop 每个非零频度字节
        Huff->>Heap: min_heap_push(&heap, leaf_index)
    end
    loop while heap.size > 1
        Huff->>Heap: min_heap_pop(&heap, &left)
        Huff->>Heap: min_heap_pop(&heap, &right)
        Huff->>Heap: min_heap_push(&heap, parent_index)
    end
    Huff->>Heap: min_heap_pop(&heap, &tree.root)
    Huff-->>Codec: HUFF_OK
    Codec->>Huff: generate_codes(&tree, &map)
    Huff-->>Codec: HUFF_OK (DFS 生成 prefix 码表)
    Codec->>Codec: encode_stream() -> write_header()
    alt mode == HEADER_TREE
        Codec->>Bit: bit_writer_init() / write_node() / bit_writer_align()
    else mode == HEADER_FREQ
        Codec->>Codec: write_le() 写 256 个 uint32_t
    end
    Codec->>Bit: bit_writer_init(&writer, out)
    loop 第 2 遍逐字节读取原文件
        Codec->>Bit: bit_writer_write_bit(&writer, code->bits[j])
    end
    Codec->>Bit: bit_writer_align(&writer)
    Codec-->>Caller: CODEC_OK (填回 CodecStats)
```

每一步的详细拆解如下：

### Step 1：入口检查与排他创建输出
- **文件与函数**：`src/codec.c` 的 `encode_file` → `transform` → `same_file`。
- **关键动作**：
  - 校验路径非空、`mode` 合法（仅 `HEADER_FREQ` 或 `HEADER_TREE`）、`stats` 非空。
  - `same_file` 用 `strcmp` 并在 POSIX（macOS/Linux）下用 `stat` 比较 `st_dev` / `st_ino`，拒绝输入输出指向同一文件。
  - 后续在 `analyze` 完成后，以 `"rb"` 打开源文件，并以 C11 排他模式 `"wbx"` 创建目标归档文件，防止误覆盖已有文件。若任意后续步骤或 `fclose` 失败，立即 `remove(target)` 清理本次新建的不完整文件。
- **数据结构/工程知识**：防错式资源管理、文件句柄归属隔离（由 `transform` 统一打开与关闭）。

### Step 2：第 1 遍扫描统计字节频度
- **文件与函数**：`src/codec.c` 的 `analyze` → `src/freq.c` 的 `build_freq_table`。
- **关键动作**：
  - 每次用 `fread` 读最多 `4096` 字节到局部缓冲区 `buffer[4096]`，不一次性加载整个文件。
  - 将字节值 `buffer[i]` 直接作为下标，对 `result.count[buffer[i]]` 自增；每次自增前检查是否等于 `UINT32_MAX`，若溢出返回 `FREQ_OVERFLOW`。
  - 累加 64 位总长度 `total`，同时检查 `ferror` 和 `fclose` 结果。
- **输入 → 输出**：文件路径 → `FreqTable`（256 × `uint32_t`，固定 1 KiB）与 `uint64_t orig_size`。
- **对应数据结构知识**：**直接寻址表 / 桶计数**（与计数排序同理），时间复杂度 $O(N)$，额外空间 $O(1)$。

### Step 3：用二叉最小堆构建哈夫曼树
- **文件与函数**：`src/codec.c` 的 `analyze` → `src/huffman.c` 的 `build_huffman_tree` → `src/min_heap.c` 的 `min_heap_init`、`min_heap_push`、`min_heap_pop`、`precedes`。
- **关键动作**：
  - 先清空 `tree->count = 0`、`tree->root = HUFF_NONE`，初始化借用该树的 `MinHeap`。
  - 遍历 `0..255`，跳过频度为 `0` 的字节；先在 `tree->nodes[index]` 写入叶子并更新 `count`，再调 `min_heap_push`。
  - 循环 `while (heap.size > 1)`：调用两次 `min_heap_pop` 依次取出 `left` 和 `right`，追加内部节点（`order_id` 从 `256` 递增）并调 `min_heap_push` 压回。
  - 堆中若剩 1 个节点，弹出作为 `tree->root`。
- **输入 → 输出**：`FreqTable` → `HuffTree`（静态数组 `nodes[511]` + `count` + `root`）。
- **对应数据结构知识**：
  - **贪心算法 / 哈夫曼树**：每次合并当前权重最小的两棵子树，证明可得到全局最小 WPL。
  - **完全二叉树的顺序存储与二叉最小堆**：下标 `pos` 的父节点为 `(pos - 1) / 2`，左右孩子为 `2 * pos + 1`、`2 * pos + 2`；`push` 上浮、`pop` 下沉，单次 $O(\log k)$，总建树 $O(k \log k)$（$k \le 256$）。
  - **满二叉树节点数定理**：$k$ 个叶子恰好有 $k - 1$ 个内部节点，总节点数 $2k - 1 \le 511$。

### Step 4：深度优先遍历（DFS）生成前缀码表
- **文件与函数**：`src/codec.c` 的 `analyze` → `src/huffman.c` 的 `generate_codes` → `visit`。
- **关键动作**：
  - 先 `memset(map, 0, sizeof *map)` 清零码表。
  - 空树（`count == 0 && root == HUFF_NONE`）直接返回 `HUFF_OK`。
  - 递归 `visit`：走左孩子在 `state.path[depth]` 记 `0`，走右孩子记 `1`；走到叶子时把路径拷贝到 `map->codes[node->symbol].bits[0..depth)`。注意 `bits[]` 存的是**数值 `0` 或 `1`**，不是字符 `'0'`/`'1'`，也没有 `'\0'` 结尾。
  - **单叶树特判**：当根本身就是叶子（`depth == 0`）时，强制将 `code->len` 设为 `1`，沿用已清零的 `bits[0] = 0`，避免编码为 0 位导致解压无法推进。
  - **合法性防御**：用 `seen[511]` 检出环或共享子树，检查 `code->len != 0` 检出重复叶子字节，检查是否缺单一孩子，并在遍历后核对 `state.visited == tree->count` 检出孤立节点。
- **输入 → 输出**：`HuffTree` → `HuffCodeMap`（256 项 `HuffCode`，每项最长 `255` 位）。
- **对应数据结构知识**：**二叉树的深度优先遍历（DFS）与回溯路径数组**、图/树结构校验（判环、连通性），时间复杂度 $O(k)$。

### Step 5：写出 HUF1 文件头
- **文件与函数**：`src/codec.c` 的 `encode_stream` → `write_header` → `write_le`（`tree` 模式下另调 `write_node` 与 `src/bitstream.c` 的 `bit_writer_init`、`bit_writer_write_bit`、`bit_writer_align`）。
- **关键动作**：
  - 写 13 字节公共前缀：4 字节魔数 `"HUF1"` + 1 字节模式（`0` 或 `1`）+ 8 字节小端序 `orig_size`。禁止直接 `fwrite` C 结构体，统一通过 `write_le` 按字节小端写出。
  - 若 `mode == HEADER_FREQ`：顺序写入 256 个 4 字节小端 `uint32_t` 频度（固定 `1024` 字节）。
  - 若 `mode == HEADER_TREE`：非空树时调用 `write_node` 按**前序遍历**写入位流——内部节点写 1 位 `0` 后递归左右子树；叶子节点写 1 位 `1` 后按 MSB-first 写入该字节的 8 位。最后调用 `bit_writer_align` 将头部低位补零对齐到字节边界。
- **对应数据结构知识**：**二叉树前序序列化**（因为非空哈夫曼树是满二叉树，内部/叶子 1 位标记就足以唯一确定树形，无需再存空孩子标记）、**显式小端序字节编解码**。

### Step 6：第 2 遍扫描按位写出正文并对齐
- **文件与函数**：`src/codec.c` 的 `encode_stream` → `src/bitstream.c` 的 `bit_writer_init`、`bit_writer_write_bit`、`bit_writer_align`。
- **关键动作**：
  - 重新按字节 `fgetc` 读取原文件 `orig_size` 次；每读一个字节就递减首遍统计的 `data->frequencies.count[byte]`。若提前遇到 `EOF`、出现首遍未见过的字节，或读满 `orig_size` 后还有剩余字节，说明文件在两次扫描之间发生变化，返回 `CODEC_IO_ERROR`。
  - 查表取出 `code = &data->map.codes[byte]`，逐位调用 `bit_writer_write_bit` 写入。
  - 正文全部写完后调用 `bit_writer_align`，把最后一个未满 8 位的字节低位补零写出（已对齐则不写）。
  - 按 `header_size + (bits + 7) / 8` 记录 `stats->archive_size`。
- **对应数据结构知识**：**位运算与字节缓冲打包（MSB-first）**。

下图直观展示 `bit_writer_write_bit` 如何把 `"AABC"` 的 6 位正文 `001011` 打包进 1 字节缓冲区 `buffer`：

```text
位序号:   bit7  bit6  bit5  bit4  bit3  bit2  bit1  bit0
权重位置: 1<<7  1<<6  1<<5  1<<4  1<<3  1<<2  1<<1  1<<0
写入过程:
  'A'(0)  -> [ 0 ]                                         used = 1
  'A'(0)  -> [ 0 ][ 0 ]                                    used = 2
  'B'(10) -> [ 0 ][ 0 ][ 1 ][ 0 ]                          used = 4
  'C'(11) -> [ 0 ][ 0 ][ 1 ][ 0 ][ 1 ][ 1 ]                used = 6
  align() -> [ 0 ][ 0 ][ 1 ][ 0 ][ 1 ][ 1 ][ 0 ][ 0 ]      fputc(0x2C)
                                            ^----^
                                         自动保留的低位 0 填充
```

对应源码中的关键一行是：

```c
writer->buffer |= (uint8_t)(bit << (7 - writer->used));
```

---

## 4. HUF1 归档布局：为什么需要两种文件头？

`hufflog` 的自定义二进制格式 `HUF1` 让两种模式共享同一套 13 字节公共前缀和正文编解码逻辑，只在“如何存储码表信息”上二选一：

```mermaid
flowchart LR
    subgraph F["HEADER_FREQ 模式 (mode = 0)"]
        FP["公共前缀 | 13 字节 (HUF1 + 0 + orig_size)"]
        FT["定长频度表 | 1024 字节 (256 × 4B 小端)"]
        FB["压缩正文位流 | ceil(bits / 8) 字节"]
        FP --> FT --> FB
    end

    subgraph T["HEADER_TREE 模式 (mode = 1)"]
        TP["公共前缀 | 13 字节 (HUF1 + 1 + orig_size)"]
        TT["前序树位流 | ceil((10k - 1) / 8) 字节"]
        TB["压缩正文位流 | ceil(bits / 8) 字节"]
        TP --> TT --> TB
    end
```

### 两种头部的空间对比

对于有 $k$ 种不同字节的非空文件：

- **`HEADER_FREQ`**：头部大小恒为 `13 + 1024 = 1037` 字节（与 $k$ 无关）。
- **`HEADER_TREE`**：前序表示含 $k$ 个叶子（每个占 `1 + 8 = 9` 位）和 $k - 1$ 个内部节点（每个占 `1` 位），总位数为 $9k + (k - 1) = 10k - 1$ 位，向上取整字节公式为 `(10 * leaves + 6) / 8`（代码 `tree_header_size` 中 `((10 * leaves - 1) + 7) / 8` 的化简形式）。因此 `tree` 头部在 `13` 字节（空文件）到 `13 + 320 = 333` 字节（$k = 256$ 全部字节出现）之间。

| 场景 | 字节种数 $k$ | `freq` 头部 | `tree` 头部 | 差异分析 |
| :--- | :---: | :---: | :---: | :--- |
| 空文件 | 0 | 1037 B | 13 B | `tree` 省下 1024 B |
| `"AABC"` | 3 | 1037 B | `13 + 4 = 17` B | `tree` 小 1020 B；总归档仅 18 B |
| 全部 256 种字节均出现 | 256 | 1037 B | `13 + 320 = 333` B | `tree` 依然更小 |

- 既然 `tree` 头部总是更小，**为什么还保留 `freq` 模式？**
  1. **课程对比实验**：便于量化比较“直接存统计频度表”与“序列化树结构”在不同规模文件上的空间与耗时差异。
  2. **额外完整性校验**：`freq` 头部同时保存了每个字节的精确出现次数；解压端在写出每个字节时会扣减对应频度，一旦正文位流发生篡改导致频度不匹配，能更早报错（而 `tree` 模式没有各字节计数，只能靠长度、结构与零填充校验）。

---

## 5. 解压全流程：如何只凭 `.huf` 还原出原始文件

```mermaid
sequenceDiagram
    autonumber
    participant Caller as 调用方 (如测试 / 未来 main)
    participant Codec as src/codec.c
    participant Huff as src/huffman.c
    participant Bit as src/bitstream.c

    Caller->>Codec: decode_file(arc, dst, &stats)
    Codec->>Codec: transform() / same_file() 并 fopen("wbx")
    Codec->>Codec: decode_stream() -> read_header()
    Codec->>Codec: fread("HUF1") / mode / read_le(orig_size)
    alt mode == HEADER_FREQ
        Codec->>Codec: read_le() 读 256 个 uint32_t 并校验总和 == orig_size
        Codec->>Huff: build_huffman_tree(&table, &tree)
        Huff-->>Codec: HUFF_OK (重建出相同的树)
    else mode == HEADER_TREE
        Codec->>Codec: read_tree() -> 递归 read_node()
        Codec->>Bit: bit_reader_read_bit() 读取 1 位标记与 8 位字节
        Codec->>Bit: bit_reader_align() 校验头部末尾零填充
    end
    Codec->>Bit: bit_reader_init(&reader, in)
    loop n = 0 .. orig_size - 1
        loop 直到走到叶子
            Codec->>Bit: bit_reader_read_bit(&reader, &bit)
            Codec->>Codec: bit == 0 走 left，bit == 1 走 right
        end
        Codec->>Codec: fputc(symbol, out)（freq 模式同步扣减计数）
    end
    Codec->>Bit: bit_reader_align(&reader) 校验正文尾位全零
    Codec->>Codec: 校验 fgetc(in) == EOF 且无 I/O 错误
    Codec-->>Caller: CODEC_OK (填回 CodecStats)
```

每一步的关键机制如下：

### Step 1：校验魔数、模式与原始长度
- **文件与函数**：`src/codec.c` 的 `read_header`、`read_le`。
- 检查前 4 字节是否严格等于 `"HUF1"`，模式字节是否为 `0` 或 `1`，按小端序读出 8 字节 `orig_size`。
- `HEADER_TREE` 模式下还会校验 `orig_size <= 256 * UINT32_MAX`，确保与 `HEADER_FREQ` 的总长度上界一致。

### Step 2：双路径重建同一棵 `HuffTree`
- **`freq` 路径**（`read_header` → `src/huffman.c` 的 `build_huffman_tree`）：读出 256 个 4 字节小端计数，检查其累加和等于 `orig_size`（不等返回 `CODEC_INVALID_HEADER`），再复用完全相同的建树函数得到 `HuffTree`。因为建树遵循 `(weight, order_id)` 确定性规则，重建的树与压缩端逐节点一致。
- **`tree` 路径**（`read_header` → `read_tree` → `read_node` → `src/bitstream.c` 的 `bit_reader_read_bit`、`bit_reader_align`）：
  - 如果 `orig_size == 0`，不读任何树位，保持空树。
  - 否则递归读取前序位流：读到标记 `1` 说明是叶子，再连续读 8 位组装 `symbol`，并借助 `parser->seen[256]` 拒绝重复叶子；读到标记 `0` 说明是内部节点，校验 `depth < HUFF_MAX_BITS` 与节点数上限后依次递归构造 `left` 与 `right`。
  - 整棵树读完后调用 `bit_reader_align` 校验头部补齐位全为零，并检查叶子总数 `(tree->count + 1u) / 2 <= orig_size`。

### Step 3：为什么解压不需要再生成 `HuffCodeMap`？
- 压缩是“**字节 → 位串**”的查表映射，因此需要先生成 `HuffCodeMap` 以便 $O(\text{码长})$ 查表写出。
- 解压是“**位串 → 字节**”的状态机跳转：从 `index = tree.root` 出发，每调用一次 `bit_reader_read_bit` 读 1 位（`0` 走向 `node->left`，`1` 走向 `node->right`），一旦 `tree.nodes[index].left == HUFF_NONE`（抵达叶子），就用 `fputc` 输出 `symbol`，下一轮重新从 `tree.root` 出发。这样既省去再遍历建表的开销，也避免了码表查找复杂度。
- **单叶树防错**：若整棵树只有 1 个叶子（根就是叶子），循环仍然会先读 1 位；只有读到 `0` 才写出字节，读到 `1` 立即返回 `CODEC_INVALID_PAYLOAD`。
- **`freq` 模式额外防错**：每次写出 `byte` 前检查 `table.count[byte] > 0` 并减 1，防止非法正文位流破坏原始分布。

### Step 4：尾位零填充与多余字节检测
- 写满 `orig_size` 个字节后，调用 `src/bitstream.c` 的 `bit_reader_align`：用掩码 `((1u << remaining) - 1u)` 检查当前字节尚未读取的低位是否全部为 `0`；若混入非零位则返回 `BIT_INVALID_PADDING`（由 `codec` 转为 `CODEC_INVALID_PAYLOAD`）。
- 最后再执行一次 `fgetc(in)`：必须返回 `EOF` 且无 `ferror`，确保归档末尾没有夹带多余垃圾字节。

---

## 6. 《数据结构》知识点全景对照表

| 序号 | 数据结构 / 算法知识点 | 复杂度（$N$=字节数，$k \le 256$=不同字节数） | 项目文件与函数 | 为什么这样设计 |
| :---: | :--- | :--- | :--- | :--- |
| 1 | **直接寻址表 / 桶计数** | 时间 $O(N)$，空间 $O(1)$（1 KiB） | `src/freq.c`: `build_freq_table`（`FreqTable.count[256]`） | 字节值恰好落在 `0..255`，无需哈希函数或动态扩容 |
| 2 | **完全二叉树顺序存储与二叉最小堆** | 单次 `push`/`pop` $O(\log k)$，空间 $O(k)$ | `src/min_heap.c`: `min_heap_init` / `min_heap_push` / `min_heap_pop` | 避免线性扫描找最小值的 $O(k^2)$，代码紧凑 |
| 3 | **多关键字确定性比较** | 单次 $O(1)$ | `src/min_heap.c`: `precedes` | 先比 `weight` 再比 `order_id`，保证跨平台、双进程建树一致 |
| 4 | **静态数组节点池与哨兵值** | 空间 $O(1)$（511 项） | `include/huffman.h`: `HuffTree`、`HuffIndex`、`HUFF_NONE` | 零 `malloc`/`free`，堆只存 2 字节下标，无悬垂指针 |
| 5 | **满二叉树节点数定理** | 节点数 $= 2k - 1 \le 511$ | `include/huffman.h`: `HUFF_MAX_NODES` | 上界在编译期确定，可直接使用定长数组 |
| 6 | **贪心算法与最优前缀码（哈夫曼树）** | 时间 $O(k \log k)$ | `src/huffman.c`: `build_huffman_tree` | 使正文带权路径长度 WPL 全局最小且解码无歧义 |
| 7 | **DFS 回溯与树结构合法性校验** | 时间 $O(k)$，递归深度 $\le 255$ | `src/huffman.c`: `generate_codes` / `visit` | 同时完成码表生成与判环、判重复叶子、判孤立节点 |
| 8 | **二叉树前序遍历序列化/反序列化** | 时间 $O(k)$，头部占 $10k - 1$ 位 | `src/codec.c`: `write_node` / `read_node` | 利用满二叉树特性省去空孩子标记，显著压缩头部 |
| 9 | **位运算、MSB-first 位缓冲与显式小端序** | 单次操作 $O(1)$ | `src/bitstream.c`: `bit_writer_*` / `bit_reader_*`；`src/codec.c`: `write_le` / `read_le` | 桥接 C 标准库的字节 I/O，消除跨平台结构体对齐与端序差异 |

---

## 7. 常见边界情况与防坑速查

| 边界情况 | 处理方式 | 涉及位置 |
| :--- | :--- | :--- |
| **空文件（0 字节）** | `tree->count == 0`、`tree->root == HUFF_NONE`；生成全空码表；`tree` 归档仅 13 B，`freq` 归档 1037 B；解压不进入正文循环。 | `src/huffman.c`、`src/codec.c` |
| **只含 1 种字节（如 `"AAAA"`）** | 根即叶子，普通深度为 0；强制编码为 1 位 `0`，解压端每写 1 字节也必须消耗 1 位 `0`，读到 `1` 报错。 | `src/huffman.c` (`generate_codes`)、`src/codec.c` (`decode_stream`) |
| **最长码字退化（255 位）** | 当 256 种字节频度类似斐波那契数列增长时，哈夫曼树退化为斜树，最大深度为 `255`（`HUFF_MAX_BITS`）。 | `include/huffman.h`、`tests/test_huffman.c` |
| **单项频度溢出（4 GiB）** | 单字节计数上限为 `UINT32_MAX`（4,294,967,295）；自增前检查，达到即返回 `FREQ_OVERFLOW`（`codec` 转为 `CODEC_OVERFLOW`），绝不静默回绕。 | `src/freq.c`、`tests/test_freq.c` |
| **为什么压缩后反而变大？** | 文件极小时头部开销大于正文节省；或 256 种字节分布几乎完全均匀，信息熵接近 8 位/字节，哈夫曼编码无法再挤出冗余。 | 第 4 节对比 |
| **未对齐时混用字节读写** | `BitWriter` / `BitReader` 内部缓存了未满 8 位的字节；调用 `bit_writer_align` / `bit_reader_align` 前不可混用 `fgetc` / `fputc`。 | `include/bitstream.h`、`src/bitstream.c` |
| **两遍读取期间源文件被修改** | 压缩第 2 遍逐字节扣减首遍频度表，发现长度不符或未知字节立即报 `CODEC_IO_ERROR` 并删除本次新建的归档。 | `src/codec.c` (`encode_stream`、`transform`) |
