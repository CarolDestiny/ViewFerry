# Label

`view_ferry::Label` is a lightweight text display control. Its public API stores
validated UTF-8 text and remains independent of the active rendering backend.

```cpp
view_ferry::Label label;
label.set_text("Ready");
label.set_style(view_ferry::LabelStyle::HEADING);
std::string text;
label.text(text);
```

The Win32 backend draws the text with DirectWrite through the control's
Direct2D render target. The control uses the observation type `label` and
publishes its committed text as the `text` property.

`LabelStyle::BODY` uses the theme's normal size and text color.
`TITLE` uses 1.5 times the base size, and `HEADING` uses 1.2 times the
base size. `MUTED` uses the base size and the theme's muted color.
`set_style` rejects invalid enumerator values, and `style` returns the current
style. Both operations may be called before or after attachment. While
attached they complete on the window UI thread before returning.

Use `measure(available_width, size)` to measure wrapped text with the current
font and horizontal theme spacing. Successful changes to the text or style
request a layout pass when the label is attached.
