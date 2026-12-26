# Win32 拖拽和缩放结束后的重绘

[English](../resize_exit.md) · **简体中文**

[R1 改动](r1_rendering.md)在 Win32 移动和缩放循环中开启 Direct2D 即时呈现。
原先的退出处理会让所有子窗口失效并处理新增的脏区。在交互期间绘制过的子控件
还会重建绘制目标。

现在，[退出处理](../../../source/main_windows/src/win32_d2d1/main_windows_messages.cpp)
只清除交互标志，保留已存在的脏区。
[绘制路径](../../../source/control/src/win32_d2d1/control_paint.cpp)在下一次绘制时发现
呈现模式变化，重建目标后补画整个客户区，后续再按脏区裁剪。

## 功能验证

[缩放退出测试](../../../source/main_windows/test/resize_exit.cpp)使用
`SetWindowPos` 实际改变 Win32 窗口的宽度，检查拉伸布局后的子窗口尺寸，并在
发送退出通知前建立一个小脏区。原处理会把脏区扩为整个客户区。修订版保留原脏区，
其他控件保持干净。下一次绘制会在普通模式下补画整个客户区，之后的局部绘制
继续复用目标。测试还会切换主题，并在交互绘制回调内发送 DPI 通知，检查资源释放
推迟到绘制完成，以及退出后复画能否完成。在独立桌面上，GCC Release 和
MSVC Debug 的相关测试均连续通过五次。GCC 组包含七项测试，其中有 ScrollView
和首帧检查。MSVC 组包含五项。

## 提交耗时

在 Windows 11 build 26300 的独立桌面上用 GCC 16.2.0、Ninja 和 Release C++11
测试。两份构建使用相同的测试源码、构建目标和选项。基准使用 `479bb1c`
的退出处理，对比中的生产源码只修改这一处。

`--measure` 负载创建八条 380 × 30 的原生进度条。每轮先在交互模式下绘制
其中四条，再发送 `WM_EXITSIZEMOVE`，统计新增的脏区并处理待绘制区域。
之后让这四条进度条再次失效，触发普通模式下的下一次绘制。计时直接发送进入
和退出通知，上面的功能测试还实际改变原生窗口大小。

每次预热四轮，记录 24 轮。表中计数为单次运行的总量。耗时列取三次运行对应
分位数的中位数，计时范围从发送退出通知到处理完待绘制区域。

| 退出处理 | 子窗口脏区 | 退出时目标重建 | 下次绘制时重建 | 提交 p50（ms） | 提交 p95（ms） |
| --- | ---: | ---: | ---: | ---: | ---: |
| 立即令全部子窗口失效 | 192 | 96 | 0 | 1.702 | 2.230 |
| 延后切换呈现模式 | 0 | 0 | 96 | 0.045 | 0.056 |

这四个控件下次绘制时仍会重建目标。控件一直没有脏区时，可以保留现有目标。
本次只测量独立桌面上的 Win32 和 Direct2D 提交过程，未测量实体输入、屏幕像素、
桌面合成延迟或显示帧率。

## 复验

从仓库根目录构建，在测试桌面运行用例和计时程序。

```powershell
cmake --preset release
cmake --build --preset release --target vf_main_windows_resize_exit_test
ctest --preset release -R '^main_windows\.resize_exit$' --output-on-failure
1..3 | ForEach-Object {
    & .\build\release\source\main_windows\vf_main_windows_resize_exit_test.exe --measure
}
```

对比两版退出处理时，保持测试源码和 CMake 目标一致。计时结果单独记录，
不作为测试通过条件。
