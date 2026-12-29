# hufflog

hufflog 是一个用 C11 编写的单文件日志归档工具。它按字节统计频度，用哈夫曼编码压缩正文。解压时只需归档文件，无需另存码表。

## 阅读指南

**第一次运行项目？** 从 [Windows 安装与 CMake / CTest 使用指南](docs/for_human/cmake_ctest.md) 开始。文档已同步到各分支，运行测试请使用 `feature/huffman-core` 分支。

组员可以先读[项目总览](docs/for_human/total.md)，再按任务查看[团队分工与协作流程](docs/for_human/team_workflow.md)、[压缩原理与调用链图解](docs/for_human/compression_principles.md)、[核心算法讲解](docs/for_human/huffman_core.md)和 [HUF1 手算示例](docs/for_human/huf1_format_and_example.md)。

- [总体架构](docs/architecture.md) 介绍模块关系、HUF1 格式和手算样例。
- [接口与调用约定](docs/interfaces.md) 说明数据归属、调用顺序与错误处理。
- [文件索引](FILES.md) 按模块列出源码、头文件和测试的职责。

## 代码与测试

当前 `main` 提供公共设计文档。完整的五个核心模块和对应测试位于 `feature/huffman-core`，其他工作分支的实现进度可能不同。文档中的 CLI 命令是接口设计，尚未提供命令行程序。

调用 `include/codec.h` 中的 `encode_file` 和 `decode_file` 时，请提供尚不存在的输出路径。程序排他创建输出，出错时关闭并删除本次新建的文件。运行中目标路径可见，进程被强制终止时可能留下不完整文件。HUF1 没有校验和，可用 `verify_files` 对照原始文件检查内容。

## 用 CMake 和 CTest 验证核心库

在包含完整核心实现的分支根目录运行。需要 CMake 3.25 或更高版本（含 CTest）和支持 C11 的工具链。Windows 可用 Visual Studio 的“使用 C++ 的桌面开发”工作负载，macOS 可用 Xcode Command Line Tools，Linux 可用 GCC 或 Clang。使用终端时先确认 `cmake --version` 和 `ctest --version` 可用。

日常开发只需一条命令，依次配置、编译和运行测试。

```sh
cmake --workflow --preset debug
```

| 预设 | 用途 |
| --- | --- |
| `debug` | 编译静态库 `huffcore` 和五组测试。编解码测试另起进程解压两种归档并逐字节比对。 |
| `sanitize` | 在支持 ASan 和 UBSan 的 macOS、Linux Clang/GCC 工具链上运行五组测试。 |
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
