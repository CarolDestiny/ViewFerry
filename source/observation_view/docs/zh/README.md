# 只读观察窗口

[English](../README.md) · **简体中文**

包含 `<view_ferry/observation_view.hpp>` 并链接
`ViewFerry::observation_view`，即可在独立窗口内绘制过滤后的控件树。
Windows 后端使用平台默认主题创建原生 ViewFerry 控件。调用
`construct()` 后，用 `apply()` 提交副本的当前快照，再通过
`show()` 显示窗口。查看器由同一个调用方持有并使用。
`set_position(x, y)` 设置本地位置。`set_size(width, height)` 和
`size(width, height)` 设置和读取客户区尺寸。主机可以随快照提供该尺寸。
参见[查看端程序](../../../../examples/read_only/viewer.cpp)和[公共头文件](../../include/view_ferry/observation_view.hpp)。

`capabilities()` 返回支持的类型，包括 `label`、`progress_bar`、
`button` 和 `check_box`。按钮与复选框禁用输入。未知类型显示为标有
类型名的占位标签，保留原有父子关系。查看器按观察数据还原控件位置、
尺寸、显隐状态和支持的属性值。顶层窗口有独立的标题和初始尺寸。
自定义绘制、来源窗口的主题和应用回调不在本模块的绘制范围内。

远端控件的标识、类型和父级保持稳定时，`apply()` 会更新同一个本地控件。
来源窗口变化或父级类型变化会替换受影响的控件子树。缺失字段使用默认值。
进度范围的两个端点分次到达时，如果范围暂时无效，查看器绘制默认范围，
直到收到有效的范围。

请用 [ObservationReplica](../../../observation/docs/zh/README.md) 接收
过滤后的快照与增量并校验修订号连续性，再向查看器提交完整快照。
查看器接收快照，不根据修订号排序。无效的控件树会在修改界面之前被拒绝。
如果平台调用在应用快照中途失败，可以用新快照重试。`rendered_snapshot()`
返回查看器实际维护的控件树，使用查看器本地标识。

在缺少原生后端的平台，`construct()` 返回 `WINDOW_CREATION_FAILED`。
