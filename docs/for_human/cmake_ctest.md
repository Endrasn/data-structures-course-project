# 用 CMake 和 CTest 构建与测试 hufflog

第一次在 Windows 上运行，请从第 1 节开始。已经装好工具并进入核心分支根目录的同学，直接执行 `cmake --workflow --preset debug`。预期看到 **5 项测试通过，0 项失败**。

CMake 读取 `CMakeLists.txt`，生成构建工程并调用编译工具。CTest 运行项目登记的测试。`CMakePresets.json` 把配置、编译和测试串成工作流。当前版本生成静态库 `huffcore` 和测试程序，暂时没有可直接压缩日志的 `hufflog.exe`。

## 1. Windows 首次安装

### 第一步　安装编译器和 Windows SDK

1. 已安装 Visual Studio 的同学，从开始菜单打开 **Visual Studio Installer**，找到已安装的版本，选择“修改”。
2. 只用 VS Code 的同学，可以从 [Visual Studio 下载页](https://visualstudio.microsoft.com/downloads/) 的工具区下载 **Build Tools for Visual Studio**，运行安装器。无需安装完整的 Visual Studio IDE。
3. 在“工作负载”中勾选 **使用 C++ 的桌面开发**（Desktop development with C++）。在右侧确认选中了 **MSVC 编译工具** 和一个 **Windows SDK**。这个工作负载也提供编译 C11 所需的工具。
4. 点击“安装”或“修改”，等安装完成。可对照 [微软的 MSVC 安装说明](https://code.visualstudio.com/docs/cpp/config-msvc)。

### 第二步　安装 CMake 和 CTest

从 [CMake 官方下载页](https://cmake.org/download/) 选择稳定版。常见 Intel 或 AMD 电脑选 **Windows x64 Installer**（`.msi`），Windows on ARM 电脑选 **Windows ARM64 Installer**。官方安装包包含 CTest。

- 项目使用版本 6 的[工作流预设](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html)，要求 CMake **3.25 或更高**。
- 如果使用 [Visual Studio 2026 生成器](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)，请安装 **4.2 或更高**。已安装满足条件的版本即可跳过重复安装。
- 安装时如果出现 PATH 选项，选择为当前用户添加 CMake。安装完成后重开终端和 VS Code，确保新进程读到更新的 PATH。

### 第三步　检查工具

从开始菜单打开对应版本的 **Developer Command Prompt for VS**。常见 x64 电脑也可打开 **x64 Native Tools Command Prompt for VS**。下面的命令在这个窗口执行。

```bat
where.exe cmake
where.exe ctest
cmake --version
ctest --version
cl
```

前两条显示程序位置，接下来两条显示版本，最后一条应显示 Microsoft C/C++ 编译器版本和用法。若安装了多个版本，优先检查列表第一项。需要通过 Git 获取代码时，运行 `git --version`，缺少 Git 可安装 [Git for Windows](https://git-scm.com/download/win)。

## 2. 找到可运行的项目目录

公共文档会同步到各分支。**当前构建文件和完整核心代码在 `feature/huffman-core` 分支。** 只看到 README 和 docs 的同学，请先取得核心代码。

还没有仓库时，在希望放置项目的父目录执行以下命令。已有仓库且不想切换自己工作分支的同学，也可以在另一个目录执行这两行，单独保留一份供验证的副本。

```sh
git clone --branch feature/huffman-core --single-branch https://github.com/Endrasn/data-structures-course-project.git hufflog-check
cd hufflog-check
```

已有核心分支副本时，在它的根目录打开终端。Windows 开发者命令提示符可以用 `cd /d "D:\Projects\hufflog-check"` 切换盘符和目录，路径换成自己的。先确认目录中有 `CMakeLists.txt`、`CMakePresets.json`、`include/`、`src/` 和 `tests/`。

```sh
git branch --show-current
git rev-parse --short HEAD
cmake --workflow --list-presets
```

记录分支和提交号，确认工作流列表里有 `debug`。日常开发仍在自己负责的分支上提交，验证无需合并代码。

## 3. 编译并运行测试

在上述根目录执行以下命令。Windows、macOS 和 Linux 的日常命令相同。

```sh
cmake --workflow --preset debug
```

第一次运行会在 `Temp/build/debug/` 创建工程并编译。修改源码后再次运行同一条命令即可。CTest 最后列出通过数与失败数。

| 测试名 | 检查内容 |
| --- | --- |
| `freq` | 二进制文件频度统计、分块边界和错误处理 |
| `min_heap` | 出堆顺序、同频排序与容量 |
| `huffman` | 建树、码表与非法树检测 |
| `bitstream` | 跨字节读写、位序与对齐 |
| `codec` | 两种归档、损坏样本和独立进程解压 |

独立解压包含在 `codec` 内。想确认第二个进程确实执行了，可以运行 `ctest --preset debug -R "^codec$" -V`，在输出中查找 `codec independent decode: PASS`。

### 只执行某一步

工作流出现错误时，按顺序逐条执行，定位首次失败的步骤。

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug --output-on-failure
```

第一条检查编译器并生成工程，第二条编译，第三条运行已编译的程序。**只运行 CTest 不会重新编译改动。** 如果只想看测试名单，可执行 `ctest --preset debug -N`。更多选项见 [CTest 手册](https://cmake.org/cmake/help/latest/manual/ctest.1.html)。

### 额外检查

| 命令 | 适用场景 |
| --- | --- |
| `cmake --workflow --preset large` | Release 构建，五项常规测试加一项 4 GiB 边界测试。先确认至少有 4 GiB 加 1 字节可用空间，并为编译留出余量。Windows 上可能实际占用全部文件空间。 |
| `cmake --workflow --preset sanitize` | 仅用于支持 ASan 和 UBSan 的 macOS/Linux 工具链。本项目在 Windows 上关闭了此预设。 |

构建文件保留在各自的 `Temp/build/<预设名>/` 下。测试运行时创建独立目录，结束后清理样本。不要把构建目录、测试程序或大文件加入版本控制。

## 4. 使用 VS Code 或 macOS 终端

**Windows + VS Code**　安装微软的 **C/C++** 和 **CMake Tools** 扩展。扩展提供编辑和构建界面，编译器和命令行工具仍需按第 1 节检查。建议先关闭已有 VS Code 窗口，再在开发者命令提示符中进入项目根目录，运行 `code .`。打开集成终端，执行第 3 节的工作流。也可以通过命令面板选择 `CMake: Select Configure Preset`，选 `debug`。仓库已有配置，无需重新生成项目模板。参见 [VS Code 的 CMake 指南](https://code.visualstudio.com/docs/cpp/cmake-quickstart)。

**macOS**　先执行 `cc --version` 和 `cmake --version`。缺少编译工具时运行 `xcode-select --install`。已安装 Homebrew 的同学可用 `brew install cmake` 安装 CMake 和 CTest。进入核心分支根目录后，执行第 3 节命令。

## 5. 常见问题

| 现象 | 排查方法 |
| --- | --- |
| 找不到 cmake 或 ctest | 重开终端，用 `where.exe cmake` 和 `where.exe ctest` 检查。若安装目录未加入 PATH，在用户环境变量 Path 中添加实际的 CMake bin 目录，常见路径为 `C:\Program Files\CMake\bin`。 |
| 找不到 C 编译器或 Windows SDK | 检查 Visual Studio Installer 中的 MSVC 与 SDK，重新打开开发者命令提示符并运行 `cl`。 |
| 找不到预设或 CMakeLists.txt | 检查工作目录和分支，再确认 CMake 版本。不要在 `docs/`、`src/` 或构建目录运行预设。 |
| 更换编译器或移动目录后提示缓存不匹配 | 在项目根目录执行 `cmake --fresh --preset debug` 重新配置，再执行完整工作流。该操作会重建此预设的配置缓存。 |
| 没有测试或找不到测试程序 | 先执行完整的 debug 工作流，再执行 `ctest --preset debug -N` 确认列出五项。 |
| 有测试失败 | 记录系统、分支、提交号、CMake 和编译器版本、失败命令与第一条错误。可附 `Temp/build/debug/Testing/Temporary/LastTest.log` 中相关片段，分享前删去个人路径。 |

以上工作流已在 macOS 验证。Windows 安装和运行步骤供组员复现，Windows 实机结果待记录。
