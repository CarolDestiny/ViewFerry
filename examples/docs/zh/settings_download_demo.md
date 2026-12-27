# 模拟下载管理器

**简体中文** · [English](../settings_download_demo.md)

![X11 上的三个模拟下载任务](../../../docs/media/downloads_x11.png)

可以在 Windows 或 Linux X11 上从仓库根目录构建并启动应用。

### Windows

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_settings_download_demo
build\release\view_ferry_settings_download_demo.exe
```

### Linux X11

安装 XCB、XCB Keysyms、Cairo XCB 和 PangoCairo 的开发包，再启用
[X11 后端](../../../source/main_windows/docs/zh/linux_x11.md)。

```sh
cmake --preset linux-release -DVIEW_FERRY_X11=ON
cmake --build --preset linux-release --target view_ferry_settings_download_demo
./build/linux-release/view_ferry_settings_download_demo
```

示例只使用 ViewFerry 公共头文件。任务保存在内存中，不联网，也不写入下载文件。单个控件的交互演示仍在[控件展示厅](README.md#控件展示厅)。

## 试用队列

1. 点击 **Try 3 samples**。默认并发上限为 2，两个任务运行，第三个排队。选中第一项并点 **Pause**，排队的任务会补位。点击 **Resume** 后，暂停的任务保留进度重新排队。
2. 第二个样例首次运行到 40% 时会模拟失败。选中它并点击 **Retry from start**，任务保留原编号，第二次尝试从零开始。**Cancel task** 会永久取消当前任务。**Activity** 按时间倒序显示最近 64 条事件。
3. 点击 **+ New task** 打开非模态表单。填写目标路径，选择或输入镜像，设置优先级。可勾选首次模拟失败、自动重试一次。路径和镜像均不能为空。点击 **Add to queue** 或在任一可编辑字段中按回车提交任务。
4. 在 **Settings** 选择 1 至 4 个并发任务，拖动默认优先级滑块、切换自动重试或选择主题。点击 **Apply settings** 生效。优先级和重试默认值用于之后打开的表单。已经打开的表单保留原有设置，三个样例始终使用预设值。
5. 缩窄窗口后，详情移到列表下方。可用滚轮浏览列表，用方向键、Home、End 选择任务。在首行或末行继续向外滚动，外层页面会接手。

优先级从 1 到 5，数字越大越优先，同级按创建顺序调度。新任务等待空闲名额。降低并发上限时，优先级较低的运行中任务会先退回队列，保留已有进度。

## 用键盘新增任务

1. **+ New task** 获得焦点时按回车。表单会选中默认目标路径，直接输入可替换它，直接回车可按默认值提交。
2. Tab 依次经过目标路径、镜像、优先级、两个复选框、取消和添加按钮，然后回到目标路径。Shift+Tab 反向移动。空格切换复选框，在优先级上按回车打开列表。
3. 在镜像或优先级上按 F4 展开列表。回车确认高亮项，Esc 收起列表。Windows 输入法组合期间，回车和 Esc 留给输入法处理。列表关闭或组合结束后，再按一次才会操作表单。
4. 在路径或镜像上按回车校验表单。焦点移到第一个空字段。校验成功后即使按住回车也只添加一个任务。没有组合输入和弹出菜单时，Esc 取消表单。队列页会将焦点还给 **+ New task**。若已切到其他管理器页面，取消时保留该页面。

## 窗口生命周期

| 操作 | 结果 |
| --- | --- |
| 仍有运行、排队或暂停的任务时关闭管理器 | 销毁主窗口并切换到小窗，运行中的任务继续推进。 |
| 点击 **Compact view** | 即使没有任务也能进入小窗。进度条显示除已取消任务以外的平均进度。 |
| 点击 **Open manager** | 重建控件，用当前快照重新绑定模型，恢复选中项和已应用的设置。 |
| 没有待处理任务时关闭管理器、点击 **Quit** 或关闭小窗 | 停止并等待工作线程退出，清除本次会话。 |

离开管理器时会关闭尚未提交的表单。最后一个任务完成后，小窗仍保留，方便重新打开管理器检查结果。

## 实现与检查

[应用入口](../../settings_download_demo.cpp) 持有跨窗口的[任务队列](../../download_manager/queue.cpp)。一个工作线程同时推进各个运行中的模拟任务，只通知修订变化。[管理器](../../download_manager/manager.cpp) 根据快照更新列表。任务状态或整数百分比变化时才更新对应行，状态栏和进度条通过[值绑定](../../../source/binding/docs/zh/README.md)更新。[对话框](../../download_manager/add_dialog.cpp) 使用另一个 `MainWindows` 承载公共控件。窗口回调无需等待工作线程退出。

```powershell
cmake --build --preset release --target view_ferry_download_queue_test
ctest --preset release -R 'examples\.(download_queue|settings_download)'
build\release\view_ferry_download_queue_test.exe --cadence
```

队列测试覆盖调度、并发提交和重试。管理器的 `--smoke` 在隐藏窗口中加速模拟任务，验证表单、菜单、设置、重排、关窗竞态和重新绑定。`--cadence` 以 16 毫秒为目标间隔，测量工作线程 100 次更新的平均间隔。该值不代表实际画面帧率。

`--smoke-keyboard` 向当前进程自己的窗口定向发送按键。两种后端均检查双向焦点
顺序、字段校验、队列内容、防重复提交、取消和下次打开的默认值。Windows 用例还
会输入 Unicode 路径。X11 用例通过镜像列表验证列表打开时回车和 Esc 优先操作列表。

`--smoke-popup-close` 会显示管理器和新建任务表单，向 Mirror 控件投递 F4，确认
列表展开后通过原生窗口消息关闭管理器。CTest 要求表单和进程在 30 秒内退出。

Linux 测试在独立的 Xvfb 显示上运行。

```sh
xvfb-run -a -s '-screen 0 1280x960x24 -nolisten tcp -noreset' \
  ctest --preset linux-release -R 'examples\.settings_download'
```
