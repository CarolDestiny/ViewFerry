# Image

`ViewFerry::Image` stores a small in-memory BGRA8 premultiplied pixel snapshot.
The public contract remains independent from Win32, Direct2D, and file decoders.

```cpp
view_ferry::Image image;
image.set_pixels({2, 2}, pixels);
```

`set_pixels()` copies exactly `width * height * 4` bytes. Invalid dimensions or
buffer sizes leave the current image unchanged. `clear()` removes the snapshot.
The Win32 backend stretches the snapshot to the control bounds through
Direct2D. Observation publishes `image_width`, `image_height`, and `has_image`.
