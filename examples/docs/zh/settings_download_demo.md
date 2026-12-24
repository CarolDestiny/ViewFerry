# 设置与下载示例

**简体中文** · [English](../settings_download_demo.md)

在仓库根目录构建并运行。

```powershell
cmake --preset release
cmake --build --preset release --target view_ferry_settings_download_demo
build\release\view_ferry_settings_download_demo.exe
```

填写目标路径，输入镜像名或按 F4 选择镜像，再选择优先级和重试偏好。每次启动都记录当时的设置。模拟任务按固定间隔推进，优先级和重试仅用于记录。示例不访问网络或文件系统。

[示例源码](../../settings_download_demo.cpp) 只用公共控件组合界面。[值绑定](../../../source/binding/docs/zh/README.md) 将状态和进度分别传给标签和进度条。工作线程把完成记录插入 `MutableItemModel`，`ListView` 自动更新。任务结束后按钮会重新启用。

运行 `ctest --preset release -R examples.settings_download` 会执行隐藏窗口的 `--smoke` 测试，检查自定义镜像、最终进度、状态文字和历史记录。
