# 控件库执行计划

**状态** · 正在实施
**基线提交** · `5dea6ea Prepare repository for control library phase`
**路线图** · [控件库计划](control_library.md)

这份文档把已经确认的控件库设计拆成可以独立实现和验收的工作单元。
根代理负责整合、验收和最终更新分支。

## 工作规则

- 公共模块不暴露 Win32 和 Direct2D 类型。
- 公共函数使用 `noexcept`，可能失败的操作返回 `view_ferry::ErrorCode`。
- 公共接口以 C++11 为基线，同时用 C++17 做第二次检查。
- 在单独记录所有权决策之前，保留现有的借用式控件挂载模型。
- 公共头文件、目标、测试和双语文档都准备好以后，再把模块加入
  `source/CMakeLists.txt`。
- 每个工作单元都要先跑聚焦测试，再跑 Debug 和 Release 测试，并更新
  `docs/work_state.md` 及中文页面。

## 第一阶段工作单元

## 当前执行状态

- [x] VF-01 模型合同与实现
- [x] VF-02 ProgressBar 提取
- [x] VF-03 Control 树接口调查
- [x] VF-04 源码树整合与 Debug/Release 验收
- [x] VF-05 Label 和 Separator 基础控件
- [x] VF-06 Image 基础控件
- [x] VF-07 模型 revision 接口
- [x] VF-08 CheckBox 和 ToggleSwitch 控件
- [x] VF-09 RadioButton 和 Slider 控件
- [x] VF-10 ComboBox 控件
- [x] VF-11 ValueBinding 基础接口
- [x] VF-12 借用式子控件管理接口
- [x] VF-13 Panel 和 ScrollView 组合控件
- [x] VF-14 TabView 控件
- [x] VF-15 Toolbar 控件
- [x] VF-16 设置和模拟下载示例
- [x] VF-17 StatusBar 控件
- [x] VF-18 Menu 和 Dialog 公共合同
- [x] VF-19 ListView 模型控件
- [x] VF-20 Menu 实现
- [x] VF-21 Dialog 实现

## 运行时与控件

- [x] R1 Win32 帧节奏、拉伸失效和交互式呈现
- [x] R2 脏区域裁剪、避免重复调整目标大小、资源缓存和 DPI
- [x] R3 控件语义、模型快照、绑定、目标恢复和呈现对比
- [x] R4 内容测量、响应式示例、滚动和窗口主题
- [x] R5 [模拟下载管理器](../../../examples/docs/zh/settings_download_demo.md)、任务调度和窗口重开
- [x] R6 [CMake 安装](../../zh/quick_start.md)、目标导出与[独立消费者](../../../toolchain/installed_consumer/)
- [x] R7 [本机跨进程只读同步](../../protocol/zh/observation_read_only.md)、重连和[传输测量](../../measurements/zh/r7_read_only.md)
- [x] R8 [主机授权的远程交互与 Agent](../../protocol/zh/observation_interaction.md)、回执和[多进程示例](../../../examples/docs/zh/README.md)
- [x] R9 [Linux X11 后端](../../../source/main_windows/docs/zh/linux_x11.md)与共用的[任务计数器](../../../examples/button_demo.cpp)

参见 [R2 审查](../../measurements/zh/r2_rendering.md)、[R3 对比](../../measurements/zh/r3_presentation.md)和[验收记录](../../zh/work_state.md)。Windows 后端继续使用独立子窗口。

### VF-01 · 模型合同与实现

**负责人** · 模型分支
**依赖** · 只依赖 `ViewFerry::error`

交付独立的公共模型模块，包含共享 revision、变化记录、观察者、可移动订阅，
以及可编辑的值模型和项目模型。模型要保持单调 revision，失败写入和相同值
写入不推进 revision，历史查询保留每个逻辑变化。提交状态后再在互斥锁外回调
观察者。

公共头文件必须可以独立包含。测试覆盖值和项目操作、失败修改、订阅取消、
历史查询和并发写入。

### VF-02 · 提取 ProgressBar

**负责人** · 基础控件分支
**依赖** · 现有 `Control` 和下载 demo

把 demo 中的进度条提取到 `source/progress_bar`。首版提供范围和值接口，默认
范围为 `0..100`，拒绝无效范围，失败请求保持旧状态，并提供 Direct2D 绘制。
空值、满值和窄尺寸都要有边界测试。通过测试后让下载 demo 使用公共模块。

### VF-03 · Control 树接口调查

**负责人** · 根代理
**依赖** · 当前 `Control` 和 `MainWindows` 内部实现

在添加 `Panel` 或 `ScrollView` 前，先记录并测试当前借用式挂载规则。第一步
覆盖父子挂载、解除顺序、焦点边界以及解除期间到达的请求。本步不引入公共
所有权转移。

当前测试套件已经为这项工作提供了验收覆盖。`main_windows.controls` 测试覆盖
借用式挂载、解除后的再次挂载、原生子窗口创建以及关闭期间被拒绝的操作。
`main_windows.nested_controls` 测试覆盖原生父子关系、焦点隔离、布局驱动的子控件
移动，以及仍有子控件挂载时拒绝解除父控件。只有为解除顺序和与解除并发到达的请求
增加独立断言后，VF-03 已经完成。`main_windows.focus` 覆盖焦点切换和焦点回调。
`main_windows.nested_close` 验证父子控件都会解除挂载并且各自只销毁一次，未把 Win32
内部的回调顺序作为公共契约。当前借用式挂载模型的 VF-03 已完成。本工作单元以后增加的
焦点遍历行为仍然必须先写入公共控件契约，再由复合控件使用。

### VF-04 · 整合闸门

**负责人** · 根代理
**依赖** · VF-01 和 VF-02

注册已完成的模块，加入公共头文件探针，更新中英文模块索引，并把下载 demo
迁移到公共 ProgressBar。先运行聚焦测试，再运行 Windows Debug 和 Release
完整测试。Linux 在独立目录分别检查可移植构建和 X11 构建。

### VF-05 · Label 和 Separator 基础控件

**负责人** · 基础控件分支
**依赖** · 现有 `Control`、绘制后端和 VF-03 生命周期接口

交付两个独立于后端的公共控件。`Label` 保存经过校验的 UTF-8 文本，发布已经提交的
值，并通过 Win32 Direct2D 目标使用 DirectWrite 绘制。`Separator` 提供水平和垂直方向，
发布方向状态并绘制一像素分隔线。两个控件都支持脱离窗口读写、挂载、解除、观察发布和
C++11 公共头文件检查。

聚焦测试为 `label.text`、`label.lifecycle`、`separator.orientation` 和
`separator.lifecycle`。模块加入源码树后，Debug 和 Release 都通过 49 个注册测试。

### VF-06 · Image 基础控件

**负责人** · 基础控件分支
**依赖** · `Control` 和共享绘制合同

交付基于内存的 BGRA8 预乘像素快照控件。公共合同接收 `Size` 和紧凑像素数据，拒绝
长度不匹配或超出尺寸上限的缓冲区，提供清空和回读，并发布图像尺寸和存在状态。Win32
后端为当前快照创建 Direct2D 位图。测试覆盖非法输入、脱离窗口回读、挂载和清理。

### VF-07 · 模型 revision 接口

**负责人** · 模型分支
**依赖** · VF-01 模型合同

在 `ValueModel` 和 `ItemModel` 上提供 `revision() const noexcept`。内置可变模型返回
线程安全的真实 revision，旧的派生模型通过默认零 revision 保持源码兼容。模型绑定必须
通过这个接口建立有序的初始快照。

### VF-08 · CheckBox 和 ToggleSwitch 控件

**负责人** · 表单控件分支
**依赖** · VF-03 生命周期接口和现有输入回调

交付两个布尔控件，支持脱离窗口读写、observation 发布、Space/Enter 键盘激活、鼠标按压、
生命周期测试和 Direct2D 绘制。`CheckBox` 另外提供经过 UTF-8 校验的标签文本。两个模块的
公共头文件都保持独立于 Win32。

### VF-09 · RadioButton 和 Slider 控件

**负责人** · 表单控件分支
**依赖** · VF-08 输入和生命周期接口

交付带有明确选中状态和文本的 RadioButton。R3 让同父且同名的非空组成员互斥，空组名表示独立选择。
交付带整数范围、步进、值限制、水平或垂直方向、键盘步进和指针映射的 Slider。
两个控件都发布状态，并具备脱离窗口、生命周期、绘制和公共头文件测试。

### VF-10 · ComboBox 控件

**负责人** · 表单控件分支
**依赖** · `ItemModel` 仍作为后续集成选项

交付带 UTF-8 校验的项目快照、明确的 `NO_SELECTION` 状态、当前索引校验、可编辑文本、
observation 发布和 Direct2D 绘制。首次加载项目时保留无选择状态，模型驱动的项目同步留到
后续工作。

### VF-11 · ValueBinding 基础接口

**负责人** · 模型分支
**依赖** · VF-07 revision 接口

交付独立于后端的 `ValueBinding` 和 `ValueBindingTarget`。绑定先订阅模型再读取初始快照，
串行应用更新 revision，取消时等待正在执行的回调，并阻止旧 generation 更新目标。目标
失败通过 `last_error()` 保留并可查询。

### VF-12 · 借用式子控件管理接口

**负责人** · 控件运行时分支
**依赖** · VF-03 Control 树接口

给派生复合控件增加父查询、直接子控件数量以及受保护的挂载和移除操作。MainWindows
把内部树操作路由到所属 UI 线程，记录逻辑父控件，保留 generation 校验，并在解除时
清理关系。测试覆盖登记、移除、跨父拒绝和嵌套父子关系，同时不暴露 HWND 或 MainWindows
指针。

### VF-13 · Panel 和 ScrollView 组合控件

**负责人** · 组合控件分支
**依赖** · VF-12 子控件管理接口和布局约束

交付带借用子控件、pending 记录、子布局和所属线程 relayout 的 `Panel`。交付带一个借用
内容控件、内容和视口尺寸、限制偏移、负坐标定位以及 observation 状态的 `ScrollView`。
两个模块都包含脱离窗口行为、生命周期、关闭、公共头文件和边界测试。

### VF-14 · TabView 控件

**负责人** · 组合控件分支
**依赖** · VF-12 子控件管理接口

交付带标题和当前索引选择的借用式页面，支持可见性切换、observation 状态和 Direct2D
标签头绘制。为了保留现有父子安全规则，显式解除 TabView 前必须先移除页面。

### VF-15 · Toolbar 控件

**负责人** · 组合控件分支
**依赖** · VF-12 子控件管理接口和布局约束

交付带布局的借用式工具栏项目、所属线程 relayout、项目数量发布、背景绘制、生命周期和
关闭测试。

### VF-16 · 设置和模拟下载示例

**负责人** · 示例分支
**依赖** · VF-11 绑定和 VF-13 组合控件

增加由公共控件组成的示例，组合 Panel、Label、TextEdit、ComboBox、Slider、CheckBox、
ProgressBar、MutableValueModel 和 ValueBinding。任务使用模拟线程执行，示例记录对象寿命
顺序，并可以由 Windows Debug 和 Release preset 构建。

### VF-17 · StatusBar 控件

**负责人** · 基础控件分支
**依赖** · `Control` 和 observation 发布

交付带文本和进度的状态栏控件，支持限制进度、可见性、observation 属性、Direct2D 绘制
和生命周期测试。

### VF-18 · Menu 和 Dialog 公共合同

**负责人** · 应用控件分支
**依赖** · MainWindows 生命周期和动作 observation

记录与后端无关的菜单命令项目以及 modeless 或 modal 对话框合同。合同定义动作来源、启用
和选中状态、owner 窗口借用、关闭竞争、结果保持和 agent 策略。具体实现留作独立工作单元。

### VF-19 · ListView 模型控件

**负责人** · 模型控件分支
**依赖** · ItemModel 和 ValueBinding revision 接口

交付基于模型的列表控件，支持可取消模型订阅、revision 感知刷新、当前索引选择、选中项目
回读、键盘导航、Direct2D 绘制和生命周期测试。控件保持模型独立于 UI 线程，并忽略旧回调。

### VF-20 · Menu 实现

**负责人** · 应用控件分支
**依赖** · VF-18 Menu 合同和动作 observation

交付经过校验的 command、separator 和 submenu 项目，支持 enabled、checked、动作来源、
observation 发布、Direct2D 呈现和生命周期测试。owner 完成关闭后，脱离窗口的菜单操作
继续遵循 Control 的普通语义。

### VF-21 · Dialog 实现

**负责人** · 应用控件分支
**依赖** · VF-18 Dialog 合同和 MainWindows 生命周期

交付与后端无关的对话框生命周期和结果处理，支持 modeless、modal、construct/open/close/
join/result、关闭回调、状态转换和生命周期测试。第一版保持 owner 和回调策略明确，不新增
第二个原生 HWND。

## 第一阶段验收条件

1. C++11 翻译单元可以独立包含每个新公共头文件。
2. 工作线程写入模型时，每个逻辑修改产生一个有序 revision，观察者回调不在
   模型互斥锁内执行。
3. 订阅取消和模型销毁不会调用已经分离的观察者。
4. ProgressBar 可以设置、查询、挂载、绘制和解除挂载，且公共接口不暴露后端类型。
5. 现有 Button、TextEdit、MainWindows 和 observation 测试继续通过。
6. Debug 和 Release CTest 通过，文档相对链接有效，推送前工作树干净。

## 后续顺序

本机和管道分页、分块存储与拖拽退出重绘已验收。表单回调及展示厅联动通过聚焦测试，下一项为统一集成验收。

完成 `90feb1c` 的集成验收。先用 `gh run list --commit 90feb1ccb9bca16d34bf8aedaef865a6e1215fba` 核对远程流水线并修复失败项。用[独立桌面启动器](../../../toolchain/isolated_ctest/zh/README.md)复跑 GCC 两种配置的全量测试，MSVC 使用全新目录重建 Debug 和 Release，移动 SDK 后验证接入程序及示例，最后核对解压后的 Release 试用包。验收完成后同步[持续开发计划](https://chatgpt.com/space/page_dd502c8d08508191b637ea65097c676c)。
