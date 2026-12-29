# hufflog 项目总览

本文档面向刚接触数据结构课程的本科生，概括本项目的目标、核心原理、整体结构、当前进度以及文档导航。

## 1. 这个项目要做什么

`hufflog` 是《数据结构课程设计》选题 20 的实现：**基于哈夫曼压缩的日志归档工具**，使用 **C11** 编写，不依赖任何第三方库。

项目的核心目标可以概括为一句话：

> **把一份原始日志文件压缩成一个 `.huf` 归档文件；然后在一个全新的进程中，只凭这个 `.huf` 文件，把原始日志一字节不差地还原出来。**

这里的“无损”非常严格：不是“肉眼看起来差不多”，而是原始文件与还原文件的长度相同，且从第 0 个字节到最后一个字节完全一致。

同时，项目需要支撑课程设计的三项要求：

1. **算法与方案对比**：手写最小堆与哈夫曼树，并同时实现两种文件头方案——定长频度表头（`freq`）和前序树位流头（`tree`），比较它们在不同文件大小和字符稀疏度下的空间开销。
2. **实验测量与分析**：在至少两类日志（访问日志、错误日志）和多个规模档位上记录原始大小、归档大小、还原大小、压缩率以及压缩/解压耗时，绘制对比图表并分析适用性。
3. **工程化与团队协作**：把程序拆成职责清晰的模块，通过 Git 分支协作完成开发、测试、文档与答辩。

## 2. 核心原理直觉：为什么能压缩？

计算机中，每个普通字节（`0` 到 `255`）默认都占 **8 位（bit）**。但在真实的文本日志里，不同字符出现的频率极不均衡：空格、数字、`/`、换行符、常见英文字母可能出现成千上万次，而一些符号只出现寥寥几次，甚至完全不出现。

哈夫曼编码（Huffman Coding）的核心思想很朴素：

- **高频短码，低频长码**：给出现次数多的字节分配短的二进制编码（比如 1～3 位），给出现次数少的字节分配长的二进制编码（比如 7～12 位）。这样整体算下来，总位数会少于原来的“每个字节固定 8 位”。
- **前缀码保证没有歧义**：变长编码有一个直觉上的问题——读到 `010` 时，怎么知道它是“一个叫 `010` 的符号”，还是“`0` + `10`”？哈夫曼树把所有真实字节都放在**叶子节点**上，内部节点不存放字节。因为从根到任意叶子的路径都不可能是另一条从根到叶子路径的前缀，所以解码器只要从根出发、按 `0` 向左走、按 `1` 向右走，一走到叶子就能立刻唯一确定一个字节。
- **为什么按字节而不是按字符编码？**：按字节（`0..255`）处理时，程序不需要识别编码格式（ASCII、UTF-8 中文、混合换行符甚至纯二进制文件都能原样统计和还原），也不需要假设文本以 `'\0'` 结尾。

需要提前注意一个常见误解：**哈夫曼压缩并不保证所有文件都会变小**。归档文件里除了压缩后的正文位流，还必须存放“码表信息”（让解压端知道如何重建哈夫曼树）。当文件非常小（例如只有几个字节）或所有字节分布几乎完全均匀时，头部开销可能抵消甚至超过正文的节省。

## 3. 系统整体架构

整个项目分为 5 个核心库模块（**已实现**）和 1 个命令行入口模块（**规划中、待开发**）。下图展示了模块之间的调用方向：

```mermaid
flowchart TD
    M["main（规划中）· 解析命令、打印结果"] --> C["codec（已实现）· 编解码、统计与比对"]
    C --> F["freq（已实现）· 分块统计字节频度"]
    C --> H["huffman（已实现）· 建树、生成码表"]
    C --> B["bitstream（已实现）· 按位读写与对齐"]
    H --> Q["min_heap（已实现）· 取出权重最小的节点"]
```

| 模块 | 头文件与源文件 | 职责一句话说明 | 当前状态 |
| :--- | :--- | :--- | :--- |
| `freq` | [freq.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/freq.h) / [freq.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/freq.c) | 按 4096 字节分块读取文件，统计 256 种字节出现次数与总长度 | 已实现并有单元测试 |
| `min_heap` | [min_heap.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/min_heap.h) / [min_heap.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/min_heap.c) | 用数组实现二叉最小堆，每次弹出权重（及编号）最小的树节点下标 | 已实现并有单元测试 |
| `huffman` | [huffman.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/huffman.h) / [huffman.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/huffman.c) | 用最小堆构建确定性哈夫曼树，再深度优先遍历生成前缀码表 | 已实现并有单元测试 |
| `bitstream` | [bitstream.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/bitstream.h) / [bitstream.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/bitstream.c) | 在 C 标准库 `FILE *` 之上封装高位优先（MSB-first）的按位读写与对齐 | 已实现并有单元测试 |
| `codec` | [codec.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/codec.h) / [codec.c](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/src/codec.c) | 组织 HUF1 两种头部、正文编解码、文件分析统计与逐字节比对 | 已实现并有单元测试 |
| `main` | 规划为 `src/main.c` | 命令行参数解析、调用 `codec`、打印统计信息和错误信息 | 待 `feature/freq-cli` 分支实现 |

这种分层的好处是**职责清晰、便于单独测试**：`min_heap` 不关心文件，`huffman` 不关心文件格式，`bitstream` 不关心哈夫曼树，只有 `codec` 把它们串成完整的归档流程；将来写 `main.c` 时甚至只需要 `#include "codec.h"`。

## 4. 规划中的四条命令如何工作

命令行程序 `hufflog` 规划提供 4 条命令（目前底层对应的库函数已全部在 [codec.h](https://github.com/Endrasn/data-structures-course-project/blob/cf63caf3bb1792d683ae49f5802ffb0e9f4f78e1/include/codec.h) 中声明）：

1. **压缩**：`hufflog compress [-H freq|tree] <input> <output.huf>`（默认 `freq`）
   - 调用 `encode_file`：第 1 遍扫描统计频度 → 建树并生成码表 → 写入 HUF1 文件头 → 第 2 遍扫描原文件逐位写入正文 → 末尾补零对齐并关闭文件。
2. **解压**：`hufflog decompress <input.huf> <restored>`
   - 调用 `decode_file`：读取并校验文件头（自动识别 `freq` 或 `tree`）→ 重建哈夫曼树 → 逐位沿树走到叶子写出字节 → 写满 `orig_size` 字节后校验剩余填充位并停止。
3. **逐字节比对**：`hufflog verify <orig> <restored>`
   - 调用 `verify_files`：同时分块读取两个文件并逐字节比较，若不同则报告首个差异的零基字节偏移。
4. **查看码表**：`hufflog stats <input>`
   - 调用 `analyze_file`：复用压缩的统计、建树与生成码表步骤，但不创建归档文件，供观察高频短码与低频长码。

## 5. 当前项目进度

| 部分 | 状态 | 说明 |
| :--- | :--- | :--- |
| 五个核心模块头文件与实现 | 已完成 | 位于 `feature/huffman-core` 分支（提交 `cf63caf`） |
| 五组单元测试与独立进程解压校验 | 已完成 | 可通过 CMake 的 `debug`、`sanitize`、`large` 工作流运行 |
| 命令行入口 `src/main.c` | 待开发 | 规划由 `feature/freq-cli` 分支完成 |
| CMake 构建与 CTest | macOS 已验证 | `feature/freq-cli` 后续接入 CLI 并验证 Windows |
| 合成日志样本、故障注入、基准测速与图表 | 待开发 | 规划由 `feature/tests-bench` 分支完成 |
| 课程报告 PDF、答辩问答记录表 `docs/qa.md` 与演示 | 待完成 | 规划由 `docs/report-qa` 分支完成 |

## 6. 文档导航

`docs/for_human/` 目录下的 5 篇说明文档按阅读目的整理如下。

- [cmake_ctest.md](cmake_ctest.md) 介绍 Windows 安装、核心分支检出、构建和测试排错。

- [total.md](total.md)：本文件，项目总览与核心概念。
- [huffman_core.md](huffman_core.md)：深入讲解 `feature/huffman-core` 分支里五个核心模块的实现原理、数据结构选择、边界处理与测试体系。
- [compression_principles.md](compression_principles.md)：用 Mermaid 流程图、时序图与 ASCII 内存/位流图串起哈夫曼压缩/解压原理、跨文件函数调用链和《数据结构》知识点对照。
- [huf1_format_and_example.md](huf1_format_and_example.md)：讲解自定义二进制格式 `HUF1` 的设计、`freq` 与 `tree` 两种头部的对比，以及 `AABC`、`ABBA`、空文件、单字节文件的完整手算推导。
- [team_workflow.md](team_workflow.md)：讲解 4 人角色分工、5 个 Git 分支的现状与合并顺序，以及后续开发与本地测试命令。

如果需要查看原始设计规范与验收标准，可对照上级目录文档：

- [architecture.md](../architecture.md)：模块协作关系、HUF1 格式定义与联调样例。
- [interfaces.md](../interfaces.md)：头文件依赖图、数据所有权、调用顺序与错误码映射。
