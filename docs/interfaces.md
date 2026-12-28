# hufflog 接口与调用约定

[总体架构](architecture.md) 说明 HUF1 格式与样例。本文用于分模块实现和联调，函数签名以 `include/` 的声明为准。

## 1. 从哪个头文件开始

| 开发任务 | 首先包含 | 对外类型 | 对外函数 |
| --- | --- | --- | --- |
| 字节统计 | `freq.h` | `FreqTable`、`FreqStatus` | `build_freq_table` |
| 建树与码表 | `huffman.h` | `HuffIndex`、`HuffNode`、`HuffTree`、`HuffCode`、`HuffCodeMap`、`HuffStatus` | `build_huffman_tree`、`generate_codes` |
| 最小堆 | `min_heap.h` | `MinHeap`、`HeapStatus` | `min_heap_init`、`min_heap_push`、`min_heap_pop` |
| 位流 | `bitstream.h` | `BitWriter`、`BitReader`、`BitStatus` | `bit_writer_init`、`bit_writer_write_bit`、`bit_writer_align`、`bit_reader_init`、`bit_reader_read_bit`、`bit_reader_align` |
| 命令实现 | `codec.h` | `HeaderMode`、`CodecStats`、`HuffAnalysis`、`CodecStatus` | `encode_file`、`decode_file`、`analyze_file`、`verify_files`、`codec_status_message` |

下图表示项目内的直接 `#include` 关系。每个实现文件先包含自己的头文件，入口只需要 `codec.h`。

```mermaid
flowchart LR
    main["main.c"] --> C["codec.h"]
    codec["codec.c"] --> C
    codec --> B["bitstream.h"]
    codec --> H["huffman.h"]
    codec --> F["freq.h"]
    C --> H
    C --> F
    huff["huffman.c"] --> H
    huff --> M["min_heap.h"]
    M --> H
    H --> F
    heap["min_heap.c"] --> M
    freq["freq.c"] --> F
    bit["bitstream.c"] --> B
```

`min_heap.h` 引入 `huffman.h` 以取得节点类型。只有 `huffman.c` 需要调用堆函数，故 `huffman.h` 不引入 `min_heap.h`。这使建树算法可以使用堆，CLI 也无需接触堆的实现。

## 2. 数据归属与有效范围

- 所有指针参数必填，路径为非空 C 字符串。输入与输出对象不得重叠。调用方提供输出空间，初始化及构建函数负责填充，无需调用方预清零。返回成功后才能读取结果，文件比对的差异偏移是例外。
- `FreqTable.count[b]` 表示字节 b 的频度。用 64 位累加总长度，在单项自增前检查上限。两种压缩模式共用此限制。
- `HuffTree` 内含最多 511 个节点。两个孩子同时为空表示叶子，只有一个为空是错误。空树必须满足 `count == 0` 且 `root == HUFF_NONE`。非空树的节点全部可达，每个非根节点只有一个父节点，无环，叶子字节互不重复。
- `MinHeap` 借用树地址，比较 `nodes[index]` 的权重和编号。建树时先写节点并更新 count，再入堆。叶子按字节值编号，内部节点从 256 按合并顺序编号。节点下标和编号用途不同。堆只在建树期间有效。
- `HuffCodeMap.codes[b]` 的有效位为 `bits[0..len)`，每位占内存一字节，写入归档时才打包。未出现的字节长度为 0，单叶树的唯一有效码为一位 0。遍历索引宜用 `size_t`。
- `HuffAnalysis` 带回频度、原始长度及码表，供 CLI 展示。树仅供 codec 内部使用。建议用一个私有函数同时填充分析结果和树，避免 tree 压缩时重复建树。所有容器自带存储空间，无需逐节点释放。
- 统计函数自行开关输入文件。codec 管理第二遍输入、归档和还原文件。位流对象借用 `FILE *`，不能在位流未对齐时混用字节读写。对齐、刷新、关闭均需检查结果。

## 3. 四条命令如何调用

### compress

1. main 解析模式，缺省传 `HEADER_FREQ`。调用 `encode_file(input, archive, mode, &stats)`。
2. codec 调用 `build_freq_table`、`build_huffman_tree`、`generate_codes`。建树内部初始化堆，将非零频度叶子入堆，每轮弹出两个节点，先左后右合并再入堆。最后一个节点为根，空堆直接产生空树。
3. 写 13 字节前缀。freq 逐项写小端频度表后初始化写位器。tree 初始化写位器，前序写树，再调用 `bit_writer_align`。空树省略树位流。
4. 重新打开原文件，按字节查表，逐位调用 `bit_writer_write_bit`。结束时再次对齐。若第二遍出现无编码字节或长度变化，终止并清理本次新建的输出。调用方需确保两遍间输入不变。
5. 成功关闭并交付输出后填写 `CodecStats`。头长从魔数开始计，归档大小包含头部与正文。不要将结构体或枚举直接写入归档。

### decompress

1. main 调用 `decode_file(archive, restored, &stats)`。codec 读取魔数、模式及原始长度，按归档选择分支。
2. freq 读取 256 项计数，确认总和匹配，调用 `build_huffman_tree` 后初始化读位器。tree 初始化读位器，非空时按前序直接填树，再调用 `bit_reader_align`。解析时先检查节点容量和深度，再写入节点。树模式不存权重，恢复的节点权重置零，叶子编号仍为字节值，内部编号按前序从 256 递增。解码只访问孩子和符号。
3. 两种模式均用 `bit_reader_read_bit` 沿树解码，到叶子后输出并回根。单叶树每输出一次必须读到一位 0。空文件跳过正文读取。
4. 写满原始长度后调用 `bit_reader_align` 校验当前字节剩余位。HUF1 单文件模式拒绝多余整字节，避免误接受拼接归档。成功关闭、交付后返回统计。无需生成码表。

### stats 与 verify

- `analyze_file(input, &analysis)` 复用压缩步骤 2。main 按字节值升序显示非零项，逐位打印数字，不能把 bits 当字符串。
- `verify_files(original, restored, &offset)` 独立比较二进制文件。相同返回公共长度，不同返回首个差异位置。比如 `AB` 与 `ABC` 返回 `CODEC_DIFFERENT` 和 2。读取失败不能当作正常文件结束。

## 4. 错误与统计

各模块的成功值均为 0。禁止直接转换不同模块的状态枚举。下层不打印、不退出进程。codec 负责转换，main 用 `codec_status_message` 输出说明并返回非零退出码。

| 情况 | 返回给 main |
| --- | --- |
| 调用参数无效、压缩选择未知模式 | `CODEC_INVALID_ARGUMENT` |
| 输入输出为同一文件 | `CODEC_SAME_FILE` |
| 文件操作失败、位流 I/O 错误、两遍读取发现输入变化 | `CODEC_IO_ERROR` |
| 单项频度溢出或统计值超出表示范围 | `CODEC_OVERFLOW` |
| 需要更多字节或位时遇到正常 EOF | `CODEC_TRUNCATED` |
| 魔数或归档模式错误、频度和不符、树结构或头部填充非法 | `CODEC_INVALID_HEADER` |
| 单叶码非零、正文填充非法或多余正文 | `CODEC_INVALID_PAYLOAD` |
| verify 内容或长度不同 | `CODEC_DIFFERENT` |
| 合法输入建树时意外堆满、空堆弹出等内部约束失效 | `CODEC_INTERNAL_ERROR` |

失败后停止使用相关位流，关闭自有文件，清理本次新建的输出，保留原有文件。用 C11 wbx 排他创建目标文件，已有目标一律拒绝覆盖。相同路径返回 CODEC_SAME_FILE，POSIX 下额外比较设备号和 inode。Windows 下不同路径别名可能返回 CODEC_IO_ERROR。

计时由 CLI 或测试程序包围整个 encode/decode 调用，排除 verify。压缩率由 `archive_size / orig_size` 按浮点数计算。空文件压缩率与吞吐率记为 N/A。

## 5. 首轮联调检查

| 输入 | 检查点 |
| --- | --- |
| 空文件 | 空树，freq 1037 B，tree 13 B |
| 9 个 A | 码长 1，正文为两个零字节，解压严格输出 9 B |
| ABBA，无换行 | A 为 0，B 为 1，正文 0x60，freq 1038 B，tree 17 B |
| AABC，无换行 | 叶子与内部节点同频，正文 0x2C，见总体架构 |
| 0 到 255 各一次 | 堆峰值 256，树恰有 511 个节点，所有码长为 8 |
| 截断、重复叶子、非零填充 | 按故障位置分别检查错误码，并确认原件未被覆盖 |

在 `feature/huffman-core` 分支上，`cmake --workflow --preset debug` 覆盖五个核心模块，并在第二个进程中解压两种归档。CLI 验收另行执行。
