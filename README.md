# hufflog

hufflog 是一个用 C11 编写的单文件日志归档工具。它按字节统计频度，用哈夫曼编码压缩正文。解压时只需归档文件，无需另存码表。

## 阅读指南

组员可以先读[项目总览](docs/for_human/total.md)，再按任务查看[团队分工与协作流程](docs/for_human/team_workflow.md)、[核心算法讲解](docs/for_human/huffman_core.md)和 [HUF1 手算示例](docs/for_human/huf1_format_and_example.md)。

- [总体架构](docs/architecture.md) 介绍模块关系、HUF1 格式和手算样例。
- [接口与调用约定](docs/interfaces.md) 说明数据归属、调用顺序与错误处理。
- [文件索引](FILES.md) 按模块列出源码、头文件和测试的职责。

## 代码与测试

当前 `main` 提供公共设计文档。完整的五个核心模块和对应测试位于 `feature/huffman-core`，其他工作分支的实现进度可能不同。文档中的 CLI 命令是接口设计，尚未提供命令行程序。

调用 `include/codec.h` 中的 `encode_file` 和 `decode_file` 时，请提供尚不存在的输出路径。程序排他创建输出，出错时关闭并删除本次新建的文件。运行中目标路径可见，进程被强制终止时可能留下不完整文件。HUF1 没有校验和，可用 `verify_files` 对照原始文件检查内容。

在包含完整核心实现的分支上，使用 Make 和支持 C11 的编译器运行以下测试。命令适用于 macOS 和 Linux。

```sh
make test
make sanitize
make test-large
```

- `make test` 运行最小堆、频度统计、哈夫曼树、位流和编解码测试，包含独立进程解压与字节比对。
- `make sanitize` 用 AddressSanitizer 和 UndefinedBehaviorSanitizer 运行常规测试，需要编译器支持。
- `make test-large` 额外验证 64 位文件长度和单项频度溢出。此项需要 64 位 long，建议在支持稀疏文件的文件系统运行。测试文件逻辑大小为 4 GiB 加 1 字节，文件系统不支持稀疏文件时可能占用相应磁盘空间。

可用 `make test CC=clang` 指定编译器。
