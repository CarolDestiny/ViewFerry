# StatusBar

`view_ferry::StatusBar` 显示简短的 UTF-8 消息和可选的 0..100 进度指示。公共接口保持独立于
Win32 和 Direct2D。

控件发布 `text`、`progress` 和 `progress_visible` observation 属性。超过 100 的进度值会被
限制到 100。

X11 后端由 Pango 绘制状态文字，Cairo 在底部绘制强调色进度条。隐藏进度条会保留当前进度值。
