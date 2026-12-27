# Separator

`view_ferry::Separator` draws a one-pixel visual divider. The default direction
is horizontal and can be changed before or after attachment.

```cpp
view_ferry::Separator separator;
separator.set_orientation(
    view_ferry::SeparatorOrientation::VERTICAL);
```

The Win32 backend draws the divider with Direct2D. The observation type is
`separator`, and the current direction is published as `horizontal` or
`vertical` through the `orientation` property.

On X11, the Cairo painter uses the theme border color and aligns the divider with one pixel at the center of the control.
