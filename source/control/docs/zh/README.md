# Control API

[English](../README.md) · **简体中文**

`view_ferry::Control` 是自定义控件的公共基类。现在可以派生控件，并通过基类指针管理派生对象的寿命。绘制、输入处理和窗口挂载尚未实现。

| 头文件 | 命名空间 | CMake 目标 |
| --- | --- | --- |
| [`<view_ferry/control.hpp>`](../../include/view_ferry/control.hpp) | `view_ferry` | [`ViewFerry::control`](../../CMakeLists.txt) |

## 接口索引

| 分类 | 接口 | 功能 |
| --- | --- | --- |
| 类型 | [`Control`](#control) | 为自定义控件提供公共基类 |
| 生命周期 | [`~Control()`](#析构) | 通过基类指针删除对象时调用派生类析构函数 |

## 调用约定

- 应用决定控件的所有权。可以将控件作为成员，也可以用智能指针持有。向其他对象传递引用时，所有权保持不变。
- 销毁控件前，确保其他线程和回调不会再访问它。基类本身不提供线程同步或取消回调的机制。

## 接口详情

### `Control`

通过公有继承定义控件，调用方就能用 `Control&` 或 `Control*` 访问派生对象。

```cpp
namespace view_ferry {
    class Control;
}  // namespace view_ferry

class view_ferry::Control {
public:
    virtual ~Control() noexcept = default;
};
```

### 析构

公开的虚析构函数让 `std::unique_ptr<Control>` 等持有者能正确销毁派生对象。基类析构函数执行时，派生类成员已经销毁。访问这些成员的回调必须在成员销毁前结束。

析构函数声明为 `noexcept`，派生类析构函数也不得向外抛出异常。应用需要获知清理失败时，在析构前通过显式操作报告错误。

## 使用示例

```cpp
#include <cstdio>
#include <memory>
#include <view_ferry/control.hpp>

class Button final : public view_ferry::Control {
public:
    ~Button() noexcept override { std::puts("Button destroyed"); }
};

int main() {
    std::unique_ptr<view_ferry::Control> button(new Button);
    return 0;
}
```

`button` 离开作用域时，控制台输出一次 `Button destroyed`。即使智能指针持有的是基类指针，派生类的析构函数也会执行。示例不会打开窗口。
