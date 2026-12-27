# ComboBox

[English](../README.md) · **简体中文**

`view_ferry::ComboBox` 是支持编辑的单行选择控件。包含头文件
[view_ferry/combo_box.hpp](../../include/view_ferry/combo_box.hpp)，并链接
`ViewFerry::combo_box`。

## 接口索引

- [选项与选择](#选项与选择)配置选项列表，读取当前选项或修改当前索引。
- [可编辑文本](#可编辑文本)开启自由输入，读取或修改显示文本。
- [用户编辑](#用户编辑)区分选择选项与编辑文本。
- [表单按键](#表单按键)报告提交和取消请求。
- [交互](#交互)说明 Windows 和 Linux X11 的键盘与鼠标操作。

## 使用约定

应用线程可以同步调用这些接口。控件脱离窗口时使用控件锁，挂载后由窗口线程处理。
销毁借用的控件前，请先解除挂载。查询失败时保持输出参数原样。写入成功返回时，
值已生效，随后由窗口线程绘制。

## 选项与选择

```cpp
static constexpr std::size_t NO_SELECTION = static_cast<std::size_t>(-1);
ErrorCode set_items(const std::vector<std::string>& items) noexcept;
ErrorCode items(std::vector<std::string>& result) const noexcept;
ErrorCode set_options(const std::vector<ModelItem>& options) noexcept;
ErrorCode options(std::vector<ModelItem>& result) const noexcept;
ErrorCode selected_item(ModelItem& result) const noexcept;
ErrorCode set_current_index(std::size_t index) noexcept;
ErrorCode current_index(std::size_t& result) const noexcept;
```

新建的 ComboBox 没有选项，也没有选择。`set_items()` 校验并复制 UTF-8 选项。
原选择索引仍有效时保留索引，超出新列表时改选最后一项，新列表为空时清除选择。
显示文本随选择更新。如果更换字符串列表后没有选择，可编辑控件会保留原来显示的文本。

`set_current_index()` 将对应选项的文本写入字段。传入 `NO_SELECTION`
会清除选择和文本。索引越界或 UTF-8 无效时返回 `INVALID_ARGUMENT`。
内存分配失败时可能返回 `OUT_OF_MEMORY`。

### 有键选项

`set_options()` 在一次控件请求中校验并替换选项列表。`ModelItem` 的键
必须唯一、非空，且使用有效的 UTF-8。显示文本可以为空或重复，但也必须使用
有效的 UTF-8。键和显示文本均不能包含 NUL 字节。

前后两份列表都有键时，重排或改名后按键保留选择。移除或禁用选中的键会清除
选择和文本。从无键列表切换为有键列表时，清除仅由索引确定的选择。可编辑控件
没有选择时，替换列表会保留自由输入的文本；即使新列表中出现相同文本，也不会
自动选中。`set_items()` 切回无键模式，仍按索引保留或调整选择。
`options()` 在两种模式下都返回 `ModelItem` 列表。无键选项的键为空，
且均为启用状态。`items()` 在两种模式下均返回显示文本列表。

`selected_item()` 复制当前选项。没有选择时返回 `INVALID_STATE`，输出保持
不变。禁用的索引、无效的键或无效文本返回 `INVALID_ARGUMENT`。替换失败时，
控件保留原选项、选择和显示值。各观察属性仍有独立的修订。替换列表会取消弹出
菜单及进行中的手势，且不会触发用户编辑回调。

## 可编辑文本

```cpp
ErrorCode set_editable(bool editable) noexcept;
ErrorCode is_editable(bool& editable) const noexcept;
ErrorCode set_text(const std::string& text) noexcept;
ErrorCode text(std::string& result) const noexcept;
```

控件默认为只读。只读时 `set_text()` 返回 `INVALID_STATE`。
可编辑时接受合法的 UTF-8，编码无效时返回 `INVALID_ARGUMENT`，复制失败时
返回 `OUT_OF_MEMORY`。程序写入或用户编辑的文本会选中第一项文本完全相同且已启用的选项。
自由输入的文本对应 `NO_SELECTION`。切换可编辑状态时保留已显示的值。

## 用户编辑

```cpp
virtual void on_selection_edited(std::size_t index) noexcept;
virtual void on_text_edited(const std::string& text) noexcept;
```

可以覆写这两个受保护的回调来接收 Windows 或 X11 本地操作。窗口线程在值和观察属性提交后调用它们。通过菜单或方向键选中不同的行时，调用一次 `on_selection_edited`。键入、删除或提交输入法文本使文字变化时，调用一次 `on_text_edited`。键入内容与现有选项完全匹配时也会更新索引，此时只通知文本编辑。

UTF-8 参数在本次回调期间有效，即使回调内部再次调用 `set_text`，参数也保持稳定。要长期保存时请复制。初始化、程序更新、重复选择、取消和输入法预览均不触发编辑回调。

## 表单按键

```cpp
virtual void on_submit() noexcept;
virtual void on_cancel() noexcept;
```

控件启用并拥有焦点时，所属窗口线程调用这些受保护的回调。可编辑时按 Enter 请求提交，两种模式均可按 Esc 请求取消。这些回调只响应无修饰键的首次按下。下拉列表打开时，Enter 和 Esc 操作列表。输入法正在组合文本时，这两个键交给输入法处理。只读状态下按 Enter 打开下拉列表。

表单按键回调自身不会修改控件值或产生观察变化。覆写回调即可在窗口线程处理表单。更新头文件后需要重编译派生控件。

## 交互

- 只读时，点击字段或按空格、Enter、F4 打开列表，四个方向键切换选项。
- 可编辑时，点击定位光标，拖动或按住 Shift 选中文本。左右方向键、Home/End、
  Backspace 和 Delete 用于编辑。Ctrl+A 全选，Ctrl+C/X/V 使用纯文本剪贴板。
  粘贴读取首行，遇到控制字符结束。Win32 输入法在字段内显示正在组合的文本，
  确认后再写入。
- 可编辑时，点击下拉箭头或按 F4 打开列表。输入法未在组合文本时，上下方向键切换
  选项。两种模式的方向键都可在首尾循环，并跳过禁用项。
- 在弹出列表中选择一项会同时更新索引和文本。禁用项显示为灰色，无法选择。按 Esc 或点击列表外部可取消。
  替换选项列表或禁用控件会关闭已打开的列表，旧列表的选择结果不会改变控件值。

Windows 使用 Direct2D 绘制字段，并打开 Win32 菜单。X11 使用 Cairo 和 Pango
绘制字段，下拉列表由窗口承载。两种后端都支持上述键盘快捷键。X11 上的
Ctrl+C/X/V 使用 `CLIPBOARD` 选择区。Windows 支持原生输入法组合。

[X11 交互用例](../../test/x11_native.cpp)在独立 Xvfb 上验证键盘和剪贴板，涵盖打开
下拉列表、选项确认、Esc 取消、替换列表、按键保持选择和文本编辑回调。

## 示例

```cpp
#include <view_ferry/combo_box.hpp>

view_ferry::ErrorCode prepare_mirror(view_ferry::ComboBox& mirror) {
    auto result = mirror.set_items({"Primary", "Mirror A", "Mirror B"});
    if (result != view_ferry::ErrorCode::SUCCESS) {
        return result;
    }
    result = mirror.set_editable(true);
    if (result != view_ferry::ErrorCode::SUCCESS) {
        return result;
    }
    return mirror.set_current_index(0);
}
```

初始值为 `Primary`，也可以输入自定义的镜像名称。
