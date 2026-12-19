# QuickShareCN

Windows 11 x64 临时文件分享工具 · v0.1.0

使用原生 Win32 和官方 storageto CLI v0.5.0。按需启动，关闭退出。无需账户，默认保留一天，不保存历史。

## 使用

1. 在 [Actions](https://github.com/duanap/QuickShareCN/actions/workflows/windows.yml) 下载成功构建的 QuickShareCN-0.1.0-win-x64，完整解压到固定文件夹。
2. 打开 QuickShareCN.exe，拖入或选择一个或多个文件。多选生成一个合集。
3. 核对全部文件，选择 1 至 7 天有效期和下载次数，点击“开始分享”。成功后程序会复制链接并尝试显示系统通知。通知可能被 Windows 设置抑制。
4. 可选运行 Enable-SendTo.cmd，随后在资源管理器选中文件，右键 → 显示更多选项 → 发送到 → QuickShareCN。移动文件夹后重新运行。移除入口请运行 Disable-SendTo.cmd。

## 注意

- 文件会发给第三方 [storage.to](https://storage.to/terms)，持有链接即可访问。请勿上传私密资料。链接可能进入系统剪贴板历史。
- 只接受非空普通文件，最大 25 GB。拒绝 exe、scr、com、pif、apk、ipa 及含方括号的路径，避免 CLI 通配符误选。服务端可能另有限制。
- 合集按文件数显示进度，下载限制对各文件及整包分别计数。单件速度根据 CLI 进度估算，短任务可能直接结束。
- 取消会终止本地 CLI，无法保证清除远端分片。错误时不自动重传。无跨重启续传、历史或远端删除功能。
- 程序未签名。Windows 实机交互和真实下载仍需验证。离线测试不会上传文件。

## 构建

Windows 11 x64，Visual Studio 2022 桌面 C++ 工具、Windows SDK、PowerShell 7。在项目目录运行 pwsh -File ./build.ps1。脚本执行核心测试和 CLI 输出解析测试，下载并核验官方 ZIP 和 EXE，产物写入 dist。发布前请用无敏感内容的中文文件测试多选、复制、取消和下载。

MIT · 第三方许可见 NOTICE.txt。
