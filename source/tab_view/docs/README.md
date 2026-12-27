# TabView

**English** · [简体中文](zh/README.md)

`view_ferry::TabView` manages borrowed page controls and exposes a selected
page index. Register pages before or after attachment. The selected page is
shown, and the other pages are hidden. A program can clear the selection with
`set_current_index(TabView::NO_SELECTION)`.

Each page fills the area below the tab strip. Resizing the TabView updates
the geometry of every page, including hidden pages. The strip grows for
larger theme fonts and spacing. A window shorter than the strip clips the
page below it until there is room.

Win32 and Linux X11 show the UTF-8 page titles in a strip with evenly divided tabs. Long
titles are truncated with an ellipsis when space permits. Click a title to
select its page. Dragging outside the original tab, losing mouse capture, or
losing focus cancels the pending click. When TabView has keyboard focus, Left
and Right select adjacent pages and wrap at the ends. Home and End select the
first and last page. Disabling TabView suppresses both forms of input.

Programmatic selection can move focus from content in the old page back to
the tab strip. The application owns the page objects. Remove a page or detach
TabView before destroying that page, and register the pages again after detach
if you plan to reattach the TabView.

## User selection

Override the protected `virtual void on_selection_edited(std::size_t index) noexcept`
to handle local selection changes from a tab click, arrow keys,
Home or End. It runs on the owning UI thread after the new page is visible
and the selection has been published. The callback can query or set the
index again. Programmatic changes, reselecting the current tab, cancelled
presses and disabled input leave the callback silent. Recompile derived
controls after updating the virtual interface.
