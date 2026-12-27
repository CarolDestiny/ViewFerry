# 安装 ViewFerry，创建第一个窗口

[English](../quick_start.md) · **简体中文**

## Linux X11

任务计数器与 Windows 按钮示例共用一份源码。在 Ubuntu 的仓库根目录执行以下命令。使用安装后的 SDK 构建应用时，pkg-config 会查找相同的开发库。
隔离测试使用 Xvfb。也可在 X 桌面上运行 `./build/x11/view_ferry_button_demo`，点击 **Mark task complete**。

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libxcb1-dev \
  libxcb-keysyms1-dev libcairo2-dev libpango1.0-dev fonts-dejavu-core xvfb xauth
cmake -S . -B build/x11 -G Ninja -DVIEW_FERRY_X11=ON \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/x11
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11 --output-on-failure --no-tests=error
```

```bash
sdk="$PWD/build/ViewFerry X11 SDK"
cmake --install build/x11 --prefix "$sdk"
cmake -S "$sdk/share/ViewFerry/examples" -B build/x11-apps -G Ninja \
  -DCMAKE_PREFIX_PATH="$sdk" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=11
cmake --build build/x11-apps
xvfb-run -a "$sdk/bin/view_ferry_button_demo" --smoke
xvfb-run -a -s "-screen 0 1280x960x24 -nolisten tcp -noreset" \
  ctest --test-dir build/x11-apps --output-on-failure --no-tests=error
```

在 X 桌面运行展示厅或模拟下载管理器。

```bash
"$sdk/bin/view_ferry_control_gallery_demo"
"$sdk/bin/view_ferry_settings_download_demo"
```

X11 与 Windows 共用 18 种内置控件。展示厅用 Cairo 绘制样例图表。下载管理器只运行模拟任务。
设置 `VIEW_FERRY_X11=OFF` 可构建无原生窗口的可移植库。

## Windows

准备 Windows、CMake 3.21 或更高版本、Ninja，以及带 Win32、Direct2D 和 DirectWrite 开发文件的编译器。不同编译器、架构、运行库和构建配置分别使用独立的安装目录。MSVC 用户请打开 x64 开发者 PowerShell。MinGW 用户请把对应工具链的 `bin` 目录放在 `PATH` 最前面，保证示例能找到配套的运行时 DLL。

如果安装路径很长且含有中文，Ninja 生成链接器响应文件时，MSVC 可能报告 `LNK1181`。
可以缩短路径并使用 ASCII 字符，或改用 Visual Studio 生成器，构建和安装时指定 `--config Release`。

## 从源码安装

在 ViewFerry 仓库根目录运行下面的命令。如果已经有安装包，把 `$sdk` 设为安装根目录的绝对路径，直接进入下一节。

```powershell
$sdk = Join-Path $PWD 'build\ViewFerry SDK'
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/sdk
cmake --install build/sdk --prefix "$sdk"
```

默认构建静态库和 Windows 示例。只需要库时，在配置命令中加上 `-DVIEW_FERRY_BUILD_EXAMPLES=OFF`。`BUILD_TESTING=OFF` 会跳过内部使用 C++20 的工具链检查。公共目标以 C++11 为基线，MSVC 可选的最低模式为 C++14。

运行 `& "$sdk\bin\view_ferry_control_gallery_demo.exe"` 查看控件，或运行 `& "$sdk\bin\view_ferry_settings_download_demo.exe"` 启动下载管理器。点击 **Try 3 samples** 可以体验排队和重试。任务只在内存中模拟。

运行 `& "$sdk\bin\view_ferry_read_only_demo.exe"` 打开主机和独立的只读查看进程。请把 `view_ferry_read_only_viewer.exe` 保留在主机程序旁边。暂停传输或调整主机窗口大小，右侧窗口会同步共享的控件。添加 `--smoke` 可以隐藏运行，验证缺失更新恢复并输出字节数。

运行 `& "$sdk\bin\view_ferry_interaction_demo.exe"` 打开主机、控制端与只读查看端。在两个可操作窗口各记录一次审批，再在主机点击 **Run Agent**，同一个回调会执行三次。添加 `--smoke` 可以验证丢失回执后的恢复流程。

## 接入独立应用

在当前目录新建 `hello` 文件夹，放入下面两个文件。工程无需引用 ViewFerry 源码路径。

**hello/CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.21)
project(HelloViewFerry LANGUAGES CXX)
find_package(ViewFerry CONFIG REQUIRED)
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE ViewFerry::main_windows ViewFerry::button)
```

当前 CMake 安装包使用开发版本号 `0.1.0`。如需固定 SDK 版本，可使用
`find_package(ViewFerry 0.1.0 EXACT CONFIG REQUIRED)`。安装包使用 CMake 的
`ExactVersion` 策略处理带版本号的查找。本开发版本不承诺 ABI 兼容性。

**hello/main.cpp**

```cpp
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

class HelloButton final : public view_ferry::Button {
protected:
    void on_click(const view_ferry::ButtonClickEvent&) noexcept override {
        (void)set_text("Hello from ViewFerry");
    }
};

int main() {
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    HelloButton button;
    view_ferry::MainWindows window;
    if (window.construct() != OK || window.set_size(320, 120) != OK ||
        button.set_text("Click me") != OK ||
        button.set_position({24, 24}) != OK ||
        button.set_size({240, 44}) != OK || window.attach(button) != OK ||
        window.show() != OK || window.wait_closed() != OK) {
        return 1;
    }
    return window.destruct() == OK ? 0 : 1;
}
```

在 `hello` 的上一级目录执行以下命令。

```powershell
cmake -S hello -B build/hello -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/hello
.\build\hello\hello.exe
```

点击按钮会改变文字，关闭窗口后程序退出。`wait_closed()` 阻塞调用线程，窗口在自己的 UI 线程处理输入。先声明按钮，再声明窗口，确保窗口释放时按钮仍然存在。

## 重新编译安装包中的示例

```powershell
cmake -S "$sdk\share\ViewFerry\examples" -B build/apps -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/apps
ctest --test-dir build/apps --no-tests=error --output-on-failure
```

Windows 默认的八项测试覆盖任务计数器、读取输入框、Gallery、下载管理器、双进程只读示例和交互示例。下载管理器额外检查了键盘新增任务与菜单展开时的关闭行为，运行时会显示真实窗口和菜单，建议在测试桌面上执行。默认安装的头文件位于 `include/view_ferry`，CMake 配置位于 `lib/cmake/ViewFerry`，示例源码位于 `share/ViewFerry/examples`。移动整个安装目录后，更新 `$sdk`，用新构建目录重新配置，避免沿用缓存的 `ViewFerry_DIR`。如果自定义了库目录，也可以直接将 `ViewFerry_DIR` 指向 `ViewFerryConfig.cmake` 所在目录。

## 可选的远程任务站

如果 SDK 的 `bin` 下有 `view_ferry_remote.exe` 或 `view_ferry_remote`，
请在解压目录运行以下命令。需要 Python 3.9 以上版本和 OpenSSL 3 命令行工具。
Linux 上使用 `python3`。演示会在本机回环地址启动主机、只读端和控制端，
并让 Agent 完成一次任务。关闭主机结束演示。启动器用临时目录分隔各端凭据。

```text
python share/ViewFerry/examples/remote/demo.py
```

构建时指定 `-DVIEW_FERRY_BUILD_REMOTE_DEMO=ON`，需要 OpenSSL 3 开发库。
普通 GUI 应用不链接 OpenSSL。Windows SDK 还提供 `bin/view_ferry_display_check.exe`，
记录鼠标捕获、绘制间隔和 DPI 切换。实机操作步骤见本指南旁的
`display_check/zh/README.md`。
