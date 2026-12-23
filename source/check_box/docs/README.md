# CheckBox

`ViewFerry::CheckBox` is a two-state check control. It exposes UTF-8 label text
and a checked value through synchronous, thread-safe requests. The Win32 backend
draws the box, check mark, and label with Direct2D and DirectWrite.

The observation type is `check_box`. Attached controls publish `text` and
`checked` properties.
