# MainWindows API

[English](../README.md) · **简体中文**

`view_ferry::MainWindows` 表示顶级窗口。**目前仅提供前置声明。** 调用方可以在声明中使用这个类型，窗口的创建、显示和关闭尚未实现。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/main_windows.hpp>`](../../include/view_ferry/main_windows.hpp) | `view_ferry` | [`ViewFerry::main_windows`](../../CMakeLists.txt) |

## 接口索引

| 分类 | 接口 | 功能 |
| --- | --- | --- |
| 类型 | [`MainWindows`](#mainwindows) | 声明指向顶级窗口的指针或引用 |

## 调用约定

- 借用窗口时，允许为空的指针用 `MainWindows*`。声明函数时，必须传入窗口的参数可以用 `MainWindows&`。
- 目前该类型尚不完整。按值定义对象、访问成员或计算 `sizeof(MainWindows)` 都需要完整的类定义。

## 接口详情

### `MainWindows`

```cpp
namespace view_ferry {
    class MainWindows;
}  // namespace view_ferry
```

这条声明只引入类型名。包含头文件不会创建窗口或启动 UI 线程。窗口线程和关闭流程的设计见[设计稿](../../../../docs/zh/design.md)。

## 使用示例

```cpp
#include <view_ferry/main_windows.hpp>

struct WindowContext {
    view_ferry::MainWindows* window = nullptr;
};
```

默认构造的 `WindowContext` 持有空指针，可以表示当前没有关联窗口。定义这个结构体无需知道 `MainWindows` 的完整布局。
