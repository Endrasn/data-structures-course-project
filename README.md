# hufflog

数据结构课程设计，使用 C11 实现单文件哈夫曼日志归档工具。已实现字节频度统计、最小堆、哈夫曼建树、码表生成和位流读写。已支持 freq 归档与独立解压，命令行程序尚未实现。

参见[文件索引](FILES.md)和[开发指南](AGENTS.md)。本地设计资料位于 Git 忽略的 `docs/` 目录。

## 运行单元测试

在 macOS 或 Linux 项目根目录使用 Make 和支持 C11 的编译器。

```sh
make test
make sanitize
make test-large
```

- `make test` 运行最小堆、频度统计、哈夫曼树、位流和编解码测试，包含独立进程解压与字节比对。
- `make sanitize` 用 AddressSanitizer 和 UndefinedBehaviorSanitizer 运行常规测试，需要编译器支持。
- `make test-large` 额外验证 64 位文件长度和单项频度溢出。此项需要 64 位 long，建议在支持稀疏文件的文件系统运行。测试文件逻辑大小为 4 GiB 加 1 字节，文件系统不支持稀疏文件时可能占用相应磁盘空间。

每次运行在 `Temp/` 下创建独立目录，退出时清理该目录。可用 `make test CC=clang` 指定编译器。
