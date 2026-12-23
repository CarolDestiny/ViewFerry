# ScrollView

`ViewFerry::ScrollView` presents one borrowed content control through a
clipped viewport. The first public contract separates the viewport size,
content extent, and scroll offset.

```cpp
view_ferry::ScrollView view;
view.set_content_size({1200, 800});
view.set_scroll_offset({240, 160});
view.set_content(content);
```

The content control remains owned by the application. `set_content()` does not
transfer ownership. The application keeps the content object alive until
`clear_content()` completes and the view no longer uses it.

The offset is clamped independently on both axes. The maximum offset is the
content extent minus the viewport extent, with zero used when content fits in
the viewport. The content child is positioned at the negated clamped offset.

The control publishes `content_width`, `content_height`, `offset_x`,
`offset_y`, and `has_content` through the observation host after attachment and
after a successful state change.

The owning window thread performs content attachment, geometry changes, and
detachment. A close or clear operation invalidates queued operations from the
previous content generation. Scrolling changes geometry without changing the
focused descendant, so focus remains on the same child when it stays attached.
