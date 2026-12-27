# 自绘控件的共享数据

[English](../shared_control.md) · **简体中文**

`view_ferry::SharedControl` 在 [`Control`](README.md) 的基础上提供命名字符串字段，
自绘控件可在 `on_draw_shared()` 中使用这些字段。主机观察到的字段名带有前缀，
例如 `peak` 对应 `data.peak`。主机分享这些属性时沿用既有的
[观察策略](../../../observation/docs/zh/README.md)。

包含 [`<view_ferry/shared_control.hpp>`](../../include/view_ferry/shared_control.hpp)
并链接 [`ViewFerry::control`](../../CMakeLists.txt)。

## API 索引

| API | 用途 |
| --- | --- |
| `SharedControl`、`SharedFields` | 自绘控件基类和从本地字段名到 UTF-8 值的映射 |
| `SHARED_FIELD_PREFIX`、`MAX_SHARED_FIELDS` | 观察属性名前缀 `"data."` 和每控件 256 个字段的上限 |
| `valid_shared_field()` | 校验本地字段名和字段值 |
| `set_field()`、`fields()` | 写入字段或复制当前映射 |
| `on_draw_shared()` | 通过只读快照绘制 |

## 使用说明

字段映射初始为空，挂载前即可读写。窗口每次成功挂载时都会发布已有字段。
控件脱离后会保留字段，供下次挂载使用。

未挂载时，读写在控件锁的保护下同步完成。挂载后，应用线程发起的操作由所属
UI 线程完成。所属 UI 线程的回调也可以调用这些接口。在 Windows 上，同步调用可能
处理其他消息。未挂载的测量回调中，仍需遵循[同一控件的重入约定](README.md#测量与主题)。
关闭期间，待执行的调用可能返回 `WINDOW_CLOSING`。调用返回前，控件和参数都必须
保持有效。销毁控件前，先拆离控件或销毁窗口，再停止所有调用方。

## API 参考

```cpp
bool valid_shared_field(const std::string& name,
                        const std::string& value) noexcept;
ErrorCode fields(SharedFields& result) const noexcept;
ErrorCode set_field(const std::string& name, const std::string& value) noexcept;
virtual void on_draw_shared(const ControlDrawEvent& event,
                            const SharedFields& fields) noexcept = 0;
```

`valid_shared_field()` 接受 1 至 63 个 ASCII 字节的本地字段名，可用字符为
`[a-zA-Z0-9_.-]`。值必须是有效的 UTF-8，最多 64 KiB，且不能包含 NUL 字节。
空字符串是有效值，可以用来创建字段。传入本地字段名时省略观察前缀。

`set_field()` 是受保护成员。输入无效或新增字段超过上限时返回
`INVALID_ARGUMENT`。达到上限后，仍可更新已有字段。重复写入相同的字段名和值
会返回 `SUCCESS`，也不会增加观察修订号。内存分配失败返回 `OUT_OF_MEMORY`。
更新失败时，已有字段保持原值。字段提交到本地和所属窗口的观察树后，控件会尝试
请求重绘，接口结果反映字段是否提交成功。需要单独检查重绘请求时，调用
[`invalidate()`](README.md#回调)。分享整个控件树仍受传输大小限制。

`fields()` 复制当前映射，键为本地字段名。失败时保留 `result` 的原值。
复制失败或构造时无法分配内部状态会返回 `OUT_OF_MEMORY`。

`on_draw_shared()` 收到开始本次绘制时的字段。快照和绘制事件仅在回调返回前有效。
如果回调执行期间成功更新字段，下一次绘制和随后的 `fields()` 查询可读取新值。

## 示例

在支持原生后端的平台上，用 `ViewFerry::control` 和 `ViewFerry::main_windows`
构建下面的程序。它绘制一段信号条，并把选定的状态发布为 `data.peak`。

```cpp
#include <view_ferry/main_windows.hpp>
#include <view_ferry/shared_control.hpp>

using namespace view_ferry;

class Meter final : public SharedControl {
public:
    using SharedControl::set_field;

private:
    const char* on_observation_type() const noexcept override {
        return "example_meter";
    }

    void on_draw_shared(const ControlDrawEvent& event,
                        const SharedFields& fields) noexcept override {
        bool high = false;
        for (const auto& field : fields) {
            if (field.first == "peak") {
                high = field.second == "high";
            }
        }
        const int width = high ? event.size.width : event.size.width / 3;
        (void)event.context.fill_rect({0, 0, width, event.size.height},
                                      {45, 112, 213, 255});
    }
};

int main() {
    constexpr auto OK = ErrorCode::SUCCESS;
    Meter meter;
    MainWindows window;
    if (meter.set_field("peak", "high") != OK ||
        meter.set_position({16, 16}) != OK ||
        meter.set_size({128, 24}) != OK || window.construct() != OK ||
        window.attach(meter) != OK || window.show() != OK) {
        return 1;
    }
    return window.wait_closed() == OK && window.destruct() == OK ? 0 : 1;
}
```
