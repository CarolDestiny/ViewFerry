# Slider

`ViewFerry::Slider` 提供整数范围、当前值、步进和方向。值会限制在范围内。控件挂载并
获得焦点后，方向键按配置的步进移动，鼠标点击会映射到当前范围，按住左键拖动时会持续
更新，直到释放或失去鼠标捕获。

公共头文件独立于 Win32 和 Direct2D。挂载后的控件发布 `minimum`、`maximum`、`value`、
`step` 和 `orientation` 属性。
