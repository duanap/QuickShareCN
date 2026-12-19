# QuickShareCN

[![Windows CI](https://github.com/duanap/QuickShareCN/actions/workflows/ci.yml/badge.svg)](https://github.com/duanap/QuickShareCN/actions/workflows/ci.yml)

Windows 11 x64 临时文件分享工具。使用 C++20、Win32 和系统 GDI+，无需安装 WebView、Go 或后台服务。关闭窗口后退出。

[下载预发行版](https://github.com/duanap/QuickShareCN/releases) · [中文更新日志](CHANGELOG.md) · [实机检查](docs/testing.md) · [反馈问题](https://github.com/duanap/QuickShareCN/issues/new/choose)

## 软件截图

<img src="docs/screenshots/quicksharecn-win11.png" alt="QuickShareCN 深色模式的主窗口，显示拖放区域及分享设置" width="560">

Windows 11 实机截图（v0.2.0-rc.1）。

## 开始使用

1. 下载以 win-x64.zip 结尾的便携包并完整解压。将 QuickShareCN.exe 与 storageto.exe 放在同一目录，打开前者。
2. 拖入文件或按 Ctrl+O。右侧 × 仅从清单移除文件，不删除原件。窗口可从四边或四角拖大；列表会随高度显示更多文件，放不下的内容可滚轮或上下键浏览。
3. 选择有效期和下载次数，核对清单后点击“开始分享”。多选生成合集。单文件显示估算带宽；合集显示已完成项数和平均项/秒或项/分钟，不把项数当作字节带宽。
4. 成功后链接会自动复制，也可以按 Ctrl+C、扫码，或点“保存二维码”导出本机 PNG。点击“继续分享”清空本次结果。
5. 标题栏的“分享历史”（Ctrl+H）可查看、复制和打开已经成功生成的链接，也可清空本机记录。

## 资源管理器入口

运行 Enable-SendTo.cmd，右键选中文件 → 显示更多选项 → 发送到 → QuickShareCN。移动目录后需重新运行。删除目录前运行 Disable-SendTo.cmd 移除入口。

## 隐私与限制

- 分享历史只保存成功链接、分享时间、到期时间和文件数量，使用当前 Windows 用户加密，最多 100 条。不保存文件名、路径或管理凭据；打开历史时清理过期记录。清空历史不会删除线上文件。

- 通过 [storageto v0.5.0](https://github.com/storageto/cli/releases/tag/v0.5.0) 无持久访客标识上传。文件发送至 [storage.to](https://storage.to/terms)，持有链接或二维码的人可以访问。剪贴板历史可能保存链接。
- 默认一天，下载不限。合集的各文件与整包分别计数。服务端可另有限制。只接受非空普通文件，最大 25 GB。拒绝 exe、scr、com、pif、apk、ipa 和含方括号的路径，防止 CLI 通配符误选。
- 取消只终止本地进程。失败或取消后，远端可能仍有数据。不会自动重传，也不提供远端删除或跨重启续传。
- 程序未签名。发布包可通过 PowerShell 的 Get-FileHash 与 SHA256SUMS.txt 比对。

## 构建与发布

在 Windows x64 安装 Visual Studio 2022 C++ 桌面开发工具、Windows SDK 和 PowerShell 7，运行 `pwsh -File scripts/build.ps1`。产物在 dist。构建会下载并校验固定版本的官方 CLI，离线测试不上传用户文件。

src 存放程序及界面，resources 存放图标和资源模板，tests 存放核心测试。VERSION 决定版本资源与打包名称。仅当 .github/preview 明确指定同一预发行标签且 main 推送的 CI 成功时，发布工作流才使用对应构建产物创建预发行版。

[MIT](LICENSE) · [第三方许可](licenses) · [二维码生成器](https://github.com/nayuki/QR-Code-generator) · [GitHub 图标](https://github.com/primer/octicons)
