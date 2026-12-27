# Image

`view_ferry::Image` 保存进程内的 BGRA8 预乘像素快照。公共合同独立于 Win32、Direct2D
和文件解码器。

```cpp
view_ferry::Image image;
image.set_pixels({2, 2}, pixels);
```

`set_pixels()` 会复制恰好 `width * height * 4` 个字节。尺寸或缓冲区大小无效时保留当前
图像。`clear()` 清除快照。Win32 后端通过 Direct2D 把快照拉伸到控件边界。observation
发布 `image_width`、`image_height` 和 `has_image`。

X11 后端用 Cairo 双线性缩放像素快照，透明区域显示主题背景。替换或清除图片会请求重绘。
