# RadioButton

`ViewFerry::RadioButton` is a selectable text control. Activation sets its
checked state to true. Group exclusivity is owned by application code or a
future group controller, so this control never changes an unrelated instance.
It exposes UTF-8 label text and a checked value through synchronous,
thread-safe requests. The Win32 backend draws the radio mark and label with
Direct2D and DirectWrite.

The observation type is `radio_button`. Attached controls publish `text` and
`checked` properties.
