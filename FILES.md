# hufflog 文件索引

从 [README.md](README.md) 查看进度和运行命令。阅读算法时可以从测试里的输入和期望结果开始，再对照头文件和实现。

## 模块与测试

| 文件 | 用途 |
| --- | --- |
| [include/freq.h](include/freq.h) | 定义 256 项频度表、统计状态和文件统计入口。 |
| [src/freq.c](src/freq.c) | 每次读取最多 4096 字节，统计各字节次数和总长度，处理读取、关闭和计数溢出错误。 |
| [tests/test_freq.c](tests/test_freq.c) | 生成二进制样本，核对所有计数、分块边界和失败路径。可选测 4 GiB 边界。 |
| [include/min_heap.h](include/min_heap.h) | 定义最小堆、容量和初始化、插入、弹出操作。 |
| [src/min_heap.c](src/min_heap.c) | 比较树节点的权重与编号，通过上浮和下沉维持堆序。 |
| [tests/test_min_heap.c](tests/test_min_heap.c) | 检查空堆、满堆、无效参数、同频排序、64 位权重和建树时追加节点。 |
| [include/huffman.h](include/huffman.h) | 定义堆已使用的节点池、下标和空值标记，以及建树和码表生成接口。 |
| [src/huffman.c](src/huffman.c) | 用最小堆合并节点，通过深度优先遍历检查树结构并生成前缀码。 |
| [tests/test_huffman.c](tests/test_huffman.c) | 从文件统计到编码的联合测试，检查同频排序、最大权重、最长码字和非法树。 |
| [include/bitstream.h](include/bitstream.h) | 声明按位读写、字节对齐和填充检查接口。 |
| [src/bitstream.c](src/bitstream.c) | 按最高位优先打包和读取，校验零填充。 |
| [tests/test_bitstream.c](tests/test_bitstream.c) | 核对实际字节、跨字节读写、补齐、EOF 及非法参数。 |
| [include/codec.h](include/codec.h) | 定义 HUF1 模式、统计结果和统一状态码，声明压缩、解压、分析和比对接口。 |
| [src/codec.c](src/codec.c) | 处理 HUF1 频度表头、前序树头、正文编解码、统计与逐字节比对。 |
| [tests/test_codec.c](tests/test_codec.c) | 检查归档字节、独立进程解压、损坏样例和已有文件保护。 |

## 工程文件

| 文件 | 用途 |
| --- | --- |
| [Makefile](Makefile) | 编译和运行五组测试，为每次运行分配并清理专用临时目录。 |
| [README.md](README.md) | 项目简介、当前进度、测试命令及环境要求。 |
| [AGENTS.md](AGENTS.md) | 协作、实现、验证和交付约定。 |
| [FILES.md](FILES.md) | 本文件，记录各文件职责和实现状态。 |
| [.gitignore](.gitignore) | 指定 Git 忽略的本地配置、文档和临时产物。 |
| [LICENSE](LICENSE) | MIT 许可证及版权声明。 |

## 本地资料

当前 Git 忽略 `docs/`，以下资料只在保留该目录的工作区可用。

| 路径 | 用途 |
| --- | --- |
| `docs/plan.md` | 课程题目、任务分工、实施阶段、实验与验收要求。 |
| `docs/architecture.md` | 模块关系、HUF1 文件布局和可手算的编解码样例。 |
| `docs/interfaces.md` | 头文件依赖、数据所有权、命令调用顺序和错误码映射。 |

`Temp/` 存放临时产物，`.idea/` 和 `.DS_Store` 属于本地工具配置。
