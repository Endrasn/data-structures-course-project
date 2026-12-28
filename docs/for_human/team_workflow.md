# 团队分工、Git 分支与协作流程

本文说明每个分支的职责、合并顺序、接下来的工作以及本地测试命令。

## 1. 分支现状与角色分工

五个分支共享公共文档。核心代码合入主线之前，完整实现和五组测试在 `feature/huffman-core` 分支。

| Git 分支 | 角色与负责范围 | 主要交付物 |
| :--- | :--- | :--- |
| `main` | 主分支（仅接收审核通过的合并与阶段标签） | 可复现的已验收版本 |
| `feature/huffman-core` | 核心开发与合并负责人：架构设计、核心算法、位流与双模式编解码、审核各分支 | 5 个核心模块与 5 组单元测试（**已完成**） |
| `feature/freq-cli` | 工程与命令行负责人：基于核心库实现 `src/main.c`，接入 CMake 目标并更新 README | 四条 CLI 命令、跨平台构建与复现说明 |
| `feature/tests-bench` | 测试与实验负责人：准备合成日志、端到端测试、故障注入、基准测速 | 无损校验记录、性能数据与对比图表 |
| `docs/report-qa` | 组长、答辩主讲与文档负责人：进度协调、课程报告、`docs/qa.md`、答辩 PPT 与演示 | 最终报告 PDF、答辩材料与现场讲解 |

说明：`6f976b0` 是各工作分支的共同起点（包含最初恢复的 5 个头文件和 `freq`、`min_heap`、`huffman` 三组基础模块与测试）。`feature/huffman-core` 在此基础上又向前推进了 3 个提交，完成了 `bitstream`、`codec` 双模式编解码与对应测试。

## 2. 为什么不能随便乱合并？

由核心开发负责人统一审核并执行合并。各组员只推送自己的工作分支。

1. **先把 `feature/huffman-core` 合入 `main`**：保留完整提交历史，让核心算法、双模式编解码和测试成为主线的稳定底座。
2. **其他三个分支再同步 `main`**：同步后再基于最新 `codec.h` / `codec.c` 开发 CLI、运行基准实验、补充报告数据，避免各分支基于旧版本重复实现或产生大范围冲突。
3. **小步提交与逐个审核**：成员只向自己负责的分支推送，提交信息写清具体改动（如 `feat: ...`、`test: ...`、`docs: ...`），合并前由核心负责人审核并复测。
4. **不要提交产物和大文件**：编译产物、`*.huf`、`*.restored`、临时大日志、`.idea/` 以及 `Temp/` 目录都应排除在 Git 提交之外；实验用的大日志应通过脚本生成，只提交生成脚本和必要的轻量结果汇总。

## 3. 各分支接下来要做的事情

- **`feature/freq-cli`（命令行与跨平台构建）**：
  - 编写 `src/main.c`（只需 `#include "codec.h"`），接入 `compress [-H freq|tree]`、`decompress`、`verify`、`stats` 四条命令。
  - 注意检查命令参数、空文件路径、未知选项和 `codec_status_message` 的错误输出，并返回正确的非零退出码。
  - 在 `CMakeLists.txt` 中为 CLI 添加可执行目标并链接 `huffcore`，补充 CTest 命令行测试，在 Windows（CLion/VS）与 macOS/Linux 上验证构建与测试通过，更新 [README.md](../../README.md)。
- **`feature/tests-bench`（实验数据与性能评估）**：
  - 准备至少两类合成/脱敏日志（访问日志、错误日志），覆盖 `1 KiB`、`100 KiB`、`1 MiB`、`10 MiB` 四档规模，分别跑 `freq` 与 `tree` 两种模式（共 16 组）。
  - 按固定步骤预热 1 次、正式运行 5 次取中位数，记录 `S_orig`、`S_comp`、`S_rest`、头部开销、压缩率、编解码耗时与吞吐速度（MiB/s）。
  - 覆盖故障注入（路径缺失、坏魔数、非法模式、截断、重复叶子、输入输出同路径、等长内容不同文件），并绘制压缩率对比图和编解码速度对比图。
- **`docs/report-qa`（报告与答辩）**：
  - 按课程模板整合摘要、需求与设计、算法实现、测试与分析、总结展望、参考文献和附录，核对排版、图表编号与引用。
  - 答辩前建立 `docs/qa.md` 现场问答记录表，并按 3 分钟流程预演：自动化测试 → `stats` 展示码长分配 → 双模式压缩/解压/校验闭环 → 篡改归档的错误检测演示。

## 4. 本地验证

第一次配置环境请先看 [Windows 安装与 CMake / CTest 使用指南](cmake_ctest.md)。

在包含核心实现的分支根目录使用 CMake 3.25 或更高版本。Windows 和 macOS 使用同一条日常验证命令。

```sh
cmake --workflow --preset debug
```

日常验证应通过五组 CTest 测试。修改频度统计时加跑 `cmake --workflow --preset large`，确认有足够空间容纳 4 GiB 加 1 字节的文件。支持 Sanitizer 的 macOS/Linux 环境可运行 `cmake --workflow --preset sanitize`。

提交时注明平台、编译器、预设和结果。新增文件或命令时同步更新 [FILES.md](../../FILES.md) 和 [README.md](../../README.md)。
