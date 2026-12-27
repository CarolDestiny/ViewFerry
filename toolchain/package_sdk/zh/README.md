# 打包已安装的 SDK

[English](../README.md) · **简体中文**

`package_sdk.py` 只依赖 Python 3.9 及以上版本的标准库。输入目录是干净的
[CMake 安装前缀](../../../docs/zh/quick_start.md)。工具检查 CMake 导出、ViewFerry 许可证、
声明文件和公共头文件。生成压缩包和 `.sha256` 文件后，重新打开压缩包，逐个与安装目录的文件比对。
整个过程不运行图形程序，也不发布任何文件。

## Windows

```powershell
$sdk = Join-Path $PWD 'build\ViewFerry SDK'
$pack = 'toolchain/package_sdk/package_sdk.py'
python -B $pack $sdk --output build/ViewFerry.zip
python -B $pack $sdk --verify build/ViewFerry.zip
```

Windows 包中含有 `view_ferry_remote.exe` 时，需要同时提供链接的 OpenSSL 版本对应的许可证。
可以将许可文本放在安装树的 `share/licenses/OpenSSL/LICENSE`，也可以在上述两条命令末尾都添加
`--openssl-license 路径`，让工具只向归档添加一份副本。vcpkg 一般将许可证放在所选 triplet
的 `share/openssl/copyright` 文件中。普通本地构建无需 OpenSSL。

## Linux

```bash
sdk="$PWD/build/ViewFerry X11 SDK"
pack=toolchain/package_sdk/package_sdk.py
python3 -B "$pack" "$sdk" --output build/ViewFerry.tar.gz
python3 -B "$pack" "$sdk" --verify build/ViewFerry.tar.gz
(cd build && sha256sum -c ViewFerry.tar.gz.sha256)
```

Linux 推荐使用 tar.gz，可保留可执行权限。GitHub Actions 会在安装目录迁移后做同样的打包和比对。
运行 `python3 -B toolchain/package_sdk/test_package_sdk.py` 可验证测试样本，无需 GUI 或已安装的 SDK。

## 检查内容

- 检查相对路径、普通文件、重复文件名以及大小写或 Unicode 规范化后的名称冲突。拒绝链接和重解析点。
- 检查构建缓存、常见证书和密钥文件名、嵌入文件的 PEM 标记。这些规则覆盖常见误打包情况，
  分发前仍应使用独立安装目录并核对内容。
- 检查每个文件的尺寸、SHA-256、归档中的文件清单、可执行权限和配套的校验文件。
  校验文件可用于识别意外变化。
- 输出的两个文件必须位于安装树外，工具拒绝覆盖已有文件。省略 `--output` 时，默认把压缩包放在
  安装目录旁边。请把每个包解压到独立目录，使用该目录作为 `CMAKE_PREFIX_PATH`。
  解压后的顶层包含 `include`、`lib` 和 `share`。
