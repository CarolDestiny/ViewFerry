# StatusBar

`ViewFerry::StatusBar` 显示简短的 UTF-8 消息和可选的 0..100 进度指示。公共接口保持独立于
Win32 和 Direct2D。

控件发布 `text`、`progress` 和 `progress_visible` observation 属性。超过 100 的进度值会被
限制到 100。
