# Windows 独立桌面启动器

[English](../README.md) · **简体中文**

`isolated_ctest.exe` 创建一个独立于系统输入桌面的 Windows 桌面并在其中运行命令。
标准输入接到 `NUL`，标准输出和错误输出写入同一个日志文件。退出码沿用子命令的结果。
工具不切换桌面，也不操作鼠标或键盘。

## 构建与运行

在仓库根目录构建这个独立工具。使用 MSVC 开发者终端时选择 `cl`，使用 MinGW 时选择 `g++`。

```powershell
cmake -S toolchain/isolated_ctest -B build/isolated-ctest -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl
cmake --build build/isolated-ctest
ctest --test-dir build/isolated-ctest --output-on-failure
```

依次传入日志路径、可执行文件的绝对路径和参数。以下示例使用仓库中的 `release` CTest 预设。

```powershell
& .\build\isolated-ctest\isolated_ctest.exe build/isolated-ctest/ctest.log `
    (Get-Command ctest).Source --preset release --output-on-failure
Get-Content -LiteralPath build/isolated-ctest/ctest.log
```

运行命令前，启动器检查进程实际位于指定的独立桌面。启动或隔离检查失败时返回 125。
冒烟测试通过启动器运行 CTest，检查测试程序可以在独立桌面创建隐藏窗口，并核对失败子命令的退出码。

可通过 CTest 的 `TIMEOUT` 属性或 `--timeout` 选项限制测试用时。非活动桌面的显示和焦点行为可能不同。
请在具备交互条件的测试机器上检查像素、物理输入和 DPI。
