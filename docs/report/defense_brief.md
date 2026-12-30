# hufflog 答辩一页纸与全员分工讲稿

> 本目录为仓库共享的报告与答辩准备材料（`docs/report/`）。所有个人与班级信息均保留 `【待本地填写】` 占位符，不含任何隐私信息。

---

## 一、答辩一页纸摘要（小抄）

- **课程与选题**：数据结构课程设计 选题 20 — 基于哈夫曼压缩的日志归档工具（`hufflog`）
- **当前验收基线**：`main` 分支提交 `b9456ef`（含核心库、CLI、基准实验与图表）
- **技术栈**：纯 C11 标准库（零第三方依赖），CMake 3.25+ / CTest 统一构建（macOS / Windows / Linux 通用）
- **核心设计亮点**：
  1. **静态节点池，零动态内存**：最多 256 种字节对应满二叉树最多 `2×256-1 = 511` 个节点，`HuffTree` 内置 `nodes[511]`，彻底杜绝 `malloc`/`free` 泄漏与悬垂指针。
  2. **数组二叉最小堆**：`MinHeap` 借用 `HuffTree` 指针，只搬运 2 字节下标 `HuffIndex`，建树复杂度从线性扫描的 $O(k^2)$ 降到 $O(k \log k)$。
  3. **确定性重建规则**：比较键为 `(weight, order_id)`（叶子 `order_id = 字节值`，内部节点从 `256` 递增，先左后右），保证跨平台、双进程重建同一棵树。
  4. **HUF1 双头部模式对比**：共享 13 字节小端序前缀与 MSB-first 正文位流，对比定长频度表头 `freq`（恒定 `1037 B`）与前序树位流头 `tree`（`13 + ceil((10k-1)/8) B`，最大 `333 B`）。
  5. **严格无损与工程防错**：排他创建 `"wbx"` 拒绝覆盖原文件、独立进程只凭 `.huf` 解压、`verify_files` 逐字节比对、损坏/截断自动清理半成品。
- **核心实验结论**（Windows 11 + GCC 16.1.0 Debug，固定种子 `2026`，预热 1 次 + 正式 5 次取中位数）：
  - **无损率**：2 类日志 × 4 档规模 × 2 种模式共 **16 组 100% 字节级一致**（`S_rest == S_orig`）。
  - **头部开销与压缩率**：
    - `1 KiB` 小文件：`freq` 头 `1037 B` 导致归档膨胀到 **159.67%（access）/ 163.28%（error）**；`tree` 头仅 `62 / 63 B`，压缩率为 **64.45% / 68.16%**。
    - `10 MiB` 大文件：头部占比降至 `< 0.01%`，双模式收敛到 **58.84%（access）/ 62.29%（error）**。
    - 每档 `S_comp(freq) - S_comp(tree)` 严格等于头长差（`access` 差 `975 B`，`error` 差 `974 B`），验证双模式正文完全一致。
  - **吞吐速度（10 MiB，Debug 未开优化）**：压缩约 **11.33–11.55 MiB/s**，解压约 **9.15–9.86 MiB/s**。
  - **自动化验证**：6 组 CTest（`freq`、`min_heap`、`huffman`、`bitstream`、`codec`、`cli`）在 macOS（`debug` 与 `sanitize`）及 Windows（`debug`）均 100% 通过；11 项故障注入用例全部按预期报错且未修改任何原文件。

---

## 二、4 人全员轮流讲解分工与口播提纲（总计约 4–5 分钟）

> 本组不设单一主讲人，答辩时由 4 位成员按各自分工轮流讲解并现场配合演示。

### 成员 1（组长 · 核心算法与架构）：约 1.5 分钟
- **负责内容**：项目背景与目标、模块分层架构、核心数据结构选型（静态节点池 + 二叉最小堆）、确定性哈夫曼建树与 HUF1 双模式思路。
- **口播要点**：
  1. 介绍选题 20 目标：按字节做无损日志归档，同时对比 `freq` 和 `tree` 两种文件头。
  2. 展示模块依赖关系：`main` 只依赖 `codec`，下层 `freq`、`huffman`（依赖 `min_heap`）、`bitstream` 各自独立可测。
  3. 重点讲 3 个关键设计：① 满二叉树最多 511 节点，所以用定长数组节点池、零 `malloc`；② 最小堆只存下标，建树 $O(k \log k)$；③ `(weight, order_id)` 双关键字保证两端重建同一棵树。
  4. 说明 `freq` 头固定 `1037 B`、`tree` 头按前序位流存 `10k-1` 位，引出后面成员 2 的命令行实现与成员 3 的实验对比。

### 成员 2（工程与 CLI 负责人）：约 1 分钟
- **负责内容**：`src/main.c` 四条命令、跨平台 CMake/CTest、`cli` 端到端测试与现场演示操作。
- **口播要点**：
  1. `src/main.c` 仅 `#include "codec.h"`，纯 C11 编写，不含 POSIX 专用头文件，英文 ASCII 输出避免 Windows 控制台乱码。
  2. 介绍 4 条命令：`compress [-H freq|tree]`、`decompress`（自动识别模式）、`verify`（逐字节比对定位首个差异偏移）、`stats`（逐位打印 `0`/`1` 前缀码）。
  3. 介绍开发中修复的小缺陷：提交 `f0faade` 拆开了压缩率与速度为 `N/A` 的判断（避免小文件 `clock()` 为 `0` 时误把压缩率也打成 `N/A`），并补齐了 `decompress` 的 `header size` 输出。
  4. **同步执行现场演示脚本**（见下方第三节）。

### 成员 3（测试与基准实验负责人）：约 1 分钟
- **负责内容**：固定种子日志生成、16 组基准实验、`docs/charts/ratio.png` 与 `speed.png` 解读、11 项故障注入验证。
- **口播要点**：
  1. 介绍实验口径：种子 `2026`，访问/错误两类日志 × 4 档规模（1 KiB / 100 KiB / 1 MiB / 10 MiB）× 双模式共 16 组；每组预热 1 次、正式 5 次取中位数，每次解压都用 `verify` 逐字节校验。
  2. 结合**压缩率对比图**解读：`1 KiB` 时 `freq` 头部占比过高导致膨胀（约 `160%`），而 `tree` 仍能压到 `64%–68%`；规模到 `10 MiB` 时两者收敛至 `58.8%–62.3%`。
  3. 结合**速度对比图**解读：小文件耗时受进程启动开销影响大，10 MiB 下 Debug 模式压缩约 `11.5 MiB/s`、解压约 `9.8 MiB/s`；强调这是 Debug 未开优化的结果，Release 会更快。
  4. 补充故障注入结果：坏 Magic、非法模式、截断、重复叶子、拒绝覆盖已有文件、同文件保护等 11 项用例全部返回非零且未改动原文件。

### 成员 4（文档与验收负责人）：约 0.5–1 分钟
- **负责内容**：整体闭环验收、项目局限分析与后续改进方向、现场记录答辩问答（`docs/qa.md` / 报告表 B-1）。
- **口播要点**：
  1. 总结对照课程目标的完成情况：完成 5 个核心模块、双模式格式、CLI、6 组 CTest、16 组实测数据与 2 张对比图，macOS 与 Windows 均可按 README 复现。
  2. 客观说明当前局限：0 阶字节统计未利用上下文重复（如重复 URL/时间戳），HUF1 未内置校验和（靠外部 `verify` 核验），当前仅支持单文件归档。
  3. 提出改进方向：引入 LZ77 预处理形成 DEFLATE 思路、增加 CRC32 校验字段、支持目录打包与多文件索引。
  4. 收尾邀请老师提问，并同步在答辩记录表中记录问题原文与要点。

---

## 三、现场演示可复制命令脚本（约 2 分钟）

### 方式 A：macOS / Linux 终端

```sh
# 1. 核验提交版本并运行 6 组自动化测试
git log -1 --oneline
cmake --workflow --preset debug

# 2. 准备固定小样例并查看哈夫曼码表（高频短码、低频长码）
mkdir -p Temp/demo && printf 'AABC' > Temp/demo/sample.txt
./Temp/build/debug/hufflog stats Temp/demo/sample.txt

# 3. 双模式压缩（对比归档大小：freq 为 1038 B，tree 为 18 B）
./Temp/build/debug/hufflog compress -H freq Temp/demo/sample.txt Temp/demo/sample_freq.huf
./Temp/build/debug/hufflog compress -H tree Temp/demo/sample.txt Temp/demo/sample_tree.huf

# 4. 解压并逐字节校验（证明无损）
./Temp/build/debug/hufflog decompress Temp/demo/sample_tree.huf Temp/demo/restored.txt
./Temp/build/debug/hufflog verify Temp/demo/sample.txt Temp/demo/restored.txt

# 5. 异常演示：篡改魔数后解压应报错并返回非零退出码
printf 'BAD!0123456789' > Temp/demo/bad.huf
./Temp/build/debug/hufflog decompress Temp/demo/bad.huf Temp/demo/bad_out.txt; echo "exit=$?"

# 6. 演示结束后清理临时文件
rm -rf Temp/demo
```

### 方式 B：Windows PowerShell（若在成员 2 / 成员 3 的 Windows 机演示）

```powershell
# 假设 Ninja / GCC 单配置生成器，exe 位于 .\Temp\build\debug\hufflog.exe
# （若为 Visual Studio 多配置生成器，请替换为 .\Temp\build\debug\Debug\hufflog.exe）
git log -1 --oneline
cmake --workflow --preset debug

New-Item -ItemType Directory -Force Temp\demo | Out-Null
[IO.File]::WriteAllBytes("$PWD\Temp\demo\sample.txt", [Text.Encoding]::ASCII.GetBytes("AABC"))
.\Temp\build\debug\hufflog.exe stats Temp\demo\sample.txt
.\Temp\build\debug\hufflog.exe compress -H freq Temp\demo\sample.txt Temp\demo\sample_freq.huf
.\Temp\build\debug\hufflog.exe compress -H tree Temp\demo\sample.txt Temp\demo\sample_tree.huf
.\Temp\build\debug\hufflog.exe decompress Temp\demo\sample_tree.huf Temp\demo\restored.txt
.\Temp\build\debug\hufflog.exe verify Temp\demo\sample.txt Temp\demo\restored.txt

[IO.File]::WriteAllBytes("$PWD\Temp\demo\bad.huf", [Text.Encoding]::ASCII.GetBytes("BAD!0123456789"))
.\Temp\build\debug\hufflog.exe decompress Temp\demo\bad.huf Temp\demo\bad_out.txt
echo "exit=$LASTEXITCODE"

Remove-Item -Recurse -Force Temp\demo
```

---

## 四、答辩前 10 分钟检查清单

- [ ] 确认本地 `git log -1 --oneline` 与提交报告中标注的版本号一致（当前 `b9456ef`）。
- [ ] 提前跑通一遍 `cmake --workflow --preset debug`，确保演示现场不用等首次编译。
- [ ] 打开 `docs/charts/ratio.png`、`docs/charts/speed.png` 与 `docs/data/results.csv` 备用。
- [ ] 4 位成员各自通读 [qa.md](qa.md)，保持统一答法与口径。
