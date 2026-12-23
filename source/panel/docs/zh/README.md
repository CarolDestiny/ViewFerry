# Panel

`ViewFerry::Panel` 是第一个组合控件。它管理由应用借用的子控件，并在所属窗口线程上应用
`LayoutConstraints`。

在 `Control` 和 `MainWindows` 的子控件管理接口完成测试前，先准备公共合同。该模块在接口
稳定之前不会注册到源码构建。

```cpp
view_ferry::Panel panel;
view_ferry::Label title;
view_ferry::LayoutConstraints constraints;
constraints.left = view_ferry::layout_pixels(12.0f);
constraints.top = view_ferry::layout_pixels(12.0f);
constraints.width = view_ferry::layout_pixels(240.0f);
constraints.height = view_ferry::layout_pixels(32.0f);
panel.add_child(title, constraints);
```

## 借用式子控件

`Panel` 不会删除子控件。应用必须让每个子控件对象存活到 `remove_child()` 成功，并且子控件
已经解除挂载。一个子控件同一时间只能属于一个父控件。移除子控件会使旧挂载 generation
上的排队请求失效。

添加、移除、布局和 relayout 都必须路由到 Panel 所属的 UI 线程。挂载前的调用可以记录待处理
子控件记录，待 `on_observation_attached()` 之后完成挂载。

## 布局

每个子控件拥有一份 `LayoutConstraints`。`relayout()` 按插入顺序依据 Panel 当前客户区解析所有
记录。约束失败时，受影响的子控件保留最近一次有效几何，并返回第一个错误。

## 焦点和关闭

Panel 默认不接受键盘焦点，焦点请求交给子控件。移除拥有焦点的子控件时，先清除焦点，再销毁
原生窗口。所属 `MainWindows` 关闭后，新的 Panel 请求都会失效，所有子窗口解除后再清理 Panel
登记表。
