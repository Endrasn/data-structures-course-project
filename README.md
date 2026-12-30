# hufflog

hufflog 是一个用 C11 编写的单文件日志归档工具。它按字节统计频度，用哈夫曼编码压缩正文。解压时只需归档文件，无需另存码表。

## 阅读指南

**第一次运行项目？** 从 [Windows 安装与 CMake / CTest 使用指南](docs/for_human/cmake_ctest.md) 开始。文档已同步到各分支，运行测试请使用 `feature/huffman-core` 分支。

组员可以先读[项目总览](docs/for_human/total.md)，再按任务查看[团队分工与协作流程](docs/for_human/team_workflow.md)、[压缩原理与调用链图解](docs/for_human/compression_principles.md)、[核心算法讲解](docs/for_human/huffman_core.md)和 [HUF1 手算示例](docs/for_human/huf1_format_and_example.md)。

- [总体架构](docs/architecture.md) 介绍模块关系、HUF1 格式和手算样例。
- [接口与调用约定](docs/interfaces.md) 说明数据归属、调用顺序与错误处理。
- [文件索引](FILES.md) 按模块列出源码、头文件和测试的职责。

## 代码与测试

当前分支已包含五个核心模块、静态库 `huffcore` 以及命令行程序 `hufflog`（`src/main.c`）。调用 `include/codec.h` 中的 `encode_file` 和 `decode_file`（或 CLI 的 `compress`、`decompress`）时，请提供尚不存在的输出路径。程序排他创建输出，不会覆盖已有文件，出错时关闭并删除本次新建的文件。运行中目标路径可见，进程被强制终止时可能留下不完整文件。HUF1 没有校验和，可用 `verify_files`（或 CLI 的 `verify`）对照原始文件检查内容。

## 命令行用法（hufflog）

构建后可直接运行 `hufflog`（Windows 下为 `hufflog.exe`，多配置生成器位于构建目录的 `Debug/` 下）：

```text
hufflog compress [-H freq|tree] <input> <output.huf>
hufflog decompress <input.huf> <restored>
hufflog verify <original> <restored>
hufflog stats <input>
hufflog -h | --help
```

- `compress`：压缩文件，默认使用 `freq` 频度表头模式，`-H tree` 切换为前序树头模式，`-H freq` 显式指定频度表模式。成功后向 stdout 打印模式（`mode`）、原大小、头大小、归档大小、耗时、压缩率（`archive_size / orig_size`）和速度（`bytes/s`）。原大小为 0 时压缩率打印 `N/A`；原大小为 0 或耗时为 0 时速度打印 `N/A`。
- `decompress`：自动识别归档的头部模式并解压，打印识别到的模式、原始大小、头大小、归档大小、耗时和速度（空文件或耗时为 0 时速度为 `N/A`）。
- `verify`：逐字节比较原始文件与还原文件。一致时返回 `0`；不一致时在 stderr 打印首个差异的字节偏移（含一方提前结束的情况，偏移等于较短文件长度）并返回非零退出码。
- `stats`：只分析不生成归档，按字节值 `0..255` 升序打印非零频度字节的十六进制（`0xXX`）、字符（不可打印字符显示为 `.`）、频度、码长和码字。码字由 `bits[0..len)` 中的 `0`/`1` 数字逐位输出。
- 帮助与报错：`-h` 或 `--help` 打印用法并返回 `0`。参数错误、`compress`/`decompress`/`stats` 的 codec 失败（用 `codec_status_message` 说明）或 `verify` 不一致都会向 stderr 输出英文提示并返回非零退出码。所有命令行输出均为英文，避免 Windows 控制台编码问题。

示例：

```sh
cmake --preset debug
cmake --build --preset debug
./Temp/build/debug/hufflog compress -H tree sample.log sample.tree.huf
./Temp/build/debug/hufflog decompress sample.tree.huf restored.log
./Temp/build/debug/hufflog verify sample.log restored.log
./Temp/build/debug/hufflog stats sample.log
```

## 用 CMake 和 CTest 验证核心库

在包含完整核心实现的分支根目录运行。需要 CMake 3.25 或更高版本（含 CTest）和支持 C11 的工具链。Windows 可用 Visual Studio 的“使用 C++ 的桌面开发”工作负载，macOS 可用 Xcode Command Line Tools，Linux 可用 GCC 或 Clang。使用终端时先确认 `cmake --version` 和 `ctest --version` 可用。

日常开发只需一条命令，依次配置、编译和运行测试。

```sh
cmake --workflow --preset debug
```

| 预设 | 用途 |
| --- | --- |
| `debug` | 编译静态库 `huffcore`、可执行程序 `hufflog`、核心五组测试和命令行测试 `cli`（`tests/test_cli.cmake`）。编解码测试另起进程解压两种归档并逐字节比对。 |
| `sanitize` | 在支持 ASan 和 UBSan 的 macOS、Linux Clang/GCC 工具链上运行核心五组测试和 `cli` 测试。 |
| `large` | Release 构建，另加一项 4 GiB 频度边界测试。建议使用支持稀疏文件的卷，并预留至少 4 GiB 加 1 字节的空间。 |

按需运行额外检查。

```sh
cmake --workflow --preset sanitize
cmake --workflow --preset large
```

需要单独编译或排查测试时，可将第一条工作流拆开。最后一行只重跑编解码测试。

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
ctest --preset debug -R "^codec$" -V
```

预设将构建目录分隔在 `Temp/build/<预设名>/`。每次测试在独立目录运行，结束后清理样本，保留构建缓存和 CTest 日志。CLion、Visual Studio 或 VS Code 的 CMake Tools 可打开项目根目录并选择 `debug` 预设。接入 CLI 时，在 CMake 中创建可执行目标并链接 `huffcore`，即可继承公开头文件目录。

## 复现基准实验

在项目根目录执行以下命令，需要 Python 3.9+、matplotlib 3.7+ 和通过 debug 预设编译的 hufflog。

```sh
cmake --workflow --preset debug
python -m pip install "matplotlib>=3.7"
python -B tests/gen_logs.py
python -B tests/check_faults.py
python -B tests/run_bench.py
python -B tests/plot_results.py
```

生成器使用固定种子 2026。每类日志取同一数据流的四个定长前缀，末行可能截断。两种模式使用相同输入。每组先预热一次，再分别取五次压缩、解压的耗时中位数。每次解压都执行逐字节校验。计时包含进程启动、文件读写和退出，小文件的吞吐量会受启动开销影响。速度按未压缩数据量除以耗时计算（MiB/s），压缩率为归档大小占原大小的百分比，包含头部。实测数据见 [results.csv](docs/data/results.csv)、[压缩率图](docs/charts/ratio.png)和[速度图](docs/charts/speed.png)。
