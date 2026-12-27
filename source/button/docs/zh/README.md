# Button API

[English](../README.md) · **简体中文**

`view_ferry::Button` 是自定义 `Control` 子窗口。它解释原始鼠标和键盘输入，并生成语义点击事件。按钮视觉样式属于平台后端私有实现；应用通过文本、`on_click()` 和 `on_cancel()` 与按钮交互。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/button.hpp>`](../../include/view_ferry/button.hpp) | `view_ferry` | [`ViewFerry::button`](../../CMakeLists.txt) |

## 最小接口

默认文本为空。`ErrorCode set_text(const std::string& text) noexcept` 设置标签，`ErrorCode text(std::string& result) const noexcept` 查询标签，查询失败时输出参数保持原值。

按钮遵循 [Control](../../../control/docs/zh/README.md) 的所有权和排队规则，不可复制或移动。窗口借用按钮，迁移时保留文字并取消按压。过期请求或另一个窗口 UI 线程的同步请求返回 `INVALID_STATE`，关闭期间可能返回 `WINDOW_CLOSING`。不要在回调中销毁按钮。

按钮回调处于活动状态时，所属窗口会拒绝同步的 `close()` 请求并返回 `INVALID_STATE`。应当先让回调返回，再关闭窗口。

`set_text()` 和 `text()` 使用 UTF-8。非法 UTF-8 返回 `INVALID_ARGUMENT`，并保留原文本；分配失败返回 `OUT_OF_MEMORY`。允许空文本。挂载前可以设置文本；挂载后，读写会同步在所属窗口线程执行。UI 线程调用同样经过消息队列，回调可能重入。

当父窗口提供观察流时，Button 会把标签作为逻辑 `text` 属性发布。初始标签在挂载期间发布，后续值在被接受后发布。回放这些属性变化只更新观察者状态，不会调用 `on_click()`。

每次完成鼠标或键盘激活都会在 `on_click()` 执行前发布 `click` 动作。这个动作记录本地用户事件，在观察者上应用记录时不会调用应用回调。

`ButtonClickEvent::source` 区分 `MOUSE`、`KEYBOARD`、`CONTROLLER` 和 `AGENT`。回调在所属 UI 线程执行，本地激活会先清除按压状态并释放捕获。[主机授权的点击](../../../../docs/protocol/zh/observation_interaction.md)直接记录一次 `click` 并调用同一个 `on_click()`，不改变焦点或合成输入。重放已确认请求不会再次调用回调。

Windows 后端用 Direct2D 和 DirectWrite 绘制默认按钮。派生类重写 `void on_click(const ButtonClickEvent& event) noexcept` 处理业务动作，事件引用仅在回调期间有效。

获得焦点时按 Esc 会先取消当前按压，再在所属 UI 线程调用 `void on_cancel() noexcept`。松开先前按下的键或鼠标不会再激活控件。Shift、Ctrl、标记为重复的按键事件以及 Windows 上的 Alt 或徽标键组合均跳过此回调。失焦、禁用等自动清理只会取消按压。

## 激活规则

| 输入 | 结果 |
| --- | --- |
| 鼠标左键在按钮内按下并在按钮内释放 | 触发一次鼠标点击 |
| 按钮内按下、外部释放 | 不触发 |
| 按下、移出、移回、按钮内释放 | 触发一次鼠标点击 |
| 鼠标右键或中键 | 不触发 |
| 获得焦点时按下空格或回车，并释放同一按键 | 触发一次键盘点击 |
| 按键自动重复 | 不额外触发 |
| 按压期间捕获丢失、`WM_CANCELMODE`、失焦、隐藏、禁用、卸载或窗口关闭 | 取消，不触发 |

无关按键的释放不能结束当前按压。键盘按压期间失焦会取消激活；即使随后重新获得焦点，旧按键释放也不能触发点击。每次独立的真实鼠标点击都会分别回调。

## 示例

链接 `ViewFerry::button` 和 `ViewFerry::main_windows`。在窗口中点击或按空格、回车，在控制台按回车退出示例。

```cpp
#include <cstdio>
#include <view_ferry/button.hpp>
#include <view_ferry/main_windows.hpp>

class SaveButton final : public view_ferry::Button {
private:
    void on_click(const view_ferry::ButtonClickEvent& event) noexcept override {
        std::puts(event.source == view_ferry::ButtonClickSource::MOUSE
                      ? "Mouse"
                      : "Keyboard");
    }
};

int main() {
    SaveButton button;
    view_ferry::MainWindows window;
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    if (button.set_text("Save") != OK || button.set_size({120, 40}) != OK ||
        window.construct() != OK || window.attach(button) != OK ||
        window.show() != OK || button.focus() != OK) {
        return 1;
    }
    std::getchar();
    return window.destruct() == OK ? 0 : 1;
}
```

[`examples/button_demo.cpp`](../../../../examples/button_demo.cpp) 创建包含单个按钮的窗口。鼠标、空格和回车激活都会更新按钮文字，并打印输入来源。

## 验证

[`test/text.cpp`](../../test/text.cpp) 验证 UTF-8、空文本、非法序列和失败时保留原值。Windows 上的 [`test/interaction.cpp`](../../test/interaction.cpp) 驱动真实子窗口 HWND，覆盖鼠标捕获、焦点、按键重复、取消、回调重入、排队输入、窗口间迁移和父窗口关闭。 [`test/shutdown_callback.cpp`](../../test/shutdown_callback.cpp) 验证活动回调中关闭所属窗口会安全拒绝，运行时仍可正常析构。
