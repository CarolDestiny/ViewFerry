# Windows 实机显示检查

[English](../README.md) · **简体中文**

工具会打开真实的 ViewFerry 窗口，使用 Windows 默认绘制路径的滑块和进度条。后台线程每 16 毫秒更新一次进度。关闭窗口后保存测量报告。

## 运行检查

Windows SDK 安装目录中提供 `bin/view_ferry_display_check.exe`。终端会显示报告路径，默认在 Windows 临时目录写入带日期的报告文件。可用 `--report` 指定其他路径。

~~~powershell
& '.\bin\view_ferry_display_check.exe' --report "$PWD\显示检查.txt"
~~~

从源码构建时，选择 `view_ferry_display_check` 目标。从该构建安装 Windows 包时会同时安装可执行程序和本指南。报告先写入目标目录的临时文件，完整写入并刷新后才替换已有报告。

~~~powershell
cmake -S . -B build/display -DBUILD_TESTING=ON
cmake --build build/display --config Release --target view_ferry_display_check
~~~

## 使用已安装的 SDK 构建

也可以将工具目录单独配置为 CMake 工程，使用带滑块编辑回调的 Windows SDK。该方式只使用 SDK 公开头文件和 Win32 API。

~~~powershell
$sdk = 'D:/SDK/ViewFerry'
cmake -S "$sdk/share/ViewFerry/toolchain/display_check" -B build/display-sdk "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build build/display-sdk --config Release
~~~

仓库构建通过独立适配文件精确记录进度条的原生绘制回调。SDK 构建会读取当前进度值，并测量有无效区域时 `WM_PAINT` 的处理时间。报告会注明采用的测量边界。两种构建均使用原生滑块和进度条，并统计应用绘制完成的时刻。

## 采集实机结果

1. 让进度条在窗口静止时走动三秒。
2. 按住滑块，沿竖直方向把鼠标拖出滑块范围。在范围外左右移动并释放。观察滑块是否继续跟随水平移动，以及释放后是否停止跟随。
3. 保持进度条可见，连续拖动窗口边框至少三秒。观察进度是否继续推进。如果拖动触发了系统窗口贴靠，可以换一侧边框复测。
4. 抓住标题栏，把窗口移到 Windows 缩放比例不同的另一块屏幕。检查滑块和进度条的显示，并在新屏幕上重复滑块拖动。只有一块屏幕，或者两块屏幕使用相同缩放比例时，报告会把跨屏 DPI 标为未覆盖。
5. 关闭窗口，保留报告。有可见异常时一起记录现象、复现步骤和相关硬件或驱动信息。

## 读报告

鼠标部分记录按下后是否建立捕获、越界时收到的移动消息与滑块值变化，以及在控件范围外释放后捕获是否结束。拖拽部分记录客户区新旧尺寸、手势持续时间、成功提交的进度更新和完成绘制的不同进度值。实机调整大小需要一次持续至少一秒且改变客户区尺寸的边框拖动。DPI 部分记录报告的 DPI、显示器标识和系统建议的外框尺寸。

时间表按阶段记录间隔样本数、按最近秩计算的 p50 和 p95，以及最长间隔。原生绘制开始取自进度条的原生绘制回调。应用绘制完成取自该次原生绘制及 Direct2D 提交之后 `WM_PAINT` 处理返回的时刻。进度值未变化的重复绘制与实际画出新进度的节奏分开统计。报告明确标记桌面合成器呈现和显示器扫描输出未测量。工具保留最早的 18,000 次绘制完成，并报告超出容量的记录数量。

## 自动检查

CTest 的 `toolchain.display_check` 用例在隔离桌面运行。它用定向消息检查捕获、调整真实窗口大小及报告生成。如果桌面有第二块显示器，用例还会用代码移动测试窗口，并在缩放不同时记录 Windows 发来的 DPI 通知。报告把实体输入、实体调整大小和跨屏后的实屏显示效果标为未覆盖。从源码直接运行 `--smoke` 时，使用 `toolchain/isolated_ctest` 下的隔离桌面启动器。
