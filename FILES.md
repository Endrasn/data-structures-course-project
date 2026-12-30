# hufflog 文件索引

以下源码、头文件和测试路径以 `feature/huffman-core` 为准。公共文档可在各分支直接阅读，代码文件以各分支实际内容为准。

## 模块与测试

| 文件 | 用途 |
| --- | --- |
| `include/freq.h` | 定义 256 项频度表、统计状态和文件统计入口。 |
| `src/freq.c` | 每次读取最多 4096 字节，统计各字节次数和总长度，处理读取、关闭和计数溢出错误。 |
| `tests/test_freq.c` | 生成二进制样本，核对所有计数、分块边界和失败路径。可选测 4 GiB 边界。 |
| `include/min_heap.h` | 定义最小堆、容量和初始化、插入、弹出操作。 |
| `src/min_heap.c` | 比较树节点的权重与编号，通过上浮和下沉维持堆序。 |
| `tests/test_min_heap.c` | 检查空堆、满堆、无效参数、同频排序、64 位权重和建树时追加节点。 |
| `include/huffman.h` | 定义堆已使用的节点池、下标和空值标记，以及建树和码表生成接口。 |
| `src/huffman.c` | 用最小堆合并节点，通过深度优先遍历检查树结构并生成前缀码。 |
| `tests/test_huffman.c` | 从文件统计到编码的联合测试，检查同频排序、最大权重、最长码字和非法树。 |
| `include/bitstream.h` | 声明按位读写、字节对齐和填充检查接口。 |
| `src/bitstream.c` | 按最高位优先打包和读取，校验零填充。 |
| `tests/test_bitstream.c` | 核对实际字节、跨字节读写、补齐、EOF 及非法参数。 |
| `include/codec.h` | 定义 HUF1 模式、统计结果和统一状态码，声明压缩、解压、分析和比对接口。 |
| `src/codec.c` | 处理 HUF1 频度表头、前序树头、正文编解码、统计与逐字节比对。 |
| `tests/test_codec.c` | 检查归档字节、独立进程解压、损坏样例和已有文件保护。 |
| `src/main.c` | 命令行入口，解析 `compress`、`decompress`、`verify`、`stats` 和 `-h/--help`，调用 codec 接口、计时并打印统计或错误。 |
| `tests/test_cli.cmake` | CTest `cli` 测试脚本：跨平台验证双模式压缩解压闭环、空文件、单字符、`stats` 输出和常见报错退出码。 |

## 工程文件

| 文件 | 用途 |
| --- | --- |
| `CMakeLists.txt` | 构建 C11 静态库 `huffcore` 和可执行目标 `hufflog`（链接 `huffcore`），注册 CTest 测试（含 `cli`）和可选检查。 |
| [CMakePresets.json](https://github.com/Endrasn/data-structures-course-project/blob/f97ac3183796db1c812ebebcead770a2ee62c3ee/CMakePresets.json) | 定义 debug、sanitize 和 large 配置、构建、测试与工作流预设。 |
| [tests/run_case.cmake](https://github.com/Endrasn/data-structures-course-project/blob/f97ac3183796db1c812ebebcead770a2ee62c3ee/tests/run_case.cmake) | 隔离每次测试的工作目录，启动独立解压进程并清理样本。 |
| [README.md](README.md) | 项目简介、当前进度、测试命令及环境要求。 |
| [FILES.md](FILES.md) | 本文件，记录各文件职责和实现状态。 |
| [.gitignore](.gitignore) | 指定不纳入版本控制的文件。 |
| [LICENSE](LICENSE) | MIT 许可证及版权声明。 |
| [docs/architecture.md](docs/architecture.md) | 模块依赖、归档格式和手算样例。 |
| [docs/interfaces.md](docs/interfaces.md) | 函数调用、数据归属、错误处理和验收条件。 |
| [docs/for_human/total.md](docs/for_human/total.md) | 组员阅读入口，介绍项目目标、核心概念和进度。 |
| [docs/for_human/huffman_core.md](docs/for_human/huffman_core.md) | 对照源码理解五个模块和测试。 |
| [docs/for_human/compression_principles.md](docs/for_human/compression_principles.md) | 图解哈夫曼压缩/解压原理、跨文件函数调用链与数据结构知识点对照。 |
| [docs/for_human/huf1_format_and_example.md](docs/for_human/huf1_format_and_example.md) | 逐位推导两种文件头和正文。 |
| [docs/for_human/team_workflow.md](docs/for_human/team_workflow.md) | 分工、分支协作、合并顺序和验证命令。 |
| [docs/for_human/cmake_ctest.md](docs/for_human/cmake_ctest.md) | Windows 工具安装、分支选择、CMake 工作流与 CTest 排错。 |

## 基准实验

| 文件 | 用途 |
| --- | --- |
| [tests/gen_logs.py](tests/gen_logs.py) | 生成两类日志、四档规模的固定种子样本。 |
| [tests/check_faults.py](tests/check_faults.py) | 检查失败退出、差异偏移、输入保护和失败输出清理。 |
| [tests/run_bench.py](tests/run_bench.py) | 运行 16 组 CLI 实验，校验每次还原并汇总五次正式测量。 |
| [tests/plot_results.py](tests/plot_results.py) | 读取 CSV，分别绘制压缩率与吞吐量。 |
| [docs/data/results.csv](docs/data/results.csv) | 本机 Debug 基准的环境、字节数、压缩率、耗时和速度。 |
| [docs/charts/ratio.png](docs/charts/ratio.png) | 两种头部模式的归档大小占比。 |
| [docs/charts/speed.png](docs/charts/speed.png) | 两种模式的压缩和解压速度。 |

## 报告与答辩材料

| 文件 | 用途 |
| --- | --- |
| [docs/report/defense_brief.md](docs/report/defense_brief.md) | 答辩一页纸摘要、四人全员分工口播提纲与现场演示脚本。 |
| [docs/report/qa.md](docs/report/qa.md) | 10 道高频答辩追问统一口径与空白《答辩情况记录表》。 |
| [docs/report/ppt_outline.md](docs/report/ppt_outline.md) | 9 页答辩 PPT 大纲、每页要点与配图来源。 |
| [docs/report/final_report_guide.md](docs/report/final_report_guide.md) | 最终课程设计报告素材速查（含中英文摘要、16 组数据表、测试用例表、代码行数表）。 |
| [docs/report/proposal_draft.md](docs/report/proposal_draft.md) | 开题报告填写稿（隐私字段保留占位符）。 |
| [docs/report/requirements_draft.md](docs/report/requirements_draft.md) | 需求分析报告填写稿（隐私字段保留占位符）。 |
