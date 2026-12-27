# 观察窗口

[English](../README.md) · **简体中文**

包含 `<view_ferry/observation_view.hpp>` 并链接
`ViewFerry::observation_view`，即可在独立窗口内绘制过滤后的控件树。
Windows 和 Linux X11 后端使用平台默认主题创建原生 ViewFerry 控件。调用
`construct()` 后，用 `apply()` 提交副本的当前快照，再通过
`show()` 显示窗口。查看器由同一个调用方持有并使用。
`set_position(x, y)` 设置本地位置。`set_size(width, height)` 和
`size(width, height)` 设置和读取客户区尺寸。主机可以随快照提供该尺寸。
参见[查看端程序](../../../../examples/read_only/viewer.cpp)和[公共头文件](../../include/view_ferry/observation_view.hpp)。

`capabilities()` 返回 13 种内置类型。表单输入在查看器上保持禁用，只有明确授权的按钮可以向主机请求操作。

| 控件类型 | 查看器还原的内容 |
| --- | --- |
| `label`、`button`、`text_edit` | 已发布的文字和标签样式。编辑框不保留撤销历史。 |
| `check_box`、`radio_button`、`toggle_switch` | 勾选状态和可用的文字。单选分组行为由主机决定。 |
| `combo_box` | 显示文字和可编辑标志。副本不重建选项或选中索引。 |
| `progress_bar`、`slider` | 范围和值。滑块还支持有符号端点、方向和步长。 |
| `status_bar`、`separator` | 文字、进度和进度可见性，或分隔线方向。 |
| `panel`、`toolbar` | 按主机算出的坐标挂载子控件，保留容器层级。 |

[表单回归](../../test/forms.cpp)使用真实过滤快照，核对回放、撤去字段和拒绝点击请求。
是否在界面显示控件和是否允许传输数据是两件事。主机需要在发送前排除私有控件或过滤文字。
没有内置或已注册绘制器的类型显示为标有类型名的占位标签，保留原有父子关系。查看器按观察数据还原控件位置、
尺寸、显隐状态和支持的属性值。顶层窗口有独立的标题和初始尺寸。
注册的[本地绘制器](#为自绘类型注册本地画法)可以根据共享字段绘制自定义内容。查看器使用自己的主题，且不会执行主机的业务回调。

远端控件的标识、类型和父级保持稳定时，`apply()` 会更新同一个本地控件。
来源窗口变化或父级类型变化会替换受影响的控件子树。缺失字段使用默认值。
对于标签，查看器按本地主题从 `style` 属性还原 `title`、`heading`、
`muted` 和 `body`。属性缺失或含有未知值时使用正文样式。仅样式变化时，
标签及其挂载控件保持原位。
进度条或滑块范围的两个端点分次到达时，如果范围暂时无效，查看器绘制默认范围，
直到收到有效的范围。

请用 [ObservationReplica](../../../observation/docs/zh/README.md) 接收
过滤后的快照与增量并校验修订号连续性，再向查看器提交完整快照。
查看器接收快照，不根据修订号排序。无效的控件树会在修改界面之前被拒绝。
构造窗口或更新快照时，如果内存分配失败，接口返回 `OUT_OF_MEMORY`。
原生控件开始更新后，失败可能留下部分结果，可以用新快照重试。`rendered_snapshot()`
返回查看器实际维护的控件树，使用查看器本地标识。

在缺少原生后端的平台，`construct()` 返回 `WINDOW_CREATION_FAILED`。

## 主机授权的按钮请求

使用 `construct_interactive(handler)` 构造可操作副本，再调用
`apply_interactive(snapshot, click_targets)`。列表使用主机控件身份，只能列出快照中
存在且不重复的按钮。根身份、重复、缺失或其他类型返回 `INVALID_ARGUMENT`。
只读构造的窗口返回 `INVALID_STATE`。每次应用都需重新指定操作范围，传空列表
或调用 `apply(snapshot)` 会恢复只读。按钮或其祖先被隐藏或禁用时无法操作。
应用快照或动作记录不会触发点击回调。

`ObservationClickHandler::on_click` 在副本 UI 线程上收到 `ObservationClick`，
其中 `window`、`revision` 和 `identity` 来自成功应用的主机快照。复制这三个值，
交给工作线程发出请求。回调只负责投递，处理器的寿命必须覆盖查看器的析构。
原生更新期间会暂停投递。若应用失败，重新获取快照，确认成功后再继续。

列表只影响本地交互。每次调用仍由主机检查当前身份、授权、控件和版本。
[测试](../../test/click.cpp)覆盖只读回退、切换源窗口、禁用祖先和本地点击。

## 为自绘类型注册本地画法

`register_painter(const std::string& type, ObservationPainter& painter) noexcept`
在窗口构造后、控件树为空时注册。查看器借用本地绘制器直到自身销毁。
`draw(const ControlDrawEvent&, const SharedFields&) noexcept` 在查看器 UI 线程上运行，
参数仅在本次绘制内有效。`event.origin` 和 `event.size` 表示失效矩形。即使只重绘一条窄区域，仍应按 `event.context.bounds()` 给出的完整控件尺寸布局。绘制器只接收该控件中以 `data.` 开头的共享字段，名称已去掉前缀。
主机使用 [SharedControl](../../../control/docs/zh/shared_control.md) 发布字段。
未注册的类型仍显示占位符。远端只能发送数据，绘制代码完全由查看端提供。

`available_types(std::vector<std::string>& types) const noexcept` 返回当前实例的
内置和已注册类型，失败保留原输出。`capabilities()` 只列内置类型。两项实例操作返回
`ErrorCode`。未构造返回 `NOT_CONSTRUCTED`，分配失败返回 `OUT_OF_MEMORY`。
在已关闭的窗口注册返回 `WINDOW_CLOSING`，有已挂载控件时返回 `INVALID_STATE`。
类型名限 1 至 63 个可见 ASCII 字符，不含空格。含内置类型共 64 个名额。
无效名、重复名或超限返回 `INVALID_ARGUMENT`。已注册类型的不合法字段和同名重复字段
会在窗口更新前被拒绝。绘制器需要自己校验数值范围，并处理共享策略过滤掉的字段。

```cpp
#include <view_ferry/observation_view.hpp>

class Lamp final : public view_ferry::ObservationPainter {
public:
    void draw(const view_ferry::ControlDrawEvent& event,
              const view_ferry::SharedFields& fields) noexcept override {
        for (const auto& field : fields) {
            if (field.first == "power" && field.second == "on") {
                (void)event.context.fill_rect({0, 0, 12, 12}, {25, 145, 88, 255});
            }
        }
    }
};

int main() {
    Lamp lamp;
    view_ferry::ObservationView view;
    constexpr auto OK = view_ferry::ErrorCode::SUCCESS;
    return view.construct() == OK && view.register_painter("lamp", lamp) == OK
               ? 0
               : 1;
}
```
