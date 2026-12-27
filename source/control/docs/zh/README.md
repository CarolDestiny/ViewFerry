# Control API

[English](../README.md) · **简体中文**

`view_ferry::Control` 是自定义子窗口控件的基类。每个已挂载控件使用所属 `MainWindows` 的 UI 线程。Windows 后端负责管理其子窗口和窗口过程。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/control.hpp>`](../../include/view_ferry/control.hpp) | `view_ferry` | [`ViewFerry::control`](../../CMakeLists.txt) |

## 接口索引

| 分类 | 接口 | 功能 |
| --- | --- | --- |
| 类型 | [`Control`](#control) | 自定义子窗口的基类 |
| 几何 | [`set_position()`](#几何) / [`position()`](#几何) | 设置或查询子窗口位置 |
| 几何 | [`set_size()`](#几何) / [`size()`](#几何) | 设置或查询子窗口大小 |
| 布局 | [`measure()`](#测量与主题) | 查询可用宽度下的首选尺寸 |
| 外观 | [`theme()`、`set_error()`、`has_error()`](#测量与主题) | 读取窗口主题，管理校验状态 |
| 可见性 | [`show()`](#可见性和启用状态) / [`hide()`](#可见性和启用状态) / [`is_visible()`](#可见性和启用状态) | 设置或查询控件可见性 |
| 启用状态 | [`enable()`](#可见性和启用状态) / [`disable()`](#可见性和启用状态) / [`is_enabled()`](#可见性和启用状态) | 设置或查询是否分发输入回调 |
| 挂载 | [`is_attached()`](#可见性和启用状态) | 查询是否关联原生子窗口 |
| 控件树 | [`parent()`](#控件树) / [`child_count()`](#控件树) | 查询父控件或直属子控件数量 |
| 观察 | [`observation_type()`](#观察类型) | 报告逻辑控件类型 |
| 观察 | [`SharedControl`](shared_control.md) | 发布自绘控件选定的数据 |
| 回调 | [`on_create()`](#回调) / [`on_destroy()`](#回调) | 管理每次挂载的资源 |
| 绘制 | [`DrawingContext`](../../../drawing/docs/zh/README.md) | 使用跨平台绘制接口定制外观 |
| 绘制 | [`D2D1Control`](d2d1_control.md) | 在 Windows 自定义控件中直接使用 Direct2D 绘制 |
| 绘制 | [`CairoControl`](cairo_control.md) | 在 X11 自定义控件中直接使用 Cairo 绘制 |
| 绘制 | [`invalidate()`](#回调) | 经所属窗口消息队列请求重绘 |
| 焦点 | [`focus()`](#键盘焦点) / [`focus_if_unset()`](#键盘焦点) / [`is_focused()`](#键盘焦点) | 请求或查询键盘焦点 |
| 回调 | [`on_draw()`](#回调)、鼠标、键盘、文本和组合回调 | 处理重绘和原始输入事件 |

## 调用约定

- 属性操作声明为 `noexcept`，同步返回 `ErrorCode`。若构造时无法分配内部状态，操作返回 `OUT_OF_MEMORY`。
- 应用拥有派生控件。`MainWindows::attach()` 和 `MainWindows::detach()` 只借用控件，不转移所有权。
- 控件不可复制或移动，使对象在原生资源或排队请求引用期间保持地址稳定。
- 未挂载时，属性保存在控件对象中。挂载后，包括查询在内的属性操作都会同步排入所属 UI 线程。
- 普通 UI 线程调用会在等待时继续处理消息，回调可能重入。避免在调用期间持有应用锁。测量和排列期间，同一窗口的控件请求直接在所属线程执行，修改控件树会返回 `INVALID_STATE`。
- 查询只在成功时写入输出参数；失败时保持原值。更新成功表示原生操作已经完成，不保证像素已经显示。`on_draw()` 通过 `event.context` 绘制。各后端遵循 [drawing 模块](../../../drawing/docs/zh/README.md) 的视觉一致性要求，不保证逐字节相同。
- 控件析构前，先停止所有调用和回调。不要在控件自己的回调中销毁控件。栈对象应先声明控件、再声明窗口，使窗口先析构。

## 接口详情

### `Control`

```cpp
namespace view_ferry {
    class Control;
    struct ControlPosition;
    struct ControlSize;
    struct ControlDrawEvent;
    class DrawingContext;
    enum class MouseButton;
    struct MouseEvent;
    struct ContextMenuEvent;
    struct KeyEvent;
    struct TextInputEvent;
    enum class TextCompositionPhase;
    struct TextCompositionEvent;
}  // namespace view_ferry
```

`Control` 构造函数受保护，析构函数为公有虚函数。派生类使用 `noexcept` 重写回调。基类不可复制、不可移动。

### 几何

控件的 `ControlPosition` 表示相对于父窗口客户区的有符号像素坐标 `{x, y}`，默认 `{0, 0}`，允许负坐标。`ControlSize` 表示像素尺寸 `{width, height}`，默认 `{1, 1}`。宽高必须大于零；非法尺寸返回 `INVALID_ARGUMENT`，且保留原尺寸。

```cpp
ErrorCode set_position(const ControlPosition& position) noexcept;
ErrorCode position(ControlPosition& result) const noexcept;
ErrorCode set_size(const ControlSize& size) noexcept;
ErrorCode size(ControlSize& result) const noexcept;
```

### 测量与主题

`measure(int available_width, ControlSize& result) const noexcept` 返回给定正数宽度下的首选尺寸。基类使用当前尺寸，宽度不超过可用空间。文本控件通过 DirectWrite 度量，标签换行会增加所需高度。[Panel](../../../panel/docs/zh/README.md) 递归测量子控件。

自定义尺寸时重写 `on_measure(int, ControlSize&) const noexcept`，成功时返回正数宽高。未挂载时测量会持有控件互斥锁。直接读取本地数据和 `theme()`，仅对后代控件调用测量。在回调中调用自身其他公开方法可能导致死锁。自定义容器通过 `on_layout()` 在窗口线程排列子控件。自定义内容变化后可调用 `MainWindows::relayout()`。滚轮回调返回 true 表示已处理事件。获得焦点时，祖先按由近到远的顺序收到 `on_descendant_focus`。

`theme(Theme&)` 读出所属窗口的[主题](theme.md)，未挂载时使用浅色默认值。`set_error(bool)` 和 `has_error(bool&)` 管理独立的校验状态。在 Windows 上，内置控件和 `D2D1Control` 都会在内容上绘制主题错误边框。跨平台自绘可自行选择提示方式。

### 可见性和启用状态

控件自身的可见性和启用状态均默认 `true`。隐藏或禁用父窗口时，子控件保留自身设置，鼠标、键盘和文本提交暂时停用。

```cpp
ErrorCode show() noexcept;
ErrorCode hide() noexcept;
ErrorCode is_visible(bool& visible) const noexcept;
ErrorCode enable() noexcept;
ErrorCode disable() noexcept;
ErrorCode is_enabled(bool& enabled) const noexcept;
ErrorCode is_attached(bool& attached) const noexcept;
```

可见性查询返回控件自身的设置，不代表祖先窗口当前是否使它显示在屏幕上。`is_attached()` 查询是否关联原生子窗口。

### 观察类型

`const char* observation_type() const noexcept` 返回进程内观察模型使用的稳定逻辑类型。基类实现返回 `"control"`。派生控件可以用静态字符串重写受保护的 `on_observation_type()` 钩子。返回的指针由控件借用，必须在控件整个生命周期内有效。

框架会在子窗口绑定观察身份后调用受保护的挂载钩子。内置控件利用这个时机发布初始逻辑属性。应用控件应当把观察发布和业务回调分开处理。

### 挂载与寿命

链接 [`ViewFerry::main_windows`](../../../main_windows/docs/zh/README.md) 即可使用窗口和控件接口。父窗口构造后调用 `window.attach(control)`。所属 UI 线程创建子窗口，并在挂载成功前调用 `on_create()`。如果 `on_create()` 失败，框架会销毁子窗口并返回回调错误。调用 `window.detach(control)` 销毁子窗口并解除关联。关闭父窗口也会卸载其子窗口。

从窗口 A 迁移到窗口 B 时，先从 A 卸载，再挂载到 B。位置、大小、可见性和启用状态随控件保留。每次挂载都会分配新的编号，之前排队的请求无法修改重新挂载后的控件。

重复挂载、从错误父窗口卸载、过期请求，以及从另一个窗口的 UI 线程同步调用，返回 `INVALID_STATE`。窗口关闭期间可能返回 `WINDOW_CLOSING`。控件回调执行期间嵌套调用挂载、卸载或关闭请求会被拒绝，以保护正在使用的资源。

派生对象的寿命必须覆盖所有挂载。析构控件前先完成卸载或关闭父窗口，并等待所有调用和回调结束。派生成员开始失效后，基类析构函数无法代替卸载。

### 控件树

```cpp
ErrorCode parent(Control*& result) const noexcept;
ErrorCode child_count(std::size_t& result) const noexcept;
```

`parent()` 返回指向直属父控件的借用指针。控件未挂载或直接挂载在
`MainWindows` 下时，输出为 `nullptr`。使用指针时要保证父控件存活。
之后解除挂载可能改变父子关系。

`child_count()` 统计直属子控件。未挂载的控件返回零。两项查询都遵循上述
消息调度约定，失败时保留输出参数的原值。

### 键盘焦点

`ErrorCode focus() noexcept` 请求键盘焦点。控件必须完成挂载、可见且启用，否则返回 `INVALID_STATE`。系统未能设置焦点时返回 `WINDOW_OPERATION_FAILED`。`ErrorCode is_focused(bool& focused) const noexcept` 查询实际焦点，未挂载时结果为 `false`。两者遵循上面的队列和关闭约定。

`ErrorCode focus_if_unset() noexcept` 适合在 `show()` 后设置默认焦点。
窗口线程在处理请求时检查焦点。如果任意子控件已经获得焦点，就保留它并返回
`SUCCESS`。否则尝试聚焦目标控件。可用性和错误码规则与 `focus()` 相同。
因此用户在窗口刚显示时按下按钮，迟到的默认焦点请求不会取消这次按压。
用 `is_focused()` 查询结果。需要主动定位无效字段时仍可用 `focus()`。

Tab 按当前窗口的挂载顺序移动焦点。Shift+Tab 反向移动。遍历在首尾循环，并跳过自身或祖先处于隐藏、禁用状态的控件。派生控件可重写 `on_tab_stop() const noexcept` 并返回 `false`。后端在挂载时读取该设置，符合条件的控件仍可以调用 `focus()`。

在 Windows 上，隐藏或禁用控件时，该控件及其后代会释放键盘焦点。如果原生操作完成后焦点仍留在受影响的子树中，后端会将焦点移到可见且启用的顶级窗口。此时按 Tab 从第一个符合条件的控件开始，按 Shift+Tab 从最后一个开始。如果祖先在 `on_descendant_focus` 回调中改变焦点，最终获得焦点的控件收到 `on_focus_gained`。

### 回调

回调都在所属 UI 线程执行。事件引用只在本次回调期间有效。

编写跨平台自绘控件时，继承 `Control` 并实现 `on_draw()`。Windows 上这条路径先画到 CPU 表面，再上传位图呈现。需要直接使用平台绘制器时，Windows 可继承 [`D2D1Control`](d2d1_control.md)，X11 可继承 [`CairoControl`](cairo_control.md)。`Button` 等内置控件始终使用平台绘制器，派生类重写 `on_draw()` 后仍然如此。

| 回调 | 行为 |
| --- | --- |
| `ErrorCode on_create() noexcept` | 原生子窗口创建后、首次显示前调用，默认返回 `SUCCESS`。失败时应清理部分初始化资源；框架销毁子窗口并返回错误码。 |
| `void on_destroy() noexcept` | 每次成功创建后，在原生窗口销毁时调用一次。在此回调中释放必须由所属 UI 线程清理的资源。`on_create()` 失败时不调用。 |
| `void on_draw(const ControlDrawEvent&) noexcept` | 在 `WM_PAINT` 期间调用；事件包含脏矩形和仅在回调期间有效的临时 `DrawingContext`。 |
| `void on_draw_error(ErrorCode) noexcept` | 报告像素缓冲区分配或原生呈现失败。 |
| `invalidate()` | 同步向所属 UI 线程排入重绘请求；实际绘制随后发生。 |
| `void on_mouse_down(const MouseEvent&) noexcept` | 接收鼠标按下和相对客户区的有符号坐标。 |
| `void on_mouse_up(const MouseEvent&) noexcept` | 接收鼠标释放和相对客户区的有符号坐标。 |
| `bool on_context_menu(const ContextMenuEvent&) noexcept` | 在 Windows 上处理菜单请求后返回 `true`，默认返回 `false`。 |
| `bool on_mouse_wheel(int delta) noexcept` | 在 Windows 上返回 `true` 表示已处理垂直滚轮输入，返回 `false` 让祖先控件接手。 |
| `void on_mouse_move(const MouseEvent&) noexcept` | 接收指针移动；此时 `button` 为 `MouseButton::NONE`。 |
| `void on_mouse_enter() noexcept` / `void on_mouse_leave() noexcept` | 跟踪鼠标进入和移出客户区。 |
| `void on_mouse_capture_lost() noexcept` | 鼠标捕获结束，包括主动释放。 |
| `void on_focus_gained() noexcept` / `void on_focus_lost() noexcept` | 子窗口获得或失去键盘焦点。 |
| `void on_cancel_interaction() noexcept` | 系统取消、失焦、隐藏、禁用或销毁时清除临时交互。可能重复通知。 |
| `void on_key_down(const KeyEvent&) noexcept` | 接收 Win32 虚拟键码、重复状态、Shift 状态和 Control 状态。 |
| `void on_key_up(const KeyEvent&) noexcept` | 接收释放的 Win32 虚拟键码、Shift 状态和 Control 状态；`repeat` 为 `false`。 |
| `void on_text_input(const TextInputEvent&) noexcept` | 接收从 `WM_CHAR` 解码的 Unicode 标量值，代理对会合并为一个码点。 |
| `void on_text_composition(const TextCompositionEvent&) noexcept` | 接收输入法预览、已提交文本或取消通知。 |

`MouseButton` 的值为 `NONE`、`LEFT`、`MIDDLE` 或 `RIGHT`。自定义控件解释原始输入并定义更高层语义。例如，按钮自行判断按下和释放是否构成点击；`Control` 不会合成点击事件。

Windows 在控件内部释放右键时，先调用 `on_mouse_up`，再发出菜单请求。只在其中一个回调内弹出菜单。指针请求的 `position` 使用控件客户区像素坐标。菜单键、Shift+F10 或原生键盘菜单请求会将 `keyboard` 设为 `true`，`position` 设为 `{0, 0}`，应用可在当前选中内容附近选择位置。返回 `true` 会在 `on_key_down` 之前消费该快捷键。见 [ContextMenu](../../../menu/docs/zh/context_menu.md)。更新这个虚接口后，请一起重新编译库和所有派生控件。

`TextInputEvent::code_point` 是 Unicode 标量值。控件通过原始键盘事件和文本事件分别接收输入。基类忽略文本输入，控件需要重写回调来启用它。Windows 后端丢弃没有前导代理项的低代理项，并把没有后续低代理项的高代理项报告为 U+FFFD。

`TextCompositionEvent::text` 是只在回调期间有效的临时 UTF-8 字符串。`TextCompositionPhase::UPDATE` 替换当前预览，`COMMIT` 表示应写入已提交值的文本，`CANCEL` 丢弃预览。如果 Windows 的一次组合消息同时包含结果字符串和组合字符串，后端复制两个字符串并释放输入法上下文，然后先发送 `COMMIT`，再发送 `UPDATE`。提交回调内发生新组合、失焦或编辑器重置时，后端丢弃上一条消息中已失效的预览。基类忽略组合事件。控件应在收到 `COMMIT` 前把预览文字和已提交值分开保存。

`KeyEvent::shift` 表示分发键盘消息时是否按住 Shift。Windows 后端在所属 UI 线程读取这个状态。

`KeyEvent::control` 表示分发键盘消息时是否按住 Control。Windows 后端在所属 UI 线程读取这个状态。

## 使用示例

```cpp
#include <view_ferry/main_windows.hpp>

struct Probe final : view_ferry::Control {
    void on_mouse_down(const view_ferry::MouseEvent& event) noexcept override {
        if (event.button == view_ferry::MouseButton::LEFT) {
            ++presses;
        }
    }
    unsigned presses = 0;
};

int main() {
    using view_ferry::ErrorCode;
    Probe probe;
    view_ferry::MainWindows window;
    if (probe.set_size({120, 40}) != ErrorCode::SUCCESS ||
        window.construct() != ErrorCode::SUCCESS ||
        window.attach(probe) != ErrorCode::SUCCESS) {
        return 1;
    }
    return window.detach(probe) == ErrorCode::SUCCESS ? 0 : 1;
}
```

示例在隐藏窗口中演示挂载和卸载。[子窗口集成测试](../../../main_windows/test/controls.cpp)覆盖输入、回调重入、关闭和跨窗口迁移。
