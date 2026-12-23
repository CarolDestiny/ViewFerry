# ComboBox

`ViewFerry::ComboBox` stores a UTF-8 item snapshot and a current selection.
`NO_SELECTION` represents an empty selection. Items and selection can be read
and written while detached or attached.

The control has an explicit editable flag. Read-only instances reject
`set_text()`. Editable instances accept validated UTF-8 text and clear the
selection when the text does not match an item. Matching text selects its item.
The first backend draws the current text and a drop-down indicator. A click
cycles through the item snapshot, and arrow keys select the previous or next
item. A native popup and editable text input remain follow-up work.
