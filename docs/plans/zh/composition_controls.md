# 组合控件设计

这份说明记录实现 `Panel` 和 `ScrollView` 之前需要补齐的接口。设计基于当前
`Control` 和 `MainWindows` 的借用式挂载模型。

第一版实现已经位于 `source/panel` 和 `source/scroll_view`。下面的内容继续作为
扩展焦点遍历、滚动条和更复杂子控件组合时的合同与验收依据。

## 当前能力

- `MainWindows::attach(control, parent)` 可以把控件创建为已挂载父控件的原生子窗口。
- `MainWindows::detach(control)` 在控件仍有子控件时拒绝解除父控件。
- 几何请求从调用方看是同步的，并且会路由到所属窗口线程。
- 布局约束当前由 `MainWindows` 保存，并根据原生父窗口客户区解析。
- 原生子窗口受父窗口裁剪。负的子窗口位置可以表达滚动后的内容偏移。
- 焦点交给 Win32 子窗口处理，回调仍在所属 UI 线程执行。

这些能力足以让应用代码构建简单的嵌套树，但还不能让复合控件安全地管理自己的子控件。

## 接口缺口

### 子控件管理

`Control` 当前不能查询父控件、枚举子控件，也不能在派生复合控件内部请求挂载子控件。
控件后端的 owner 指针是私有的，`MainWindows` 的挂载表也是私有的。因此 `Panel` 无法在
保留同步和跨线程规则的情况下实现 `add_child()`。

第一步组合控件增量需要一个受保护的子控件管理接口，要求如下：

- 只有已经挂载的复合控件可以添加或移除子控件。
- 操作路由到复合控件所属的 `MainWindows` 线程。
- 应用对象仍然由应用借用并负责生命周期。
- 一个子控件不能同时挂载到两个父控件。
- 移除子控件后，旧挂载上的排队请求必须失效。
- 父控件仍有子控件时继续拒绝解除。

只有在不暴露后端指针的情况下能够返回稳定的借用身份时，公共 `Control` 契约才应增加父控件
查询。返回 observation identity 比返回裸 `Control*` 更适合远程回放。

### 布局所有权

`MainWindows::set_layout()` 把一组约束绑定到一次挂载。复合控件需要设置已登记子控件约束的公共方式，
或者明确由应用代码负责所有子控件布局。后一种方式无法满足 `Panel` 的预期，因为 Panel 无法在自身
尺寸变化后重新布局子控件。

第一版可以复用 `LayoutConstraints`，在 Panel 内保存借用子控件和约束。所属 UI 线程上的一次 relayout
操作按插入顺序应用这些记录。最小和最大尺寸可以在基础树接口稳定后再扩展。

### 滚动状态

`ScrollView` 需要视口尺寸、内容范围和二维偏移。当前几何接口可以把内容子控件移动到负坐标，
但没有表达裁剪范围或发布滚动状态的接口。第一版滚动合同应定义以下接口：

```cpp
ErrorCode set_content(Control& content) noexcept;
ErrorCode clear_content() noexcept;
ErrorCode set_content_size(const ControlSize& size) noexcept;
ErrorCode content_size(ControlSize& result) const noexcept;
ErrorCode set_scroll_offset(const ControlPosition& offset) noexcept;
ErrorCode scroll_offset(ControlPosition& result) const noexcept;
```

每个轴的偏移限制在 `[0, content_size - viewport_size]`。内容控件使用限制后的负偏移定位。
滚动条和鼠标滚轮输入可以在这份合同验证后加入。

### 焦点边界

当前焦点接口只报告一个控件的原生焦点，没有定义 Tab 顺序，也没有定义复合控件是否参与遍历。
`Panel` 默认不接受焦点，并把键盘焦点交给后代控件。`ScrollView` 在滚动改变几何后应保留当前
后代焦点。复合控件依赖新的遍历能力之前，需要先定义显式 Tab 索引或遍历策略。

### 批处理和关闭

一次复合操作可能需要排队多个子控件几何请求。现有同步请求路径允许应用调用在这些请求之间插入。
复合控件接口需要一个所属 UI 线程操作，一次更新登记表、应用布局或滚动几何并使受影响控件失效。
解除父控件或关闭窗口时，新的复合操作必须被拒绝，子控件需要被解除且登记表不能留下旧记录。

## 建议实现顺序

1. 增加父控件查询、借用子控件登记、移除、移除后的旧请求以及父窗口关闭测试。
2. 给 `Control` 增加受保护的子控件管理接口，在 Win32 后端实现，同时不把 HWND 或 `MainWindows`
   指针暴露到公共头文件。
3. 用借用子控件记录和 `LayoutConstraints` 实现 `Panel`。
4. 用一个借用内容子控件、限制偏移、视口裁剪和 observation 属性实现 `ScrollView`。
5. 在加入滚动条或滚轮手势之前，先增加焦点和关闭测试。

在第 1、2 步形成稳定合同之前，不把 `Panel` 和 `ScrollView` 加入公共模块索引。这样可以保留当前控件
兼容性，同时把所有权和线程边界写清楚。
