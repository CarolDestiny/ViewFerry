# ViewFerry 开发规范

[English](../CONTRIBUTING.md) · **简体中文**

[项目首页](README.md) · [高概念](vision.md) · [设计稿](design.md) · [阶段计划](plan.md) · [工作状态](work_state.md)

本页说明目录、构建和协作流程。文件夹名使用小写字母，多个单词用下划线分隔，例如 `main_windows`。

编写 C++ 前请阅读[代码规范](coding_standards.md)。资源用 RAII 管理，跨线程操作需要明确的完成与关闭语义。排版沿用 Google 风格，缩进统一为四个空格。公开头文件按两级声明组织。

## 目录与职责

```text
ViewFerry/
├── CMakeLists.txt
├── CMakePresets.json
├── docs/                            项目介绍、设计、计划和开发规范
│   └── zh/                          简体中文文档与中文首页
├── toolchain/                       工具链与系统依赖检查
├── source/
│   ├── CMakeLists.txt               注册模块
│   ├── control/
│   │   ├── CMakeLists.txt
│   │   ├── include/view_ferry/control.hpp
│   │   ├── src/
│   │   ├── test/
│   │   └── docs/
│   ├── error/
│   │   ├── CMakeLists.txt
│   │   ├── include/view_ferry/error.hpp
│   │   ├── src/
│   │   ├── test/
│   │   └── docs/
│   └── main_windows/
│       ├── CMakeLists.txt
│       ├── include/view_ferry/main_windows.hpp
│       ├── src/win32_d2d1/
│       ├── test/
│       └── docs/
└── build/                           本地生成的构建产物
```

每个模块在自己的目录维护 `CMakeLists.txt` 和以下四个目录。

| 目录 | 放什么 | 以 main_windows 为例 |
|---|---|---|
| `include/` | 公开头文件，使用统一的 `view_ferry/` 包含路径 | [顶级窗口接口](../../source/main_windows/include/view_ferry/main_windows.hpp) |
| `src/` | 源文件、内部头文件和平台实现 | Win32 的窗口过程和消息循环放在 `src/win32_d2d1/` |
| `test/` | 模块的单元测试和编译检查 | [单独包含公开头文件](../../source/main_windows/test/public_header.cpp) |
| `docs/` | 给使用者看的模块说明、接口行为和使用示例 | [顶级窗口使用说明](../../source/main_windows/docs/zh/README.md) |

跨模块代码通过公开头文件使用其他模块。平台之间只保证顶层接口约定的行为一致。底层消息、句柄和绘图资源可以按平台分别设计。窗口系统和绘图后端分开考虑，Win32 的消息处理可以供多种绘图后端复用。

项目根目录的 `docs/` 记录全局内容。解释如何使用某个控件时写进该模块的 `docs/`。解释整个库的线程模型或多个模块如何协作时写进根目录的 `docs/`。

## 文档与语言

英文是默认版本。项目首页放在 `README.md`，简体中文首页放在 `docs/zh/README.md`。其他文档按相同文件名配对，英文版放在项目或模块的 `docs/` 下，中文版放在对应的 `docs/zh/` 下。

每页标题下方提供中英文切换链接。正文中的文档链接优先指向同语言版本。修改公开接口、示例、命令或阶段进度时，同步更新两个版本。代码、构建脚本和文档示例中的注释统一用英文。

### 模块 API 文档

共享结果类型参考 [ErrorCode](../../source/error/docs/zh/README.md)，已有完整定义的类型参考 [Control](../../source/control/docs/zh/README.md)，只有前置声明的类型参考 [MainWindows](../../source/main_windows/docs/zh/README.md)。中英文页面采用相同的阅读顺序。

| 部分 | 内容 |
| --- | --- |
| 概览 | 用类型名或模块名作标题，简述当前能力。列出命名空间，并链接公开头文件和 CMake 目标。 |
| 接口索引 | 按功能分类，每行给出能跳到详情的接口名和一句话说明。 |
| 调用约定 | 集中说明共用的所有权、有效期、调用线程、阻塞和关闭语义。 |
| 接口详情 | 展示公开头文件里的声明，保留 `noexcept`。按需说明参数、有效范围、成功结果、副作用、错误码和取消行为。有输出参数时，写明失败后是否修改它。 |
| 使用示例 | 给出可编译的最小 C++ 示例，说明调用方能观察到什么。 |

尚在规划的行为链接到设计稿，索引只列已经声明的接口。省略空参数表、不适用的章节和重复的页内回跳链接。

## 增加模块

1. 在 `source/` 下创建模块目录和四个子目录，把目录名加入 [source/CMakeLists.txt](../../source/CMakeLists.txt) 中的 `view_ferry_modules`。该列表负责注册子目录，并将 `view_ferry_<module>` 安装为 `ViewFerry::<module>`。
2. 在模块自己的 `CMakeLists.txt` 中直接定义目标、文件、依赖、平台选择和测试。各模块可以独立选择目标类型和构建方式，不引入统一的项目级 `.cmake` 模板。
3. 只向调用方导出本模块的 `include/` 和确实需要的依赖。实现使用的 `src/` 搜索路径、额外编译选项和内部依赖保持私有。
4. 在 `test/` 里验证公开接口，在 `docs/` 里说明用法和限制。模块测试随独立构建的 `BUILD_TESTING` 开关启用。项目根目录的 [toolchain/](../../toolchain/) 负责跨模块的编译环境检查。

## 在 CLion 中启动窗口示例

重新加载 CMake 项目后，在顶部运行配置下拉框中选择 `view_ferry_main_windows_demo`，点击绿色运行按钮即可启动窗口。

项目使用 [CMakePresets.json](../../CMakePresets.json) 中的 `debug` preset。若 CLion 尚未显示该 preset，在 `Settings | Build, Execution, Deployment | CMake` 中重新加载或添加 `debug` 配置，构建目录使用 `build/debug`。

关闭示例窗口后，程序会通过 `MainWindows::destruct()` 停止 UI 消息循环并退出。如果直接停止程序，CLion 也会终止示例进程。

## 在 Windows 上开始

准备 Git、CMake 3.21 或更高版本、Ninja 和一套带有 Win32、Direct2D 开发文件的 C++ 工具链。当前环境测试的内部目标用到 C++20 的 `std::jthread`。使用 MSVC 时，从 Visual Studio 的开发者终端运行。

在仓库根目录执行以下命令。

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

三条命令分别完成配置、构建、运行检查。将三处 `debug` 一起换成 `release` 就能验证发布配置。生成目录为 `build/debug` 和 `build/release`，其中包含 `compile_commands.json`。

构建时分别编译各模块的公开头文件检查，验证控件可派生、窗口类型已声明。随后 CTest 应报告工具链测试和 `main_windows.lifecycle` 运行时测试。`view_ferry_main_windows_demo` 目标可用于启动交互式窗口。

### Linux 和 WSL

在 Linux 或 WSL 终端内使用 `linux-debug` 和 `linux-release` 构建可移植模块，
通过 `main_windows.unsupported` 检查未选择原生后端时的返回值。

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

使用 `x11-debug` 或 `x11-release` 在独立目录构建桌面后端。输入测试用私有显示运行。
参见 [X11 说明](../../source/main_windows/docs/zh/linux_x11.md)。安装后可以
[打包和校验 SDK](../../toolchain/package_sdk/zh/README.md)。

### 验证安装包

按 [Windows 快速入门](quick_start.md) 安装到 `$sdk`。在仓库根目录用相同工具链和配置构建[独立消费者](../../toolchain/installed_consumer/)。

```powershell
cmake -S toolchain/installed_consumer -B build/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk" -DVIEW_FERRY_CONSUMER_CHECK_HEADERS=ON
cmake --build build/consumer
ctest --test-dir build/consumer --no-tests=error --output-on-failure
```

窗口接入程序链接 `ViewFerry::main_windows` 和 `ViewFerry::button`。Windows 下会挂载按钮到隐藏窗口、更新文字并释放窗口。[自定义模型程序](../../toolchain/installed_consumer/custom_model.cpp)链接 `ViewFerry::binding` 和 `ViewFerry::list_view`，检查有序通知、回调内取消和可编辑列表行。启用头文件检查后，会在两种语言模式下分别单独编译安装的每个头文件。[Windows 安装包检查](../../.github/workflows/package.yml)还会移动安装目录，并重新编译安装的示例。

### 以子目录接入源码

假设把仓库检出到宿主项目的 `vendor/ViewFerry`，已有可执行目标 `app`。在宿主的 CMake 中按需链接模块。

```cmake
add_subdirectory(vendor/ViewFerry)
target_link_libraries(app PRIVATE ViewFerry::control ViewFerry::main_windows)
```

```cpp
#include <view_ferry/control.hpp>
#include <view_ferry/main_windows.hpp>
```

嵌入构建不引入示例、模块测试或工具链检查，默认也不会添加安装规则。如果宿主需要一起分发 ViewFerry，在引入子目录前设置 `VIEW_FERRY_INSTALL=ON`。

在 Windows 上，宿主的 `BUILD_SHARED_LIBS` 开启或关闭时，ViewFerry 都构建为静态库。宿主自己的目标继续按其设置构建。

### 切换工具链

预设不写死编译器或本机路径。同一个构建目录只用一套工具链。要额外测试 Clang，在能找到 LLVM-MinGW 的终端执行以下命令。

```powershell
cmake --preset debug -B build/clang-debug -DCMAKE_CXX_COMPILER=clang++
cmake --build build/clang-debug
ctest --test-dir build/clang-debug --output-on-failure --no-tests=error
```

其他工具链同理，分别替换目录和编译器为 `build/gcc-debug` 与 `g++`，或 `build/msvc-debug` 与 `cl`。在新终端中也要保证所用工具链的运行库可用。个人路径可写入本地 `CMakeUserPresets.json`。

## 谁决定 C++ 标准

**兼容目标**　让使用 C++11、C++17 的现有应用保留各自的语言模式。首版公开头文件以 C++11 可编译为目标。库内部可以单独使用较新标准，具体下限等实际代码需要时再定。

- 编译标准、依赖和选项按目标设置。只在实现中用到的较新特性标成 `PRIVATE`。避免在根目录替宿主设置全局标准或修改全局编译参数。参见 [CMake 的编译特性说明](https://cmake.org/cmake/help/latest/manual/cmake-compile-features.7.html)。
- 公开头文件中的模板、内联实现、包含的头和函数签名都会由调用者编译。C++20 专用类型若出现在这些位置，私有编译选项也无法保护 C++11 调用者。
- 目前 [toolchain](../../toolchain/) 用独立静态库模拟上述关系。GCC 和 LLVM-MinGW 使用 C++11、C++17 两个调用方。[MSVC 没有严格的 C++11 模式](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version?view=msvc-170)，因此测试 C++14、C++17。测试检查实际编译模式，防止依赖悄悄提高调用方标准。
- 修改公开接口时复测最低语言模式。更改依赖后同时运行源码树测试和独立消费者测试。

这些检查覆盖的是同一套工具链内的混合标准构建。使用老语言模式、使用老版本编译器、混用不同编译器的二进制文件是三个独立问题。[标准库的 ABI 配置](https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_dual_abi.html)也会影响链接。当前未承诺跨工具链二进制兼容。

## 协作流程

[工作状态](work_state.md) 是持续开发的恢复点。保持英文和中文版本同步。每个聚焦工作单元都要在压缩会话前记录唯一的下一项工作、起始分支和提交、运行过的检查以及已知限制。

1. **动手前**　选取阶段计划中一个可观察的行为，写清怎样复现或验收。新想法先在设计稿中说明，区分已定方向和可选方案。
2. **修改时**　一次改动围绕一个行为。涉及线程、所有权、关闭流程或兼容性时，说明调用者能观察到的变化和失败路径。不要混入无关的格式调整。
3. **提交前**　按[代码规范](coding_standards.md)检查格式、资源寿命和并发行为，从仓库根目录运行相关预设。公开接口变化要同步示例和兼容性检查。涉及性能时附环境、负载和测量结果。
4. **交给他人审阅**　说明改动目的、验证命令、结果和尚未覆盖的情况。涉及可见交互时附可复现步骤。通过实际验收后再标记阶段进度。
