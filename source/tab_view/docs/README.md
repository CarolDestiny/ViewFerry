# TabView

`ViewFerry::TabView` manages borrowed page controls and exposes a selected page
index. Pages can be registered before the TabView is attached. The current page
is shown after attachment and other pages are hidden.

The public API keeps page ownership with the application. A page can be removed
before its control object is destroyed.
