# Control API

[English](../README.md) · **简体中文**

[`view_ferry::Control`](../../include/view_ferry/control.hpp) 是自定义子窗口的公共基类。链接 `ViewFerry::control` 可定义派生控件。使用 [MainWindows](../../../main_windows/docs/zh/README.md) 挂载时，链接 `ViewFerry::main_windows` 即可。Win32 后端为每次挂载创建一个 `ViewFerry.Control` 子窗口。它有自己的 `HWND`，窗口过程在父窗口的 UI 线程上处理输入和重绘。公开接口不暴露原生句柄。

## 属性

所有操作都声明为 `noexcept`，同步返回 `ErrorCode`。查询通过引用写回结果，失败时保留输出参数原值。若构造时无法分配内部状态，操作返回 `OUT_OF_MEMORY`。

| 接口 | 含义和初值 |
| --- | --- |
| `set_position(const ControlPosition&)`、`position(ControlPosition&) const` | 父窗口客户区内的像素坐标 `{x, y}`，默认 `{0, 0}`，允许负值 |
| `set_size(const ControlSize&)`、`size(ControlSize&) const` | 像素尺寸 `{width, height}`，默认 `{1, 1}`。宽高必须为正，否则返回 `INVALID_ARGUMENT` 并保留原尺寸 |
| `show()`、`hide()`、`is_visible(bool&) const` | 控件自己的显示设置，默认显示。父窗口隐藏时仍保留此设置 |
| `enable()`、`disable()`、`is_enabled(bool&) const` | 控件自己的启用设置，默认启用。禁用时不分发鼠标和键盘回调 |
| `is_attached(bool&) const` | 是否已关联原生子窗口，默认 `false` |

未挂载时，控件在锁保护下读写自身配置。挂载后，所有属性操作和查询都排入所属窗口的消息队列，调用方等待结果。UI 线程在等待时继续分发消息，可能重入回调。同步操作成功不保证画面已经刷新。避免在回调中持锁调用可能重入的接口。

## 挂载与寿命

应用拥有派生对象。控件不可复制或移动，支持通过基类指针析构。调用 `window.attach(control)` 创建子窗口，调用 `window.detach(control)` 销毁子窗口。关闭父窗口也会卸载其子窗口。先从 A 卸载再挂载到 B，几何、显示和启用设置都会保留。每次挂载都有独立编号，旧请求无法修改新挂载的控件。

**派生对象开始析构前，须完成卸载或关闭父窗口，并等待所有访问该对象的调用和回调结束。** 不要在回调里销毁自身。基类析构时派生成员已经失效，无法代替显式卸载。若使用栈对象，可先声明控件，再声明窗口，确保窗口先析构。

重复挂载、从错误的父窗口卸载、失效的挂载请求和从一个 UI 线程向另一个 UI 线程提交同步操作会返回 `INVALID_STATE`。窗口退出时可能返回 `WINDOW_CLOSING`。同一窗口执行控件回调期间，嵌套分发的挂载、卸载及关闭请求会被拒绝，避免销毁回调正在使用的资源。

## 受保护的虚函数

以下回调均在所属 UI 线程执行，重写时使用 `noexcept override`。事件引用仅在本次回调期间有效。

| 回调 | 时机与参数 |
| --- | --- |
| `ErrorCode on_create()` | 子窗口创建后、首次显示前。默认返回 `SUCCESS`。失败时自行清理部分初始化的资源，框架销毁子窗口并将错误返回给挂载方 |
| `void on_destroy()` | 每次成功创建后，在销毁子窗口时调用一次。在这里释放所属线程的资源。创建失败时不调用 |
| `void on_draw(const ControlDrawEvent&)` | `WM_PAINT` 期间提供待重绘区域的 `origin` 和 `size`。当前没有 Direct2D 绘制上下文 |
| `void on_mouse_down(const MouseEvent&)`、`on_mouse_up`、`on_mouse_move` | `position` 是相对控件客户区的有符号坐标。`button` 为 `LEFT`、`MIDDLE`、`RIGHT`，移动时为 `NONE` |
| `void on_key_down(const KeyEvent&)`、`on_key_up` | `key` 是 Win32 虚拟键码。`repeat` 标识重复按下，释放时为 `false` |

派生控件自行解释输入。例如按钮可结合按下位置和释放位置决定是否触发点击事件。基类不合成点击。

## 示例

```cpp
#include <view_ferry/main_windows.hpp>

struct Probe final : view_ferry::Control {
    void on_mouse_down(const view_ferry::MouseEvent& event) noexcept override {
        if (event.button == view_ferry::MouseButton::LEFT) ++presses;
    }
    unsigned presses = 0;
};

int main() {
    using view_ferry::ErrorCode;
    Probe probe;
    view_ferry::MainWindows window;
    if (probe.set_size({120, 40}) != ErrorCode::SUCCESS ||
        window.construct() != ErrorCode::SUCCESS ||
        window.attach(probe) != ErrorCode::SUCCESS) return 1;
    return window.detach(probe) == ErrorCode::SUCCESS ? 0 : 1;
}
```

示例只演示挂载和卸载，窗口保持隐藏。参阅[子窗口集成测试](../../../main_windows/test/controls.cpp)了解输入、回调重入和跨窗口迁移。
