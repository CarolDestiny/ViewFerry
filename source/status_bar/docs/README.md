# StatusBar

`view_ferry::StatusBar` displays a short UTF-8 message and an optional 0..100
progress indicator. Its public API remains independent of Win32 and Direct2D.

The control publishes `text`, `progress`, and `progress_visible` observation
properties. Progress values above 100 are clamped.

On X11, Pango draws the status text and Cairo draws the accent stripe along the bottom. Hiding progress retains the current value.
