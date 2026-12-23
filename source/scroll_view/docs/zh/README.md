# ScrollView

`ViewFerry::ScrollView` 通过裁剪后的视口呈现一个由应用借用的内容控件。
第一版公共合同把视口尺寸、内容范围和滚动偏移分开表达。

```cpp
view_ferry::ScrollView view;
view.set_content_size({1200, 800});
view.set_scroll_offset({240, 160});
view.set_content(content);
```

内容控件仍然由应用拥有，`set_content()` 不转移所有权。应用需要让内容对象一直存活，
直到 `clear_content()` 完成并且视图不再使用它。

两个轴的偏移都会限制在有效范围内。最大偏移是内容范围减去视口范围，内容小于视口时
使用零。内容子控件使用限制后的负偏移定位。

控件挂载后以及状态成功变化后，通过 observation host 发布 `content_width`、
`content_height`、`offset_x`、`offset_y` 和 `has_content`。

内容挂载、几何变化和解除都在所属窗口线程执行。关闭或清空会让旧内容 generation 的
排队操作失效。滚动只改变几何，不改变仍然挂载的后代焦点，因此后代焦点可以保持。
