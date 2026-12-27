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

`capabilities()` 返回支持的类型，包括 `label`、`progress_bar`、
`button` 和 `check_box`。默认禁用按钮与复选框的输入。未知类型显示为标有
类型名的占位标签，保留原有父子关系。查看器按观察数据还原控件位置、
尺寸、显隐状态和支持的属性值。顶层窗口有独立的标题和初始尺寸。
自定义绘制、来源窗口的主题和应用回调不在本模块的绘制范围内。

远端控件的标识、类型和父级保持稳定时，`apply()` 会更新同一个本地控件。
来源窗口变化或父级类型变化会替换受影响的控件子树。缺失字段使用默认值。
对于标签，查看器按本地主题从 `style` 属性还原 `title`、`heading`、
`muted` 和 `body`。属性缺失或含有未知值时使用正文样式。仅样式变化时，
标签及其挂载控件保持原位。
进度范围的两个端点分次到达时，如果范围暂时无效，查看器绘制默认范围，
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
