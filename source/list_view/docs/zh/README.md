# ListView

`ViewFerry::ListView` 展示 `ItemModel` 的当前快照。模型由调用方借用，必须比 ListView
绑定存活更久。模型回调会重新加载快照，并使所属 UI 线程上的控件失效。

公共合同支持设置模型、显式刷新、选择和读取当前项目。空列表或未选择时使用
`NO_SELECTION`。
