# 答辩 PPT 大纲（9 页 · 全员分工版）

> 建议风格：白底深蓝/深灰学术风，字号 ≥ 18 pt，每页只放核心结论与图表，不堆大段源码。

| 页码 | 页面标题 | 主讲成员 | 画面核心要点 | 配图 / 素材来源 |
| :---: | :--- | :---: | :--- | :--- |
| **1** | **封面：基于哈夫曼压缩的日志归档工具（`hufflog`）** | 成员 1 | 项目名、课程名、班级与 4 名成员（【待本地填写】）、指导教师、日期、版本基线 `b9456ef` | 底部放一行关键指标：`纯 C11 · 零第三方库 · 16 组 100% 无损 · 6/6 CTest` |
| **2** | **项目背景、目标与分工** | 成员 1 | 痛点（文本日志字符频度高度不均，定长 8 位浪费空间）→ 目标（字节级无损 + `freq`/`tree` 对比 + 实验评估）→ 4 人分工表（成员 1 组长/核心、成员 2 CLI、成员 3 实验、成员 4 文档/验收） | 分工简表（来源 `docs/for_human/team_workflow.md`） |
| **3** | **系统总体架构与模块解耦** | 成员 1 | 分层调用图：`main` → `codec` → `freq` / `huffman`（`min_heap`）/ `bitstream`；强调单一职责、独立可测、零外部依赖 | 重绘或截图 `docs/for_human/compression_principles.md` 第 1 节流程图 |
| **4** | **核心数据结构选型** | 成员 1 | ① `FreqTable.count[256]` 桶计数 $O(N)$；② 静态数组节点池 `nodes[511]`（满二叉树 $2k-1$，零 `malloc`）；③ `MinHeap` 借用树地址只移下标，`(weight, order_id)` 双关键字建树 $O(k \log k)$；④ `BitWriter`/`BitReader` MSB-first 打包 | 内存“借用”示意图 + `"AABC"` 哈夫曼树（来源 `docs/for_human/compression_principles.md` 第 2 节） |
| **5** | **HUF1 归档格式与双头部设计** | 成员 1 | 公共 13 B 前缀（`"HUF1"` + `mode` + 8 B 小端 `orig_size`）；`freq` 模式（固定 `1037 B`）vs `tree` 模式（前序位流 `10k-1` 位，最大 `333 B`）；以 `"AABC"` 对比 `1038 B` vs `18 B` | 双头部布局图（来源 `docs/for_human/compression_principles.md` 第 4 节） |
| **6** | **CLI 工程实现与跨平台验证** | 成员 2 | 4 条命令表（`compress`/`decompress`/`verify`/`stats`）；`main.c` 仅依赖 `codec.h`；纯 C11 + 英文输出兼容 Windows；CMake 预设（`debug`/`sanitize`/`large`）与 6 组 CTest | 终端截图或现场演示：运行 `cmake --workflow --preset debug` 与 `stats` 输出 |
| **7** | **实验设计与性能结果分析** | 成员 3 | 实验口径（种子 2026、2 类日志 × 4 档规模 × 双模式 = 16 组、预热 1 次 + 5 次取中位数、Windows 11 GCC 16.1.0 Debug）；关键数值：`1 KiB` 膨胀 vs 压缩、`10 MiB` 收敛 `58.84% / 62.29%`、吞吐 `11.3–11.5 / 9.1–9.9 MiB/s` | 直接插入 **`docs/charts/ratio.png`** 与 **`docs/charts/speed.png`**（并排两栏，图下附一句结论） |
| **8** | **无损校验与故障注入测试** | 成员 3 | 独立进程解压（`test_codec --restore`）+ `verify_files` 逐字节比对；空文件、单叶树、255 位斜树边界；11 项故障注入（不存在输入、非法 `-H`、同文件、拒绝覆盖、坏 Magic、非法模式 `0xFF`、截断、重复叶子、`verify` 差异偏移 `2`） | 故障注入汇总简表（来源 `tests/check_faults.py`） |
| **9** | **总结、局限与改进展望** | 成员 4 | 达成全部课程目标（16 组无损、双模式定量对比、可复现工程）；局限（0 阶统计、无校验和、单文件）；改进（LZ77+Huffman、CRC32、目录归档、Release 测速）；致谢与欢迎提问 | 三列要点卡片（已完成 / 局限 / 改进） |

> 提示：若现场时间紧（3～5 分钟），可将第 4、5 页由成员 1 快速串联，把时间留给第 6 页演示和第 7 页图表结论。
