# Slider

`ViewFerry::Slider` exposes an integer range, value, step, and orientation.
Values are clamped to the range. Keyboard arrows move by the configured step
when the control is attached and focused. Mouse clicks map to the range, and a
left-button drag keeps updating the value until release or capture loss.

The public header is independent from Win32 and Direct2D. Attached controls
publish `minimum`, `maximum`, `value`, `step`, and `orientation` properties.
