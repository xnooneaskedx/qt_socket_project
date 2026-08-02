# 项目文件清单与功能概览

以下是您需要手动创建和填充的文件列表，以及它们在项目中扮演的角色和功能。

## 开发环境
- 操作系统：Ubuntu 20.04
- Qt 版本：Qt 5.12
- C++17
- 构建系统：qmake

## 开发步骤
1. 先实现最小可运行版本（TCP Echo Server + TCP Client，能连上、发消息、回显）。  
2. 再逐步增加：心跳、错误处理、UDP 模块。  
3. 最后优化：重连机制、数据包格式化（JSON）。  



```
qt_socket_project/  <-- 这是您的项目根目录，在Qt Creator中创建项目时会自动生成。
├── qt_socket_project.pro  <-- Qt 项目配置文件
│   功能：这个文件是Qt项目的核心配置文件。它告诉Qt Creator和qmake如何构建您的项目，包括：
│       - 包含哪些源文件 (.cpp) 和头文件 (.h)。
│       - 需要链接哪些Qt模块 (如 core, network, gui, widgets)。
│       - 项目的名称 (TARGET)。
│       - 编译选项 (CONFIG)。
│   作用：它是整个项目的“蓝图”，定义了项目的结构和编译规则。
│
├── main.cpp             <-- 主应用程序入口文件
│   功能：包含程序的 `main` 函数，是程序执行的起点。它负责：
│       - 初始化Qt应用程序。
│       - 创建 `TcpServer` 实例并启动服务器。
│       - 创建 `TcpClient` 实例并连接到服务器。
│       - 创建 `UdpSocket` 实例并绑定端口。
│       - 连接各个组件的信号和槽，实现基本的通信逻辑演示。
│       - 启动Qt事件循环 (`a.exec()`)，使程序能够响应事件。
│   作用：作为整个应用程序的启动器和协调者，演示了各个Socket组件如何协同工作。
│
├── tcpserver.h          <-- TCP服务器类的头文件
│   功能：定义 `TcpServer` 类的接口。它声明了：
│       - `TcpServer` 类的构造函数和析构函数。
│       - 启动和停止服务器的方法 (`startServer`, `stopServer`)。
│       - 处理新连接 (`incomingConnection`)、数据读取 (`readyRead`) 和客户端断开连接 (`disconnected`) 的槽函数。
│       - 发送新消息 (`newMessage`)、客户端连接 (`clientConnected`) 和客户端断开连接 (`clientDisconnected`) 的信号。
│       - 内部数据成员 (如 `_sockets` 列表用于管理客户端连接，`_nextBlockSize` 用于处理数据包)。
│   作用：提供 `TcpServer` 类的公共接口和私有成员的声明，供其他文件（特别是 `tcpserver.cpp` 和 `main.cpp`）使用。
│
├── tcpserver.cpp        <-- TCP服务器类的源文件
│   功能：实现 `TcpServer` 类中声明的所有方法和槽函数。它包含了：
│       - 服务器的启动和停止逻辑。
│       - 如何接受新的TCP连接并创建 `QTcpSocket` 实例。
│       - 如何从 `QTcpSocket` 读取数据，并根据自定义协议解析数据包。
│       - 如何处理客户端的断开连接。
│       - `processPacket` 函数用于根据数据包类型分发处理接收到的数据。
│   作用：实现了TCP服务器的实际业务逻辑和通信处理。
│
├── tcpclient.h          <-- TCP客户端类的头文件
│   功能：定义 `TcpClient` 类的接口。它声明了：
│       - `TcpClient` 类的构造函数和析构函数。
│       - 连接和断开服务器的方法 (`connectToServer`, `disconnectFromServer`)。
│       - 发送文本消息的方法 (`sendTextMessage`)。
│       - 处理连接成功 (`onConnected`)、断开连接 (`onDisconnected`)、数据读取 (`readyRead`) 和错误 (`onError`) 的槽函数。
│       - 发送连接成功 (`connected`)、断开连接 (`disconnected`)、新消息 (`newMessage`) 和错误 (`errorOccurred`) 的信号。
│       - 心跳机制相关的定时器和标志 (`_heartbeatTimer`, `_heartbeatCheckTimer`, `_heartbeatReceived`)。
│   作用：提供 `TcpClient` 类的公共接口和私有成员的声明，供 `tcpclient.cpp` 和 `main.cpp` 使用。
│
├── tcpclient.cpp        <-- TCP客户端类的源文件
│   功能：实现 `TcpClient` 类中声明的所有方法和槽函数。它包含了：
│       - 客户端连接到服务器的逻辑。
│       - 如何向服务器发送数据，并封装成自定义数据包格式。
│       - 如何从服务器接收数据并解析数据包。
│       - 心跳机制的实现，包括定期发送心跳请求和检查心跳响应。
│       - 错误处理和重连逻辑。
│   作用：实现了TCP客户端的实际通信逻辑和连接管理。
│
├── udpsocket.h          <-- UDP套接字类的头文件
│   功能：定义 `UdpSocket` 类的接口。它声明了：
│       - `UdpSocket` 类的构造函数和析构函数。
│       - 绑定端口的方法 (`bindSocket`)。
│       - 发送UDP数据报的方法 (`sendMessage`)。
│       - 处理待处理数据报 (`readPendingDatagrams`) 的槽函数。
│       - 发送接收到数据报 (`readyRead`) 的信号。
│   作用：提供 `UdpSocket` 类的公共接口和私有成员的声明，供 `udpsocket.cpp` 和 `main.cpp` 使用。
│
└── udpsocket.cpp        <-- UDP套接字类的源文件
    功能：实现 `UdpSocket` 类中声明的所有方法和槽函数。它包含了：
        - 如何绑定UDP套接字到指定端口。
        - 如何发送UDP数据报到指定地址和端口。
        - 如何从UDP套接字读取待处理的数据报。
    作用：实现了UDP通信的实际发送和接收逻辑。
```

**文件路径说明：**

所有这些 `.pro`, `.cpp`, `.h` 文件都应该直接放在您在Qt Creator中创建的 `qt_socket_project` 项目的根目录下。当您在Qt Creator中创建新文件时，它通常会默认将文件保存到当前项目的根目录，您只需要确认一下即可。


扩展功能（后续）
1. **视频通话**
   - 使用 Qt Multimedia (QCamera, QVideoSink) 获取摄像头画面。
   - 将帧压缩（JPEG/H264）后通过 TCP/UDP 传输。
   - 在客户端显示接收到的视频流。

2. **音频通话**
   - 使用 QAudioInput / QAudioOutput。
   - 实时采集麦克风音频并传输，另一端播放。

3. **文件传输**
   - 协议：先发送文件头（文件名、大小），再分块发送数据。
   - 支持断点续传和进度条。

4. **设备数据传输**
   - 格式：JSON，例如：
     ```json
     { "msg_type":"sensor", "payload": {"temp":36.5, "pressure":102.3} }
     ```
   - 在客户端界面实时显示。

