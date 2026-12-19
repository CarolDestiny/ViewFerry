# 视觉验收

[English](../visual_acceptance.md) · **简体中文**

[绘制接口](README.md) · [项目阶段计划](../../../../docs/zh/plan.md)

绘制契约把可移植场景行为与原生呈现分开。仓库包含 CPU 参考绘制器、Windows Direct2D
离屏绘制器，以及面向 HWND 控件的 Win32 Direct2D 呈现器。

## 场景覆盖

`drawing.visual` 使用一个确定性场景并检查以下结果。

- 圆角几何只允许标记边缘采样点出现有限覆盖差异。
- 实心内部和未触碰像素保持预期颜色与 alpha。
- 裁剪矩形限制后续蓝色图层，不能泄漏到外部。
- 位图文字使用调用方提供的字形图集，并返回预期单元度量。
- 预乘红色的颜色通道与最终 alpha 保持一致。

`drawing.reference_pixels` 对线段、矩形、椭圆、圆角矩形、裁剪、alpha 混合和位图文字
检查精确 BGRA 字节。字节完全一致只适用于 CPU 参考绘制器。

`drawing.d2d1` 通过独立的 `ID2D1DCRenderTarget` 运行圆角几何和裁剪场景，检查实心内部
颜色、未触碰的透明像素、裁剪后的蓝色覆盖、圆角边缘 alpha 范围以及 DirectWrite 文字度量。
D2D 场景使用与 `drawing.visual` 相同的尺寸和逻辑几何，同时允许 D2D 特有的边缘采样差异。

测试已经加上标签，新绘制器可以运行同一个场景，同时保留参考回归测试。

```text
drawing                 可移植视觉场景和参考检查
visual_consistency      有限覆盖差异场景
reference_renderer      CPU 精确字节回归
native_presenter        Win32 Direct2D 控件呈现
win32_d2d1              Win32 后端呈现
d2d1_renderer           独立 Direct2D 离屏场景
```

可以用 CTest 运行当前检查。

```powershell
ctest --test-dir build/debug -L drawing --output-on-failure
ctest --test-dir build/debug -L native_presenter --output-on-failure
```

当前矩阵会在 Linux、Windows 和 macOS 的 Debug、Release 构建中运行绘制检查。Windows 矩阵
除 CPU 参考场景外还运行独立 D2D1 场景，HWND 原生呈现仍单独检查。
