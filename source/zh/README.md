# 源码模块

[English](../README.md) · **简体中文**

源码目录按独立模块组织。每个已经实现的模块都把公共头文件放在
`include/view_ferry`，实现放在 `src`，测试放在 `test`，公开文档放在 `docs`。

## 当前模块层次

[安装后](../../docs/zh/quick_start.md)按 `ViewFerry::<模块名>` 链接所需模块。[模块列表](../CMakeLists.txt)决定要导出的目标，各模块保留自己的构建规则。

| 层次 | 模块 | 作用 |
| --- | --- | --- |
| 公共基础 | `error` | 所有公共接口共享的错误码 |
| 绘制 | `drawing` | 可移植绘制操作和渲染器检查 |
| 几何 | `layout` | 与平台无关的约束解析 |
| 控件运行时 | `control` | 控件寿命、输入、焦点、状态和绘制回调 |
| 顶级窗口 | `main_windows` | UI 线程、Win32 窗口、控件挂载和观察所有权 |
| 模型 | `model` | 可编辑值和项目模型以及带版本的变化 |
| 绑定 | `binding` | 通过控件适配器应用值模型和项目模型快照 |
| 内置控件 | `button`、`text_edit`、`progress_bar`、`label`、`separator`、`image`、`check_box`、`toggle_switch`、`radio_button`、`combo_box`、`slider`、`panel`、`scroll_view`、`tab_view`、`toolbar`、`status_bar`、`list_view`、`menu`、`dialog` | 基于 `Control` 的交互、展示、组合、模型和应用控件 |
| 观察 | `observation` | 快照、过滤增量、会话、编解码和 Windows 本机管道 |
| 查看端 | [`observation_view`](../observation_view/docs/zh/README.md) | 重建控件、请求点击，用本地绘制器显示共享字段 |
| 远程分页 | [`remote`](../remote/docs/zh/README.md) | 在应用提供的通道上收发有上限的状态页 |

## 模型接口

`model` 提供可编辑的值模型和项目模型接口、带版本的变化以及线程安全的订阅
寿命。它保持独立于 Win32、Direct2D 和具体控件。

## 依赖方向

```text
error
  ├── drawing
  ├── layout
  ├── observation
  ├── model → binding
  └── control
        ↓
      button  text_edit  progress_bar  label  separator  image  check_box  toggle_switch  radio_button  combo_box  slider  panel  scroll_view  tab_view  toolbar  status_bar  list_view  menu  dialog  future controls

main_windows 依赖 error、control、layout 和 observation。
observation_view 依赖 observation、control、main_windows、label、button、progress_bar 和 check_box。
remote 依赖 observation。
```

`model` 依赖 `error` 和系统线程库。
控件可以依赖模型接口，模型不能依赖控件或窗口实现。

## 新增模块

新增模块前先建立以下目录形状，再添加 CMake 目标。

```text
source/<module>/
├── include/view_ferry/<module>.hpp
├── src/
├── test/
├── docs/README.md
└── docs/zh/README.md
```

只有在模块具有可使用的公共接口、独立 CMake 目标和公共头文件测试后，才把它
注册到 `source/CMakeLists.txt`。
