# StatusBar

`ViewFerry::StatusBar` displays a short UTF-8 message and an optional 0..100
progress indicator. Its public API remains independent of Win32 and Direct2D.

The control publishes `text`, `progress`, and `progress_visible` observation
properties. Progress values above 100 are clamped.
