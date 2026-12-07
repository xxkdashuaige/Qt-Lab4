# 实验四 多线程聊天室

## 运行

在 Qt Creator 打开 `Lab4.pro`，选择本机的 Qt 6.11.2 MinGW 64-bit 套件并构建全部子项目。也可以直接使用压缩包 `Windows` 目录内的 Windows x64 程序，该目录中的 DLL 和插件需要与两个 EXE 一起保留。

1. 启动 `Lab4Server.exe`，选择监听端口并点击“启动服务器”。默认端口为 45454。
2. 启动三个 `Lab4Client.exe` 实例。每个实例使用服务器地址 `127.0.0.1`、相同端口和不同昵称，然后点击“加入聊天室”。
3. 发送目标选“所有人”时作广播，发送者也收到服务端回发。选择在线成员时使用私聊，只有发送者和接收者能看到。
4. 点击客户端“退出”可主动离开。退出后，其他端的在线成员列表会更新。停止服务器后，客户端显示连接已断开，服务器重新启动后可再次加入。

服务端可用 `--port 0 --log-file server.log` 自动选择端口并将日志写入 UTF-8 文件。

## 工程与线程

- `Lab4.pro` 使用 qmake `subdirs` 组织 `server` 和 `client` 子项目，二者共享 `common` 中的协议。
- 服务端界面运行在 GUI 线程。作为 `QTcpServer` 子类的 `RoomServer` 经 `moveToThread` 移至聊天室线程，由它维护在线列表和消息顺序。
- 每条接受的连接通过 `ConnectionThread::run()` 在工作线程创建并使用自己的 `QTcpSocket`。跨线程通过队列连接传递 JSON、序列化帧和状态。连接结束后归还 `QSemaphore` 的名额，允许最多 32 条并存连接。
- 协议使用换行分隔 UTF-8 JSON。收发双方通过缓冲区处理 TCP 拆包与粘包。发送者依据服务端回执显示消息。

## 复测

将以下路径替换成实际位置。测试使用回环地址和临时端口。

```powershell
python tests/tcp_integration.py ../Windows/Lab4Server.exe tcp-retest.log
```

界面测试工程为 `tests/gui-smoke/gui-smoke.pro`。用同一个 Qt 套件编译后运行 `Lab4GuiSmoke.exe`。它会验证端口占用、三端广播和私聊、主动退出、停服提示、连接失败与重连。设置 `LAB4_SCREENSHOTS` 为输出目录可保存实际窗口截图。在无桌面模式下可设置 `QT_QPA_PLATFORM=offscreen`，Windows 中文字体可从 `QT_QPA_FONTDIR=C:\Windows\Fonts` 加载。

压缩包中的 `Lab4-history.bundle` 保存本地 Git 提交历史。可以解包后使用 `git clone Lab4-history.bundle Lab4-git` 获取可操作的仓库。
