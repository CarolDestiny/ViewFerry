# 窗口主题

[English](../theme.md) · **简体中文**

[Theme 值](../../include/view_ferry/theme.hpp) 由 [MainWindows](../../../main_windows/docs/zh/README.md) 保存。新控件挂载时继承当前主题。换主题会更新当前窗口的后代，清除画刷与文本度量缓存，在返回前重新排列控件树。绘制通过失效区域异步完成。其他窗口保留各自的主题。

```cpp
#include <view_ferry/main_windows.hpp>

view_ferry::ErrorCode apply_preferences(view_ferry::MainWindows& window) noexcept {
    auto theme = view_ferry::dark_theme();
    theme.accent = 0x89BCFF;
    theme.font_size = 16.0f;
    theme.spacing = 10;
    theme.transition_ms = 0;
    return window.set_theme(theme);
}
```

| 资源 | 约定 |
| --- | --- |
| 颜色 | 不透明 sRGB 值，格式为 `0xRRGGBB`。`background` 为客户区背景，`surface` 为输入区域底色，`text` 和 `muted` 用于正文和次要文字，`border` 用于边框。 |
| 交互 | `accent`、`on_accent`、`track`、`selection`、`hover`、`pressed`、`focus`、`disabled`、`disabled_text` 和 `error` 表示各状态的颜色。 |
| 字体 | `font_family` 是以零结尾的非空宽字符串，最多 63 个编码单元。`font_size` 范围为 6–96 个客户区单位。 |
| 几何 | `radius` 范围为 0–128，`spacing` 范围为 0–256，后者也用于流式布局的默认间距。固定高度的控件要为最大字号和内边距留出空间。 |
| 悬停 | `transition_ms` 范围为 0–2000，默认 120 毫秒，设为 0 可立即切换。交互控件仅在颜色过渡期间使用计时器。 |

`light_theme()` 和 `dark_theme()` 返回独立副本，`valid_theme()` 检查所有字段。参数无效时原主题保持不变。如果应用主题后有布局失败，新主题仍生效，`set_theme` 返回首个布局错误。修正约束后可调用 `relayout()`。成功返回时无需等待桌面呈现一帧。

Win32 默认控件直接使用各自的 Direct2D 目标，DirectWrite、布局和命中测试共用客户区坐标。DPI 通知会触发设备资源重建。应用负责进程的 DPI 策略。ComboBox 原生弹出菜单沿用 Windows 外观。自定义 `on_draw` 可以读取主题并自行绘制。
