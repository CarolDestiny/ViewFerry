# 任务站

[English](../remote_station.md) · **简体中文**

在主机窗口、控制端或 Agent 完成一项任务，主机运行同一个按钮回调并发布结果。
各端在本地绘制计数、进度条和最近 32 个采样点。授权开关仅在主机上显示。

![隔离 X11 桌面上的主机、只读窗口和控制窗口](../../../docs/media/task_station.png)

## 在本机运行演示

可选示例的程序名是 `view_ferry_remote`。如果解压后的 SDK 包含此程序，在 SDK 根目录执行以下命令。
脚本使用 Python 3.9 以上版本和 OpenSSL 3 命令行工具，生成有效期两天的临时演示证书。
Windows 上也会尝试从 Git for Windows 的安装目录查找 OpenSSL。

```powershell
python share/ViewFerry/examples/remote/demo.py
```

Linux 上请在 X11 会话里使用 `python3`。脚本在 `127.0.0.1` 选择空闲端口启动主机。
查看端按钮不可用。在主机和控制端各点击一次 **Complete task**。在主机上取消勾选
**Allow remote actions**，确认控制端无法再操作，主机本地仍可点击。
单独关闭客户端不会停止主机。关闭主机结束演示。

## 从源码构建

GUI 和公共的 `ViewFerry::remote` 分页接口均不依赖 OpenSSL。仅此可选示例链接
OpenSSL 3。启用测试时还需要 Python 和 OpenSSL 命令行工具。不同编译器和构建配置使用独立目录。

在 Windows 的 x64 MSVC 开发者终端中，将 `VCPKG_ROOT` 指向本地 vcpkg 目录并运行以下命令。

```powershell
& "$env:VCPKG_ROOT/vcpkg.exe" install openssl:x64-windows-static-md
cmake -S . -B build/remote -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DVIEW_FERRY_BUILD_REMOTE_DEMO=ON -DOPENSSL_USE_STATIC_LIBS=ON `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/remote
python examples/remote/demo.py --exe build/remote/view_ferry_remote.exe
```

Ubuntu 需要安装 [X11 开发依赖](../../../docs/zh/quick_start.md#linux-x11)
以及 `libssl-dev openssl python3`。在仓库根目录运行以下命令。

```bash
cmake -S . -B build/remote -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DVIEW_FERRY_X11=ON -DVIEW_FERRY_BUILD_REMOTE_DEMO=ON \
  -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_EXTENSIONS=OFF
cmake --build build/remote
python3 examples/remote/demo.py --exe build/remote/view_ferry_remote
```

CMake 可执行目标名是 `view_ferry_remote_demo`。要用已安装 SDK 重建示例，请把
`share/ViewFerry/examples` 作为源码目录，指定 `CMAKE_PREFIX_PATH` 并打开相同的远程示例选项。
[公共通道接口](../../../source/remote/docs/zh/README.md)也能接入其他经过认证的传输方式。

## 在不同机器之间使用

选择可信测试网络。指定主机的一个具体 IPv4 地址，证书和所有客户端都使用这个地址。
默认地址是本机回环，程序不会请求修改防火墙。把下面的 `192.168.1.20` 换成实际主机地址。
命令中的 `view_ferry_remote` 代表 `bin` 里的程序。

1. 在可信机器上的新私有目录中生成演示凭据。
2. 使用可信传输方式，每位参与者只拿自己的目录。`host` 目录包含三份已授权客户端的公钥证书、
   服务端证书与私钥，以及 CA 证书。每个客户端只拿到 CA 证书、自己的证书和私钥。
3. 在主机运行第一条程序命令，在对应客户端分别执行其余命令。分发后按实际情况调整目录路径。

```text
python share/ViewFerry/examples/remote/demo_certs.py demo-keys --address 192.168.1.20
view_ferry_remote host --address 192.168.1.20 --port 45401 --dir demo-keys/host
view_ferry_remote view --address 192.168.1.20 --port 45401 --dir demo-keys/viewer
view_ferry_remote control --address 192.168.1.20 --port 45401 --dir demo-keys/controller
view_ferry_remote session --address 192.168.1.20 --port 45401 --dir demo-keys/agent
```

手动启动主机时，默认暂停远端操作。在主机勾选 **Allow remote actions**，或启动时传入
`--allow-actions`。程序在启动或连接时读取凭据。演示凭据过期后，整套更换并重启主机。
示例不含账号服务、证书撤销列表、持久化回执或公网中继。演示私钥文件未加密，
应排除在代码仓库和发布包之外。部署实际服务时由应用管理证书、端点策略和访问权限。

| 命令 | 默认凭据 | 行为 |
|---|---|---|
| `host` | server | 持有唯一的业务状态，同时接受最多八条连接 |
| `view` | viewer | 打开本地绘制的只读副本 |
| `control` | controller | 可请求点击获准的 **Complete task** 和 **Reset counter** |
| `watch` | agent | 每次应用新页或收到心跳后在本地输出 JSON 快照，`--pages N` 限制页数 |
| `query` | agent | 输出经过过滤的 JSON 快照和 `click_targets` |
| `click --button "Complete task"` | agent | 请求一次点击并输出回执 |
| `session` | agent | 每行读取一条命令，复用 TLS 连接 |

主机验证客户端证书链，并将叶证书的 SHA-256 指纹与本地角色表匹配。客户端核对服务端的证书链和
IP 地址。适配器使用 OpenSSL 的[对端验证](https://docs.openssl.org/3.5/man3/SSL_CTX_set_verify/)
和 [IP 验证](https://docs.openssl.org/3.5/man3/X509_VERIFY_PARAM_set_flags/)。
`--identity viewer|controller|agent` 只选择本地文件，不能自行授予角色。
每个身份同时允许一条观察订阅。观察连接和命令连接可以同时使用。

## Agent 输入和断线恢复

在 `session` 中，每行输入 `query`、`complete` 或 `reset`，每条命令返回一行 JSON。
`quit` 或输入结束会退出。获准的 Agent 可以完成任务。只有控制端和本地用户能重置计数。
命令连接空闲 30 秒后主机会将其关闭，下一条命令会重新建立通道。结果未知的操作不会自动重发。

示例沿用 [VFRO/VFOB 分页格式](../../../docs/protocol/zh/observation_read_only.md)与
[VFIA 请求](../../../docs/protocol/zh/observation_interaction.md)。TLS 中的每条应用记录由
4 字节小端长度和一条消息组成。为了让不同命令行进程获得不同的操作编号，示例会在新调用前发送
`VFSQ` 及 `01 00 00 00`。主机回复同一前缀和一个非零的小端 64 位编号。
该连接上的下一次调用必须使用此编号。VFIA 使用本次任务站实例的身份，
VFRO 使用源窗口和已确认的会话游标。操作时使用 VFIA 查询返回的窗口身份，不能用观察流的窗口号代替。
回执丢失后只查询原操作的回执。遇到 `unknown`、`stale` 或 `unavailable` 时，先核对共享状态再作决定。

观察者从上次已确认的位置续传，或接受新快照。不认识的图表类型会显示为占位符。
已注册的绘制器接收过滤后的 `data.*` 字段，只执行本地安装的绘图代码。
[活动图](../../remote/activity.cpp)每次操作替换 32 个槽位中的一个。
主机不传输窗口截图或绘图程序。

[集成测试](../../test/remote_station.cpp) · [实测记录](../../../docs/measurements/zh/remote_station.md)
