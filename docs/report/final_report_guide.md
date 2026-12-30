# 课程设计报告撰写素材速查

> 本文件对照课程最终提交报告模板的章节与表/图编号整理，方便在本地 Word 中直接复制填充并补充个人与班级信息。

---

## 封面与基本信息（本地填写）

- **课程名称**：数据结构课程设计
- **项目名称**：基于哈夫曼压缩的日志归档工具（`hufflog`）（**注意：页眉居中题名须与封面完全一致**）
- **班级**：【待本地填写】
- **小组成员**：【待本地填写：成员 1（组长）、成员 2、成员 3、成员 4】
- **指导教师**：【待本地填写】
- **提交日期**：【待本地填写】
- **验收版本号**：`main` 分支 `b9456ef`（仓库地址：`https://github.com/Endrasn/data-structures-course-project`）

---

## 中英文摘要草稿（模板要求独立起页）

### 中文摘要

针对服务器文本日志存储冗余高、定长 8 位编码浪费空间的问题，本组设计并实现了一个基于哈夫曼编码的纯 C11 无损单文件日志归档工具 `hufflog`。系统采用分层模块化架构，仅依赖 C11 标准库，核心数据结构包括固定 256 项字节频度桶表、借用节点池下标的数组二叉最小堆，以及最多 511 节点的静态数组哈夫曼树（全程零动态内存分配）。在自定义二进制归档格式 `HUF1` 下，系统同时实现了定长频度表头（`freq`，恒定 `1037 B`）与前序树位流头（`tree`，`13～333 B`）两种模式，共享 13 字节小端序前缀与最高位优先（MSB-first）正文位流；通过双关键字 `(weight, order_id)` 确定性合并规则、单叶树 1 位 `0` 特判、排他创建 `"wbx"` 与独立进程解压验证，保证跨平台无损还原与安全性。在 Windows 11（GCC 16.1.0 Debug）环境下对两类合成日志（访问日志、错误日志）、4 档规模（1 KiB 至 10 MiB）与双模式共 16 组实验的实测结果表明：全部样本均实现字节级无损还原；在 `1 KiB` 小文件上，`tree` 模式的压缩率（`64.45%` / `68.16%`）显著优于发生膨胀的 `freq` 模式（`159.67%` / `163.28%`）；随规模增至 `10 MiB`，头部占比趋近于零，双模式收敛至 `58.84%`（access）与 `62.29%`（error），压缩吞吐达 `11.33–11.55 MiB/s`，解压吞吐达 `9.15–9.86 MiB/s`。项目全部 6 组 CTest 与 11 项故障注入用例均通过验证。

**关键词**：哈夫曼编码；二叉最小堆；位流；无损压缩；日志归档；C11

### Abstract

To reduce storage redundancy in text-based server logs caused by fixed 8-bit encoding, this project designs and implements `hufflog`, a lossless single-file log archiving tool written in pure C11 without third-party dependencies. Built with a layered modular architecture, `hufflog` uses a 256-entry byte frequency table, an array-based binary min-heap operating on node indices, and a static node pool of up to 511 nodes for Huffman trees with zero dynamic memory allocation. Under the custom `HUF1` binary archive format, two header schemes are implemented and compared: a fixed-size frequency table header (`freq`, 1037 bytes) and a preorder tree bitstream header (`tree`, 13–333 bytes), sharing a 13-byte little-endian prefix and MSB-first payload bitstream. Deterministic tie-breaking by `(weight, order_id)`, single-leaf 1-bit `0` encoding, exclusive output creation (`wbx`), and independent-process decompression ensure cross-platform lossless recovery and fault safety. Benchmarks conducted on Windows 11 (GCC 16.1.0, Debug) across two synthetic log types (access and error), four sizes (1 KiB to 10 MiB), and both header modes (16 configurations in total) verify 100% byte-identical restoration. For 1 KiB files, `tree` achieves 64.45% / 68.16% compression ratios while `freq` expands to 159.67% / 163.28% due to fixed header overhead. At 10 MiB, both modes converge to 58.84% (access) and 62.29% (error), reaching 11.33–11.55 MiB/s compression and 9.15–9.86 MiB/s decompression throughput. All 6 CTest suites and 11 fault-injection checks pass.

**Keywords**: Huffman coding; Binary min-heap; Bitstream; Lossless compression; Log archiving; C11

---

## 第 1 章 需求分析

- **输入形式与范围**：任意原始二进制或文本单文件（`0..255` 字节取值，不假设 `'\0'` 结尾）；单项字节频度上限 `UINT32_MAX`（4,294,967,295），总长度使用 `uint64_t` 容纳；目标输出路径须尚不存在。
- **输出形式**：`HUF1` 自定义二进制归档文件（`.huf`），或逐字节还原的原始文件；命令行以纯英文 ASCII 打印统计与错误诊断，返回退出码 `0`（成功）或非零（失败）。

### 表 1-1 核心功能需求与实现方式

| 编号 | 功能名称 | 实现方式 |
| :--- | :--- | :--- |
| FR-01 | 字节频度统计 | `build_freq_table` 按 4096 B 分块二进制读取，统计 `uint32_t count[256]` 与总长度 `orig_size`，单项自增前检查溢出。 |
| FR-02 | 哈夫曼建树与码表生成 | 用数组二叉最小堆按 `(weight, order_id)` 升序合并节点，DFS 生成左 `0` 右 `1` 前缀码表（空树与单叶树特判）。 |
| FR-03 | 位流打包与读取 | `BitWriter` / `BitReader` 在 `FILE *` 上维护 1 字节缓冲，按 MSB-first 读写并校验末尾零填充。 |
| FR-04 | 双模式压缩与解压 | `encode_file` / `decode_file` 支持 `HEADER_FREQ` 与 `HEADER_TREE` 两种头部，共享 13 B 小端序前缀与正文编解码逻辑。 |
| FR-05 | 逐字节无损校验 | `verify_files` 分块逐字节比较原文件与还原文件，相同返回 `CODEC_OK`，不同报告首个差异零基偏移。 |
| FR-06 | 码表分析与命令行入口 | `analyze_file` 复用统计与建树逻辑；`src/main.c` 提供 `compress`、`decompress`、`verify`、`stats` 四条命令。 |

---

## 第 2 章 概要设计

- **图 2-1 系统总体结构图**：直接使用 `docs/for_human/compression_principles.md` 第 1 节 Mermaid 流程图（导出图片插入 Word，正文交叉引用写“如图 2-1 所示”）。
- **图 2-2 系统运行界面截图**：本项目为命令行工具，可截取运行 `hufflog stats`、`compress`、`decompress`、`verify` 的终端界面。
- **2.2 核心数据结构设计要点**（$N$=文件字节数，$k \le 256$=不同字节种数，$h \le 255$=树高）：
  - `FreqTable`（`uint32_t count[256]`）：直接寻址桶计数，统计 $O(N)$，空间 $O(1)$（1 KiB）。
  - `MinHeap`（`HuffIndex items[256]`）：完全二叉树顺序存储，借用 `HuffTree` 指针只移动 2 B 下标，`push`/`pop` $O(\log k)$，空间 $O(k)$。
  - `HuffTree`（`HuffNode nodes[511]`）：满二叉树 $2k-1 \le 511$ 静态节点池，零 `malloc`，建树 $O(k \log k)$，空间 $O(1)$。
  - `HuffCodeMap`（256 项 `bits[255]` + `len`）：压缩查表 $O(1)$，生成 $O(k)$。
  - `BitWriter` / `BitReader`：1 字节位缓冲 MSB-first，均摊 $O(1)$，空间 $O(1)$。

### 表 2-3 模块划分与接口

| 模块 | 职责 | 对外接口 | 依赖模块 |
| :--- | :--- | :--- | :--- |
| `freq` | 分块统计 256 项字节频度与总长度 | `build_freq_table` | 无（仅 C11 标准库） |
| `min_heap` | 数组二叉最小堆，按 `(weight, order_id)` 排序 | `min_heap_init`、`min_heap_push`、`min_heap_pop` | `huffman.h`（类型借用） |
| `huffman` | 构建确定性哈夫曼树，DFS 校验并生成前缀码表 | `build_huffman_tree`、`generate_codes` | `freq.h`、`min_heap.h` |
| `bitstream` | 封装 MSB-first 按位读写与零填充检查 | `bit_writer_*`、`bit_reader_*` | 无（仅 C11 标准库） |
| `codec` | HUF1 双模式编解码、分析、逐字节比对与状态映射 | `encode_file`、`decode_file`、`analyze_file`、`verify_files`、`codec_status_message` | `freq.h`、`huffman.h`、`bitstream.h` |
| `cli`（`main.c`） | 解析命令参数、计时、打印结果与退出码 | `main` | `codec.h` |

> 角色印证：成员 1（组长、核心算法：`freq`/`min_heap`/`huffman`/`bitstream`/`codec`）、成员 2（工程与 CLI：`src/main.c` 与 `tests/test_cli.cmake`）、成员 3（测试与实验：基准脚本、故障注入、图表）、成员 4（文档与验收：报告、答辩材料、复现核验）。

---

## 第 3 章 详细设计

- **图 3-1 核心算法流程图**：建议用 `docs/for_human/compression_principles.md` 第 3、5 节时序图，或绘制建树/压缩/解压主流程。
- **图 3-2 关键数据结构存储示意图**：直接使用 `docs/for_human/compression_principles.md` 第 2.4 节“静态节点池与最小堆下标借用 ASCII 图”及第 3 节“MSB-first 位打包示意图”。
- **关键代码与实现细节定位**：
  - 最小堆双关键字比较与上浮下沉：`src/min_heap.c`
  - 确定性建树与单叶树 1 位 `0` 特判：`src/huffman.c`
  - 按位写入/读取与对齐检查：`src/bitstream.c`
  - 显式小端读写、前序树序列化（`write_node`/`read_node`）、排他创建 `"wbx"` 与两遍一致性检查：`src/codec.c`
  - `stats` 按 `len` 逐位打印数字 `0`/`1` 与 `clock()` 计时：`src/main.c`

---

## 第 4 章 测试与分析

### 表 4-1 测试环境

| 项目 | 基准实验环境（成员 3） | 交叉验证环境（成员 1） |
| :--- | :--- | :--- |
| 操作系统 | Windows 11（`10.0.26100`） | macOS（当前开发机） |
| 编译器 | GNU GCC `16.1.0` | AppleClang `21.0.0.21000503` |
| 构建工具与标准 | CMake 3.25+ / CTest，C11 | CMake 3.25+ / CTest，C11 |
| 构建模式 | `debug` 预设（Debug） | `debug`、`sanitize`（ASan + UBSan）预设 |
| 基准运行工具 | Python 3.9+ / matplotlib 3.7+（固定种子 `2026`） | — |

### 表 4-2 功能测试结果汇总

| 测试项 | 覆盖内容 | 执行方式 | 结果 |
| :--- | :--- | :--- | :---: |
| `freq` | 256 种字节、4096 分块边界、无效参数与目录报错 | CTest（`test_freq`） | 通过 |
| `min_heap` | 空堆/满堆 256 容量、同频排序、64 位大权重 | CTest（`test_min_heap`） | 通过 |
| `huffman` | 空文件、单字符、同频、最大权重、255 层斜树、非法树校验 | CTest（`test_huffman`） | 通过 |
| `bitstream` | 1–16 位跨字节读写、零填充检查、`BIT_EOF` | CTest（`test_bitstream`） | 通过 |
| `codec` | `AABC`/`ABBA`/空/单字节双模式、截断/篡改、独立进程解压 | CTest（`test_codec`） | 通过 |
| `cli` | 四条命令、`-h/--help`、双模式往返、`stats`、错误退出码 | CTest（`test_cli.cmake`） | 通过 |
| 故障注入（11 项） | 不存在输入、非法 `-H`、同文件、拒绝覆盖、坏魔数、非法模式 `0xFF`、截断、重复叶子、`verify` 差异偏移 `2` | `python -B tests/check_faults.py` | 全部通过 |

### 4.3 性能测试数据汇总（直接来自 `docs/data/results.csv`，16 组全部无损）

| 日志类型 | 规模 | 模式 | 原大小 `S_orig` (B) | 头大小 (B) | 归档 `S_comp` (B) | 压缩率 (%) | 压缩耗时 (s) | 解压耗时 (s) | 压缩速度 (MiB/s) | 解压速度 (MiB/s) |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| access | 1 KiB | freq | 1024 | 1037 | 1635 | 159.67 | 0.0376 | 0.0389 | 0.03 | 0.03 |
| access | 1 KiB | tree | 1024 | 62 | 660 | 64.45 | 0.0400 | 0.0385 | 0.02 | 0.03 |
| access | 100 KiB | freq | 102400 | 1037 | 61274 | 59.84 | 0.0477 | 0.0486 | 2.05 | 2.01 |
| access | 100 KiB | tree | 102400 | 62 | 60299 | 58.89 | 0.0471 | 0.0486 | 2.07 | 2.01 |
| access | 1 MiB | freq | 1048576 | 1037 | 617976 | 58.93 | 0.1271 | 0.1350 | 7.87 | 7.41 |
| access | 1 MiB | tree | 1048576 | 62 | 617001 | 58.84 | 0.1225 | 0.1379 | 8.16 | 7.25 |
| access | 10 MiB | freq | 10485760 | 1037 | 6170748 | 58.85 | 0.8658 | 1.0930 | 11.55 | 9.15 |
| access | 10 MiB | tree | 10485760 | 62 | 6169773 | 58.84 | 0.8712 | 1.0194 | 11.48 | 9.81 |
| error | 1 KiB | freq | 1024 | 1037 | 1672 | 163.28 | 0.0369 | 0.0381 | 0.03 | 0.03 |
| error | 1 KiB | tree | 1024 | 63 | 698 | 68.16 | 0.0377 | 0.0384 | 0.03 | 0.03 |
| error | 100 KiB | freq | 102400 | 1037 | 64812 | 63.29 | 0.0516 | 0.0533 | 1.89 | 1.83 |
| error | 100 KiB | tree | 102400 | 63 | 63838 | 62.34 | 0.0593 | 0.0487 | 1.65 | 2.01 |
| error | 1 MiB | freq | 1048576 | 1037 | 654092 | 62.38 | 0.1245 | 0.1445 | 8.03 | 6.92 |
| error | 1 MiB | tree | 1048576 | 63 | 653118 | 62.29 | 0.1225 | 0.1363 | 8.17 | 7.34 |
| error | 10 MiB | freq | 10485760 | 1037 | 6532310 | 62.30 | 0.8829 | 1.0394 | 11.33 | 9.62 |
| error | 10 MiB | tree | 10485760 | 63 | 6531336 | 62.29 | 0.8731 | 1.0145 | 11.45 | 9.86 |

- **插入图表**：
  - 图 4-1 压缩率对比图：`docs/charts/ratio.png`
  - 图 4-2 压缩与解压速度对比图：`docs/charts/speed.png`
- **结果分析要点**：
  1. 小文件（`1 KiB`）受 `freq` 定长 `1037 B` 头影响发生膨胀，`tree` 模式优势极其明显；随规模增大至 `10 MiB`，两种模式头部占比趋近于 0，压缩率稳定收敛。
  2. 访问日志压缩率（约 `58.84%`）优于错误日志（约 `62.29%`），源于其字段模板更规律、字符频度更集中。
  3. 同一规模下 `S_comp(freq) - S_comp(tree)` 恒等于头长差（`access`: `975 B`，`error`: `974 B`），验证双模式生成相同码表和正文。
  4. 速度曲线在 `1 KiB` 处偏低是因为计时包含进程启动与退出开销；`10 MiB` 时 Debug 构建压缩约 `11.5 MiB/s`、解压约 `9.8 MiB/s`。

### 表 4-3 主要缺陷与修正记录

| 编号 | 问题描述 | 定位与原因 | 修复方案与提交 | 复测结果 |
| :---: | :--- | :--- | :--- | :--- |
| D-01 | 小文件压缩耗时为 0 时，`compression ratio` 被误打印为 `N/A` | `src/main.c` 将 `orig_size == 0` 与 `seconds <= 0.0` 合并判断 | 拆分为独立判断；`orig_size == 0` 时压缩率才为 `N/A`（提交 `f0faade`） | 6/6 CTest 通过 |
| D-02 | `decompress` 输出缺少 `header size`，与 `compress` 不一致 | `src/main.c` 漏打印 `stats.header_size` | 补齐 `header size` 打印并同步 `README.md`（提交 `f0faade`） | 6/6 CTest 通过 |
| D-03 | CLion 打开迁至 CMake 后的项目仍按旧 Makefile 加载 | `.idea/workspace.xml` 残留旧 Makefile 缓存 | 清理本地 `.idea/` 并重开目录加载 CMake 预设（未改动仓库源码） | 正常识别 6 个构建目标 |

---

## 第 5 章 总结与展望

- **工作总结**：完成纯 C11 哈夫曼日志归档工具 `hufflog`，实现双模式文件头、独立进程解压、跨平台构建验证与 16 组基准实验分析，所有数据均可按 `README.md` 一键复现。
- **不足与展望（与《开题报告》附录 4 项困难闭环呼应）**：开题阶段预判的 4 项技术困难（同频建树一致性、位流补齐截断、极端边界溢出、跨平台字节序与构建）均已通过确定性 `(weight, order_id)`、`orig_size` + 零填充校验、边界保护及 `write_le`/`CMakePresets.json` 妥善解决。当前仍存在以下局限与改进方向：① 0 阶统计未利用子串重复，后续可叠加 LZ77 滑动窗口升级为 DEFLATE 类混合算法；② HUF1 未内置 CRC32 校验和，无法单独检测位翻转；③ 尚未支持多文件/目录打包；④ 基准数据采自 Debug 构建且含进程启动开销，后续可补测 Release 纯内部耗时。

---

## 附录 A：表 A-1 完整测试用例（代表性全覆盖汇总）

| 编号 | 类别 | 测试场景 | 输入 / 操作 | 预期输出 | 实际结果 | 结论 |
| :---: | :---: | :--- | :--- | :--- | :--- | :---: |
| TC-01 | 正常 | 分块频度统计 | 含 0/255/CRLF 等混合字节及 4095/4096/4097/8193 B 文件 | 各字节计数与总长精确一致 | 与预期逐项一致（`test_freq`） | 通过 |
| TC-02 | 正常 | 最小堆同频与容量 | 反向插入 256 项含 64 位权重节点并依次弹出 | 按 `(weight, order_id)` 升序，第 257 项报 `HEAP_FULL` | 完全一致（`test_min_heap`） | 通过 |
| TC-03 | 正常 | `"AABC"` 双模式往返 | 无换行 `AABC`，分别 `-H freq` 与 `-H tree` 压缩解压校验 | `freq` 1038 B、`tree` 18 B，正文 `0x2C`，逐字节一致 | 完全一致（`test_codec`/`cli`） | 通过 |
| TC-04 | 正常 | `"ABBA"` 双模式往返 | 无换行 `ABBA`，双模式压缩解压校验 | `freq` 1038 B、`tree` 17 B，正文 `0x60`，逐字节一致 | 完全一致（`test_codec`） | 通过 |
| TC-05 | 正常 | 独立进程解压 | `test_codec` 生成 8192 B 全字节归档，新进程 `--restore` 解压 | `freq` 9229 B、`tree` 8525 B，逐字节一致 | 完全一致（`run_case.cmake`） | 通过 |
| TC-06 | 正常 | `stats` 码表输出 | `hufflog stats` 对 `ABBA` 执行 | 按 `0x41`、`0x42` 升序输出频度、码长 `1` 与码字 `0`/`1` | 完全一致（`test_cli.cmake`） | 通过 |
| TC-07 | 边界 | 空文件（0 B） | 0 字节文件双模式往返及 `compress` 输出 | `freq` 1037 B、`tree` 13 B，还原 0 B，比率/速度 `N/A` | 完全一致（`test_codec`/`cli`） | 通过 |
| TC-08 | 边界 | 单字节重复 | 1 个及 9 个 `'A'` 双模式往返 | 码长强制为 1 位 `0`，9 个 A 载荷 2 零字节，精确还原 | 完全一致（`test_huffman`/`codec`） | 通过 |
| TC-09 | 边界 | 最长码字（255 位） | 256 叶子连续向右分支构造斜树 | 最深两叶子 `len == 255`，再加深报 `HUFF_INVALID_TREE` | 完全一致（`test_huffman`） | 通过 |
| TC-10 | 边界 | 位流跨字节与零填充 | 1–16 位逐长读写 + `0x81` 非零低位测试 | 前 16 组 `BIT_OK`，`0x81` 报 `BIT_INVALID_PADDING` | 完全一致（`test_bitstream`） | 通过 |
| TC-11 | 异常 | 非法树结构校验 | 构造缺孩子、越界、环、共享子树、重复叶子、孤立节点 | 均返回 `HUFF_INVALID_TREE` | 全部检出（`test_huffman`） | 通过 |
| TC-12 | 异常 | 损坏与截断归档 | 坏 Magic `"BAD!"`、非法模式 `0xFF`、截断、重复叶子树头 | 解压返回非零并报错，不留残余输出 | 全部检出（`test_codec`/`check_faults.py`） | 通过 |
| TC-13 | 异常 | 文件保护与同路径 | 对已存在目标或输入输出同路径执行压缩/解压 | 拒绝覆盖，原文件内容字节不变，返回非零 | 全部拦截（`test_codec`/`check_faults.py`） | 通过 |
| TC-14 | 异常 | `verify` 差异定位 | 对比 `"ABAB"` 与 `"ABBA"`（或 `"AB"` 与 `"ABC"`） | 返回非零，`stderr` 报告首个差异偏移 `2` | 完全一致（`check_faults.py`/`test_cli.cmake`） | 通过 |

> 注：另有可选 4 GiB 稀疏文件溢出边界测试位于 `tests/test_freq.c`（`cmake --workflow --preset large` 启用），本次整理未重跑该项。

---

## 附录 B：答辩记录表

答辩后将 [qa.md](qa.md) 第二节的现场《答辩情况记录表》填入模板表 B-1。

---

## 附录 C：表 C-1 源代码与脚本文件清单（精确行数）

| 文件路径 | 功能说明 | 行数 |
| :--- | :--- | :---: |
| `include/freq.h` | 定义 256 项频度表、统计状态与统计接口 | 24 |
| `include/min_heap.h` | 定义最小堆结构与初始化/入堆/出堆接口 | 30 |
| `include/huffman.h` | 定义静态节点池、下标哨兵、码表与建树/编码接口 | 53 |
| `include/bitstream.h` | 声明 MSB-first 位读写器与对齐校验接口 | 41 |
| `include/codec.h` | 定义 HUF1 模式、统计结果、统一状态码与编解码接口 | 60 |
| `src/freq.c` | 按 4096 B 分块统计原始字节频度并防溢出 | 47 |
| `src/min_heap.c` | 数组二叉最小堆（双关键字比较、上浮与下沉） | 82 |
| `src/huffman.c` | 最小堆建树与 DFS 校验/前缀码生成 | 112 |
| `src/bitstream.c` | 1 字节位缓冲 MSB-first 打包/读取与零填充检查 | 75 |
| `src/codec.c` | HUF1 双模式头部、正文编解码、分析与逐字节比对 | 449 |
| `src/main.c` | 命令行入口，提供四条命令、计时、统计打印与退出码 | 187 |
| `tests/test_freq.c` | 频度模块单元与可选 4 GiB 边界测试 | 107 |
| `tests/test_min_heap.c` | 最小堆容量、排序与异常测试 | 89 |
| `tests/test_huffman.c` | 建树、255 位深度与非法树校验测试 | 132 |
| `tests/test_bitstream.c` | 位流跨字节读写、零填充与 EOF 测试 | 55 |
| `tests/test_codec.c` | 双模式归档字节核对、独立进程解压与篡改测试 | 151 |
| `tests/run_case.cmake` | CTest 独立临时目录隔离与双进程驱动脚本 | 23 |
| `tests/test_cli.cmake` | 四条 CLI 命令的端到端 CTest 脚本 | 155 |
| `tests/gen_logs.py` | 固定种子 2026 生成两类 4 档合成日志 | 32 |
| `tests/check_faults.py` | 11 项 CLI 故障注入与原文件保护检查 | 53 |
| `tests/run_bench.py` | 运行 16 组预热+5 次中位数基准并输出 `docs/data/results.csv` | 83 |
| `tests/plot_results.py` | 用 matplotlib 绘制 `ratio.png` 与 `speed.png` | 47 |
| `CMakeLists.txt` | C11 静态库 `huffcore`、CLI `hufflog` 与 6 组 CTest 构建定义 | 61 |
| `CMakePresets.json` | `debug`、`sanitize`、`large` 配置/构建/测试工作流预设 | 63 |
| **合计（24 个文件）** | — | **2211** |

- **复现与运行说明**：构建与测试执行 `cmake --workflow --preset debug`（macOS/Linux 可加跑 `sanitize`）；基准实验依次执行 `python -B tests/gen_logs.py`、`check_faults.py`、`run_bench.py`、`plot_results.py`。

---

## Word 导出 PDF 前自查（对照指导书 §4.5）

- [ ] A4 纵向，左右 2.0 cm、上下 2.5 cm；正文 12 pt（宋体 + Times New Roman），1.5 倍行距、两端对齐、首行缩进 2 字符且段前段后为 0。
- [ ] 封面、承诺书、摘要隐藏页眉页码；目录用小写罗马数字；正文、参考文献与附录用阿拉伯数字连续编号。
- [ ] 封面项目名与页眉题名一致，目录页码已右键“更新域”。
- [ ] 图题在下、表题在上，单倍行距；正文中每张图表均有交叉引用（如“如图 4-1 所示”“见表 4-2”）。
- [ ] 所有代码片段为等宽字体、无横向溢出。
- [ ] 核对本地草稿与姓名/学号等个人信息按学校提交要求在本地填写准确，不提交至公共 Git 仓库。
