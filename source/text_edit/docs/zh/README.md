# TextEdit 接口

[English](../README.md) · **简体中文**

`view_ferry::TextEdit` 是首个逻辑文本值控件。它拥有一个已提交的 UTF-8 值，并遵循 [`Control`](../../../control/docs/zh/README.md) 的消息队列、所有权和挂载规则。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/text_edit.hpp>`](../../include/view_ferry/text_edit.hpp) | `view_ferry` | [`ViewFerry::text_edit`](../../CMakeLists.txt) |

## 当前范围

Windows Direct2D 和 Linux X11 均支持单行 Unicode 呈现、键盘和鼠标编辑、选区、
水平滚动、撤销与重做、原生剪贴板，以及值存储和跨线程同步读写。Windows 还支持
基础输入法组合。

## 接口

```cpp
namespace view_ferry {
    class TextEdit : public Control {
    public:
        TextEdit() noexcept;
        ~TextEdit() noexcept override;

        ErrorCode set_text(const std::string& text) noexcept;
        ErrorCode set_text_if_changed(const std::string& text) noexcept;
        ErrorCode reset_text(const std::string& text) noexcept;
        ErrorCode text(std::string& result) const noexcept;
        ErrorCode set_selection(std::size_t start, std::size_t end) noexcept;
        ErrorCode select_all() noexcept;
        ErrorCode selection(std::size_t& start, std::size_t& end) const noexcept;
        ErrorCode copy_selection() noexcept;
        ErrorCode cut_selection() noexcept;
        ErrorCode paste() noexcept;
        ErrorCode undo() noexcept;
        ErrorCode redo() noexcept;

    protected:
        virtual void on_text_edited(const std::string& text) noexcept;
        virtual void on_submit() noexcept;
        virtual void on_cancel() noexcept;
    };
}  // namespace view_ferry
```

`set_text()` 复制有效 UTF-8 值。空字符串有效。挂载前可以设置值，值会跨越挂载、卸载和原生窗口重建继续保留。无效 UTF-8 返回 `INVALID_ARGUMENT` 并保留旧值。分配失败返回 `OUT_OF_MEMORY`。

`set_text_if_changed()` 在请求的 UTF-8 字节与已提交值不同时执行相同的替换操作。
比较和更新在同一个所属 UI 线程请求内完成，未挂载时在控件锁内完成。值相等时
返回 `SUCCESS`，保留光标、选区、输入法预览、撤销和重做历史，也不请求重绘
或发布观察记录。适用于本地编辑后将模型值回送给编辑框。

切换到另一条记录时使用 `reset_text()`。成功后会清空两套历史与输入法预览，
并将光标移到末尾，同值重置也一样。在 Windows 上，如果编辑框有焦点且输入法仍有
组合文字，重置会请求输入法取消组合。输入法拒绝时返回 `WINDOW_OPERATION_FAILED`。
无效 UTF-8 保留原文字与历史。只有已提交文本实际变化时才发布观察属性。

挂载后，读写会在所属窗口 UI 线程同步执行。`text()` 失败时保持输出原值。远程状态回放只能更新值，不能仅因值变化就调用业务回调。

当父窗口提供观察流时，TextEdit 会把已提交的 UTF-8 值作为逻辑 `text` 属性发布。初始值在挂载期间发布。之后只有内容变化才会增加文本修订。公开写入、键盘编辑、剪贴板编辑、输入法提交和撤销或重做均遵循此规则。组合输入预览只影响呈现。

派生控件可重写 `on_text_edited()`。键入、删除、键盘撤销或重做、输入法提交等本地操作成功改变已提交文本时，在所属 UI 线程调用一次。回调发生在文本、选区和观察记录提交之后，并在输入法上下文释放后执行。参数是本次编辑的稳定快照，仅在回调期间有效。回调内可以读取 `text()`、`selection()`，也可通过两个文本设置接口写入。重入写入
不会改变传入的快照。调用 `set_text()`、通过 `set_text_if_changed()` 写入不同的值，
或写入选区，都会丢弃同一条原生消息携带的预览。

挂载初始化、远程回放、文本设置接口、`reset_text()`、`undo()`、`redo()` 和剪贴板接口均保持静默。鼠标选区、光标移动、预编辑、取消以及用相同内容替换选区也不会触发回调。

编辑框获得焦点后，Enter 调用 `on_submit()`，Esc 调用
`on_cancel()`。这两个可选的受保护回调在所属 UI 线程执行。带修饰键的按键、
长按自动重复或组合输入期间的按键不会触发回调。焦点离开会结束预览，
不会自动提交或取消应用中的编辑。应用可在回调里决定是否保存草稿。

挂载后的 `TextEdit` 在 Windows 上使用 DirectWrite，在 X11 上使用 Cairo 和
Pango。两者都绘制垂直居中的单行文字，并根据焦点改变边框颜色。超出可见宽度的内容会水平滚动以保持当前插入点可见，文字区域仍会裁剪在控件内部。获得焦点时会在当前插入点绘制实心光标，暂不闪烁。

`set_text()` 始终把插入点放到末尾，同值写入也一样。左右方向键按 Unicode 码点移动插入点，Shift 加方向键按码点扩展选区，可打印 Unicode 输入在插入点插入一个码点，第一次非重复 Backspace 会删除一个 UTF-8 码点，Delete 会删除下一个码点或当前选区。选区使用 Unicode 码点索引，范围是左闭右开。输入会替换选中范围，Backspace 会删除选中范围。非法范围返回 `INVALID_ARGUMENT` 并保持原选区。获得焦点的控件会绘制选区高亮。

`select_all()` 在一次请求内选中整个已提交文本，将锚点放在开头，活动端放在
末尾。空文本的选区为空。与显式设置范围一样，它会丢弃本地输入法预览，
保留文本及撤销和重做历史。未挂载时也可调用。

控件获得焦点后，Ctrl+A 全选，Home 和 End 分别移到开头和
末尾。单行控件中的 Ctrl+Home 和 Ctrl+End 使用相同的边界。按住 Shift 时，
Home 和 End 会从原锚点扩展或收缩选区，活动端可以越过锚点反向选择。
组合输入期间，这些键盘快捷键交给输入法。导航不会发布文本修订，也不会调用
文本编辑、提交或取消回调。

鼠标拖动使用原生文本命中测试把客户区像素映射到 Unicode 码点边界。按下左键后拖动会选中锚点和当前位置之间的范围，即使指针移出文字本身也会继续更新。Windows 输入法组合更新会以临时文字显示，并替换当前选区。组合进行期间，`text()` 仍返回已提交值。结果字符串按照键盘输入的替换规则提交，然后移动插入点。组合更新不会修改已提交值。失去焦点、系统取消、`set_text()` 或 `set_selection()` 会丢弃未提交组合。如果一次消息同时包含输入法结果和新的组合预览，后端先处理结果，再处理预览。

Windows 下，`copy_selection()` 和 `cut_selection()` 使用 `CF_UNICODETEXT`，`paste()` 读取同一格式并替换当前选区。剪贴板访问在所属 UI 线程执行。空选区复制和剪切会成功且不改变值。剪贴板被占用或格式不可用时返回 `WINDOW_OPERATION_FAILED`。
X11 使用 `CLIPBOARD` 选择区，文本上限为 1 MiB。复制、剪切和粘贴要求控件已挂载。
控件有焦点时可以按 Ctrl+C、Ctrl+X、Ctrl+V 执行同一操作。键盘剪切或粘贴如果改变了
文本，会调用 `on_text_edited()`。直接调用剪贴板方法保持静默。无效剪贴板文本（包括
嵌入 NUL）无法复制或剪切。复制失败时剪切保留原值和选区。选择区没有所有者或粘贴
超时时返回 `WINDOW_OPERATION_FAILED`。X11 暂未接入原生输入法组合。

成功的值变化会创建本地历史记录。`undo()` 和 `redo()` 会在所属 UI 线程同步恢复值和选区。历史为空时返回 `INVALID_STATE`。新的值变化会清除重做分支。Ctrl+Z 和 Ctrl+Y 会分发同样的操作。历史分配失败不会拒绝底层编辑，因此单次变化可能没有历史记录。

## 验证

- Windows 下的 [`test/navigation.cpp`](../../test/navigation.cpp) 覆盖全选、Unicode 边界、反向扩选、功能键与小键盘排除，以及组合输入期间的选区行为，不访问剪贴板。
- Windows 下的 [`test/actions.cpp`](../../test/actions.cpp) 覆盖有焦点时的 Enter 与 Esc、修饰键、重复键、输入法阶段和静默重置，不访问原生剪贴板。
- Windows 下的 [`test/edited.cpp`](../../test/edited.cpp) 检查通知次数与顺序、回调内及工作线程中的文本回送、正在显示和等待显示的输入法预览，以及同值写入。此用例不访问原生剪贴板。
- [`test/text.cpp`](../../test/text.cpp) 覆盖未挂载时写入、UTF-8 校验、选区、同值写入保留历史，以及切换记录时清空两套历史。
- Windows 下的 [`test/lifecycle.cpp`](../../test/lifecycle.cpp) 覆盖挂载前设置、挂载期间工作线程更新、键盘输入、选区、剪贴板失败处理、输入法取消和卸载后保留值。
- Windows 下的 [`test/button_connection.cpp`](../../test/button_connection.cpp) 派生一个保存有类型 `TextEdit&` 的按钮，在点击回调中读取编辑框，并验证不需要无类型的业务指针。
- [X11 原生用例](../../test/x11_native.cpp)在隔离的 Xvfb 中验证键盘路由、提交、取消、
  Unicode 选区、水平滚动、编辑历史、回调和观察状态。
- [X11 剪贴板用例](../../test/x11_clipboard.cpp)启动独立的 Xvfb，验证跨窗口剪贴板交换、
  静默 API 调用、键盘回调、撤销和剪切失败。

候选窗口定位和更丰富的输入法属性仍属于后续工作。
