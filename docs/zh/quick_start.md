# 安装 ViewFerry，创建第一个窗口

[English](../quick_start.md) · **简体中文**

准备 Windows、CMake 3.21 或更高版本、Ninja，以及带 Win32、Direct2D 和 DirectWrite 开发文件的编译器。不同编译器、架构、运行库和构建配置分别使用独立的安装目录。MSVC 用户请打开 x64 开发者 PowerShell。MinGW 用户请把对应工具链的 `bin` 目录放在 `PATH` 最前面，保证示例能找到配套的运行时 DLL。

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

四个测试分别在隐藏窗口中运行 Gallery、下载管理器、双进程只读示例和交互示例。默认安装的头文件位于 `include/view_ferry`，CMake 配置位于 `lib/cmake/ViewFerry`，示例源码位于 `share/ViewFerry/examples`。移动整个安装目录后，更新 `$sdk`，用新构建目录重新配置，避免沿用缓存的 `ViewFerry_DIR`。如果自定义了库目录，也可以直接将 `ViewFerry_DIR` 指向 `ViewFerryConfig.cmake` 所在目录。
