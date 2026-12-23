# Label

`ViewFerry::Label` is a lightweight text display control. Its public API stores
validated UTF-8 text and remains independent of the active rendering backend.

```cpp
view_ferry::Label label;
label.set_text("Ready");
std::string text;
label.text(text);
```

The Win32 backend draws the text with DirectWrite through the control's
Direct2D render target. The control uses the observation type `label` and
publishes its committed text as the `text` property.
