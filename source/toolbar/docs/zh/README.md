# Toolbar

`ViewFerry::Toolbar` 管理由应用借用的控件，并按照应用提供的布局约束排列项目。
工具栏挂载前可以登记项目，挂载时会在所属窗口线程创建子窗口。Toolbar 不会删除应用对象。

`relayout()` 会重新应用每个项目的约束。观察类型是 `toolbar`，挂载和移除项目后会发布
`item_count`。
