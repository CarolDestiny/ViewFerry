# ScrollView

[English](../README.md) · **简体中文**

`view_ferry::ScrollView` 通过裁剪后的视口呈现一个借用的控件。链接
`ViewFerry::scroll_view`，并包含
[`<view_ferry/scroll_view.hpp>`](../../include/view_ferry/scroll_view.hpp)。

## 接口索引

| 接口 | 行为 |
| --- | --- |
| `set_content`、`clear_content`、`has_content` | 登记、解除挂载或查询唯一的内容控件。 |
| `set_content_size` | 显式设置非负内容尺寸，切换到手动尺寸模式。 |
| `set_auto_size` | 启用按视口宽度测量内容，或者保留最近一次结果作为手动尺寸。 |
| `set_vertical_scrollbar` | 启用内置垂直滚动条并为它预留空间。 |
| `content_size`、`viewport_size` | 查询当前内容尺寸或视口尺寸。 |
| `set_scroll_offset`、`scroll_offset` | 设置或查询两个方向上经过范围限制的滚动偏移。 |

## 用法

内容控件由应用持有。应用应在 `clear_content()` 完成或视图解除挂载后再销毁
控件。默认使用手动尺寸。启用自动尺寸后，已挂载的视图会用当前视口宽度测量内容。
内容至少填满视口，并可根据测量结果扩展。用支持重排的容器承载长表单，窗口变窄时
即可调整表单布局。

在 Windows 上，垂直滚轮消息先交给同一顶级窗口内消息坐标命中的控件，即使焦点在其他控件上。
未命中子控件时，从原接收方开始处理。未消费的输入沿父控件链向上传递一次。ScrollView 到达边界后允许上层继续滚动。键盘焦点移入后代时，视图调整偏移以显示该控件。普通滚动保持原有焦点。

在 Linux X11 上，滚轮先交给指针下方的控件，再沿父控件链传递，直到有控件处理。
每个刻度滚动三行。键盘焦点移入后代时，视图会滚动到该控件所在的位置。

在 Windows 或 Linux X11 上调用 `set_vertical_scrollbar(true)` 可打开内置滚动条。拖动滑块可连续滚动，
点击轨道可滚动一页。轨道和滑块使用当前窗口的主题。

参见[尺寸、生命周期和线程说明](contract.md)。

## 示例

```cpp
#include <view_ferry/panel.hpp>
#include <view_ferry/scroll_view.hpp>

view_ferry::ErrorCode configure_view(view_ferry::ScrollView& view,
                                     view_ferry::Panel& content) noexcept {
    const auto status = view.set_auto_size(true);
    if (status != view_ferry::ErrorCode::SUCCESS) {
        return status;
    }
    return view.set_content(content);
}
```

向面板添加控件，再由外层布局为视图分配视口。挂载视图后即可测量、裁剪和滚动。
