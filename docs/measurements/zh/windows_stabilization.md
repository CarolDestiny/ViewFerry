# Windows 窗口关闭与输入修复复验

**简体中文** · [English](../windows_stabilization.md)

[首轮审查](windows_release_review.md)的 12 项独立用例曾有 5 项失败。使用迁移后的 [f66f870](https://github.com/CarolDestiny/ViewFerry/commit/f66f870fd5654a2875615ec9927369b99291fa0f) 安装包复验，Debug 和 Release 均通过 12/12。新建任务表单的 Mirror 菜单展开时关闭下载管理器，表单和进程都能正常退出。当前尚未指定版本号或发布标签。

## 修复内容和可观察行为

| 问题 | 修复 | 回归检查 |
| --- | --- | --- |
| S1 · 同步请求丢失 | 每个窗口线程通过一个仅消息窗口处理请求。消息只负责唤醒，调用方的指针留在内部队列。顶级窗口销毁后队列仍可用。调度器先取出一条命令再执行用户代码，消息循环退出时取消未完成的排队请求。 | [菜单、移动、拉伸与离开作用域](../../../source/main_windows/test/modal_loop.cpp)、[本地消息循环中断](../../../source/main_windows/test/user_close.cpp) |
| S2 · 关窗通知过早 | 子控件回调结束并解除挂载后，Windows 在父窗口的 `WM_NCDESTROY` 阶段唤醒 `wait_closed()`。`CLOSING` 可能更早出现。等其他调用方和等待者都返回后，再串行释放运行时。 | [三个等待线程和四个并发标题查询](../../../source/main_windows/test/close_order.cpp)、[生命周期约定](../../../source/main_windows/docs/zh/README.md#wait_closed) |
| S3 · 公开接口 | 模型和观察模块的 8 个头文件改用两级声明。补充 [Control](../../../source/control/docs/zh/README.md)、[Dialog](../../../source/dialog/docs/zh/README.md) 和[状态查询](../../../source/main_windows/docs/zh/README.md#state)的生命周期与错误说明。 | GCC 分别按 C++11 和 C++17 单独编译全部 39 个公共头文件。 |
| 嵌套滚动 | 在同一窗口内优先把垂直滚轮消息交给指针下的控件，到边界后沿父控件链向上传递一次。键盘焦点保持不变。 | [不同接收方的半格累积与嵌套边界](../../../source/scroll_view/test/responsive.cpp) |
| 源码接入 | Windows 宿主开启动态库时，ViewFerry 继续构建静态库。宿主保留自己的设置。 | [宿主配置](../../../toolchain/embedded_consumer/CMakeLists.txt)及 MSVC 开关两种取值的构建 |

菜单展开时，`set_title()` 在菜单仍可见时完成。控件回调尚未退出时，显式的 `close()` 和 `destruct()` 返回 `INVALID_STATE` 并收起菜单，所属应用可在回调退出后重试。若窗口对象在菜单展开时离开作用域，C++ 析构函数会等清理完成。

在 844 × 600 的展示厅里，让输入框保持焦点。向它投递指针位置在预览区的滚轮消息，修复前外页移动 48 个单位。修复后，预览区移动 48 个单位，外页保持原位。再直接向预览区投递一格，内层滚到 55 个单位的上限。

## 2026-12-24 验证结果

Windows 11 26300，x64，MSVC 19.51 和 GCC 16.2。本机测试使用隔离桌面，直接向目标窗口投递消息，没有注入系统鼠标或键盘输入。

| 检查 | Debug 和 Release 每种配置的结果 |
| --- | --- |
| MSVC 安装包迁移 | 39 个头文件、27 个库、10 个程序。2 个独立接入程序、6 次安装版运行和 6 项重建示例测试均通过。 |
| 独立安装版审查 | 由 7/12 提升到 12/12，原始审查包保持不变。 |
| [Windows CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070117) | 全量 106/106，2 个独立接入程序和 6 个重建示例测试通过。 |
| [Linux CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070100) 与[绘制 CI](https://github.com/CarolDestiny/ViewFerry/actions/runs/51524070342) | X11 通过 51/51，无原生后端通过 44/44。Windows、Linux 和 macOS 的绘制检查均通过。 |
| 重点回归 | 9 项 GCC 测试各连续通过 5 次。ComboBox 测试现在会等原生菜单高亮到目标行再确认选择。 |
| 本地 GCC 全量 | 98/106。与基准相同的 7 项像素检查在隔离桌面失败，36 个窗口的生命周期测试超过 CTest 的 10 秒上限。单独用 MSVC 运行该程序通过，Debug 用时 42.8 秒，Release 用时 48.7 秒。 |

按[协作指南](../../zh/CONTRIBUTING.md)构建 Windows 测试，在测试桌面执行以下命令即可复验。弹出菜单测试会显示真实窗口，要求管理器在 30 秒内退出。

```powershell
ctest --preset release -R 'main_windows\.(modal_|close_order|user_close)|combo_box\.interaction|scroll_view\.responsive|settings_download_popup_close|embedded_host_shared' --output-on-failure
```

## 发布前剩余工作

下一个 SDK 验收项是让独立实现的模型仅依赖安装包公共头文件，就能注册和取消订阅。还要处理公开的 ContextMenu、原生自绘扩展、版本策略、历史记录长期保留测量和实机显示检查。当前测试没有验证帧率、物理鼠标捕获或跨屏 DPI。
