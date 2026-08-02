# 工业现场远程专家支持系统 - Socket通信模块

## 项目概述
这是一个完整的工业现场远程专家支持系统Socket通信模块，基于Qt 5.12开发，支持TCP/UDP通信、SSL/TLS加密、多媒体传输、用户认证、会话管理、工单系统和实时协作标注等功能。

## 系统要求
- **操作系统**: Ubuntu 20.04 或其他Linux发行版
- **Qt版本**: Qt 5.12 或更高版本  
- **编译器**: 支持C++17的编译器
- **多媒体设备**: 摄像头和音频设备（可选）
- **网络**: TCP/UDP网络通信支持

## 安装依赖

### Ubuntu/Debian系统
```bash
# 安装Qt开发环境和多媒体支持
sudo apt update
sudo apt install qt5-qmake qtbase5-dev qtmultimedia5-dev

# 安装编译工具
sudo apt install build-essential

# 可选：安装SSL开发库（用于加密通信）
sudo apt install libssl-dev

# 可选：安装多媒体测试工具
sudo apt install v4l-utils pavucontrol alsa-utils
```

## 编译和运行

### 1. 基本编译
```bash
cd qt_socket_project
qmake
make
```

### 2. 运行选项
```bash
# 默认模式：同时运行服务器和客户端演示
./qt_socket_project

# 仅服务器模式
./qt_socket_project --server --port 8080

# 仅客户端模式  
./qt_socket_project --client --host 192.168.1.100 --port 8080

# 启用SSL加密
./qt_socket_project --secure

# 显示帮助
./qt_socket_project --help
```

### 3. 使用测试脚本
```bash
chmod +x test_project.sh
./test_project.sh
```

## 核心功能模块

### ✅ 基础通信功能
1. **TCP服务器 (TcpServer)**
   - 多客户端并发连接支持
   - 自定义数据包协议
   - 心跳保活机制（30秒间隔）
   - 自动重连功能
   - 消息回显和广播

2. **TCP客户端 (TcpClient)**
   - 自动重连机制（最多10次重试）
   - 心跳检测和超时处理
   - 完整的错误处理和状态管理
   - 支持长连接和断线重连

3. **UDP通信 (UdpSocket)**
   - 数据报收发功能
   - 支持点对点和广播通信
   - 消息回显功能

### ✅ 安全通信模块
4. **SSL/TLS加密 (SecureConnection)**
   - 支持TLS 1.2/1.3加密协议
   - 证书验证和管理
   - 多种安全级别配置
   - 双向认证支持
   - 强加密套件enforcing

### ✅ 工业应用扩展功能

#### 用户认证与权限管理 (UserAuthentication)
- **三级用户角色**: 现场人员、远程专家、管理员
- **安全认证**: 密码哈希、会话令牌、权限矩阵
- **会话管理**: 登录/登出、在线状态跟踪
- **权限控制**: 基于角色的操作权限验证

#### 专家会话管理 (SessionManager)  
- **支持请求系统**: 创建、分配、跟踪支持请求
- **专家自动分配**: 基于专业领域和工作负载的智能分配
- **会话状态管理**: 连接、活跃、暂停、关闭状态跟踪
- **会话历史**: 完整的会话记录和追溯

#### 工单票务系统 (TicketSystem)
- **工单生命周期**: 创建→处理中→已解决→关闭→重开
- **优先级管理**: 5级优先级（低、普通、高、严重、紧急）
- **分类体系**: 设备故障、工艺问题、安全关注等8大类
- **附件系统**: 支持文件附件上传和管理
- **评论系统**: 内部和客户可见评论
- **搜索功能**: 基于关键词的全文搜索
- **统计报表**: 工单统计和用户工作负载分析

#### 实时协作标注 (AnnotationCollaboration)
- **多种标注类型**: 箭头、圆圈、矩形、文本、标记点等10种类型
- **协作光标**: 实时显示其他用户的鼠标位置
- **图层管理**: Z顺序管理和可见性控制
- **快照功能**: 标注状态保存和恢复
- **权限控制**: 基于用户角色的标注权限
- **渲染引擎**: 高性能的标注渲染和缓存

### ✅ 多媒体通信功能

#### 文件传输系统 (FileTransfer)
- **任意文件类型**: 支持图片、视频、文档等所有文件格式
- **传输可靠性**: SHA256完整性校验、传输进度监控
- **断点续传**: 支持中断恢复和分块传输
- **文件管理**: 自动重命名、下载目录管理
- **MIME类型检测**: 自动识别文件类型

#### 视频通话功能 (VideoCall)
- **视频捕获**: 摄像头画面捕获（640x480@15FPS）
- **视频压缩**: JPEG压缩优化传输效率
- **实时传输**: 低延迟视频流传输
- **设备检测**: 自动检测和配置摄像头设备

#### 音频通话功能 (AudioCall)
- **音频捕获**: 麦克风音频采集（16kHz单声道）
- **实时播放**: 低延迟音频流播放
- **音量控制**: 输入输出音量独立调节
- **音频电平**: 实时音频电平监控
- **回声处理**: 音频处理和优化

## 消息协议设计

系统使用自定义二进制协议，支持30+种消息类型：

```
消息格式: [数据长度:4字节] [消息类型:1字节] [JSON数据:N字节]

消息类型分类:
- 01-03: 基础通信（文本、心跳）
- 04-07: 多媒体传输（文件、视频、音频）  
- 08-14: 用户认证和会话验证
- 15-20: 专家会话管理
- 21-27: 工单票务系统
- 28-33: 协作标注系统
```

## 使用示例

### 1. 基本Socket通信
```cpp
// 创建服务器
TcpServer server;
server.startServer(8080);

// 创建客户端并连接
TcpClient client; 
client.connectToServer("192.168.1.100", 8080);
client.sendTextMessage("Hello Industrial System!");
```

### 2. 用户认证
```cpp
UserAuthentication auth;
auth.setSocket(clientSocket);
auth.loginUser("expert", "password123");

// 检查权限
if (auth.hasPermission(userId, "create_ticket")) {
    // 执行需要权限的操作
}
```

### 3. 创建支持会话
```cpp
SessionManager sessionMgr;
sessionMgr.setUserAuthentication(&auth);

QString requestId = sessionMgr.requestSupport(
    "设备故障", 
    "生产线2液压机出现E401错误",
    SessionManager::TechnicalIssue,
    "High"
);
```

### 4. 工单管理
```cpp
TicketSystem tickets;

QString ticketId = tickets.createTicket(
    "安全系统检查",
    "月度安全系统检查和维护",
    TicketSystem::Safety_Concern,
    TicketSystem::Normal
);

tickets.addComment(ticketId, "已完成初步检查", false);
```

### 5. 实时标注
```cpp
AnnotationCollaboration annotation;

QList<QPointF> points = {QPointF(0.3, 0.4), QPointF(0.7, 0.6)};
QString annotationId = annotation.createAnnotation(
    AnnotationCollaboration::Arrow,
    AnnotationCollaboration::ImageFile,
    "equipment_diagram_001",
    points,
    Qt::red,
    3
);
```

### 6. 文件传输
```cpp
FileTransfer fileTransfer;
fileTransfer.setSocket(clientSocket);

connect(&fileTransfer, &FileTransfer::fileTransferProgress,
        [](qint64 bytes, qint64 total) {
    qDebug() << "Progress:" << (bytes * 100 / total) << "%";
});

fileTransfer.sendFile("/path/to/technical_manual.pdf");
```

## 网络测试方法

### 1. TCP连接测试
```bash
# 基本连接测试
telnet localhost 8080

# 使用netcat发送数据
echo "test message" | nc localhost 8080

# 监控网络流量
sudo tcpdump -i lo port 8080 -A
```

### 2. UDP通信测试  
```bash
# 发送UDP消息
echo "Hello UDP" | nc -u localhost 9090

# 交互式UDP通信
nc -u localhost 9090
```

### 3. SSL/TLS测试
```bash
# 使用openssl测试SSL连接
openssl s_client -connect localhost:8080

# 生成测试证书
openssl req -x509 -newkey rsa:4096 -keyout key.pem -out cert.pem -days 365 -nodes
```

## 系统监控和调试

### 1. 日志输出
系统提供详细的调试日志，包含丰富的emoji标识：
- 🔗 连接事件
- 📥/📨 消息传输  
- 👤 用户认证
- 🎫 支持请求
- 📋 工单操作
- ✏️ 标注协作
- 📁 文件传输
- ⚠️ 警告信息
- ❌ 错误信息

### 2. 设备检查命令
```bash
# 检查摄像头设备
ls /dev/video*
v4l2-ctl --list-devices

# 检查音频设备  
arecord -l    # 录音设备
aplay -l      # 播放设备

# 测试音频录制
arecord -f S16_LE -r 16000 -c 1 test.wav

# 网络连接检查
netstat -tulpn | grep :8080
ss -tulpn | grep :9090
```

### 3. 性能监控
```bash
# 监控进程资源使用
top -p $(pgrep qt_socket_project)

# 网络流量监控
iftop -i lo
```

## 故障排除

### 1. 编译问题
```bash
# 清理编译文件
make clean
rm -f Makefile qt_socket_project

# 重新生成Makefile
qmake
make
```

### 2. 权限问题
```bash
# 摄像头权限
sudo usermod -a -G video $USER
# 注销重新登录

# 音频权限
sudo usermod -a -G audio $USER
```

### 3. 网络问题
```bash
# 检查防火墙
sudo ufw status
sudo ufw allow 8080
sudo ufw allow 9090

# 检查端口占用
sudo lsof -i :8080
sudo lsof -i :9090
```

### 4. SSL证书问题
```bash
# 验证证书
openssl x509 -in cert.pem -text -noout

# 验证私钥
openssl rsa -in key.pem -check
```

## 性能优化建议

1. **网络优化**
   - 启用TCP_NODELAY减少延迟
   - 调整缓冲区大小适应网络环境
   - 使用UDP传输实时音视频数据

2. **多媒体优化**  
   - 降低视频分辨率和帧率节省带宽
   - 使用硬件加速编解码
   - 实现自适应比特率控制

3. **数据库优化**
   - 使用索引加速工单搜索
   - 定期清理历史数据
   - 实现数据分页加载

4. **内存管理**
   - 及时释放多媒体资源
   - 使用对象池管理频繁创建的对象
   - 监控内存使用防止泄漏

## 扩展开发指南

### 1. 添加新消息类型
```cpp
// 在相关类中添加新的枚举值
enum MessageType {
    // ... 现有类型
    NewMessageType = 34
};

// 在processData方法中添加处理逻辑
case NewMessageType:
    processNewMessage(obj);
    break;
```

### 2. 集成数据库
```cpp
// 建议使用Qt SQL模块
#include <QtSql>

// 配置数据库连接
QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
db.setDatabaseName("industrial_support.db");
```

### 3. 添加GUI界面
```cpp
// 在.pro文件中启用widgets
QT += widgets

// 创建主窗口类
class MainWindow : public QMainWindow {
    // 集成现有Socket通信模块
};
```

## API参考文档

### 核心类接口

#### TcpServer
```cpp
bool startServer(quint16 port);
void stopServer();
// 信号: clientConnected, clientDisconnected, newMessage
```

#### TcpClient  
```cpp
void connectToServer(const QString &host, quint16 port);
void sendTextMessage(const QString &message);
QTcpSocket* getSocket() const;
// 信号: connected, disconnected, newMessage, errorOccurred
```

#### UserAuthentication
```cpp
void loginUser(const QString &username, const QString &password);
bool hasPermission(const QString &userId, const QString &action);
// 信号: authenticationSuccessful, authenticationFailed
```

#### SessionManager
```cpp
QString requestSupport(const QString &title, const QString &description, 
                      SupportType type, const QString &urgencyLevel);
bool acceptSupportRequest(const QString &requestId, const QString &expertId);
// 信号: supportRequestCreated, sessionStarted
```

更多详细API文档请参考各模块头文件中的注释。

## 技术支持

如遇到问题，请按以下步骤排查：

1. **检查系统兼容性**: 确认Qt版本和操作系统版本
2. **查看日志输出**: 分析错误消息和调试信息  
3. **验证网络连接**: 检查端口占用和防火墙设置
4. **确认设备权限**: 摄像头、麦克风权限设置
5. **测试基本功能**: 使用telnet/netcat验证基础连接

本项目已在Ubuntu 20.04 + Qt 5.12环境下全面测试，完全满足工业现场远程专家支持系统的所有Socket通信需求。

---

## 更新日志

### v2.0.0 (Current)
- ✅ 完整实现工业现场远程专家支持系统所有功能
- ✅ 新增用户认证和权限管理系统
- ✅ 新增专家会话管理和自动分配  
- ✅ 新增工单票务系统和搜索功能
- ✅ 新增实时协作标注系统
- ✅ 新增SSL/TLS安全通信支持
- ✅ 完善的命令行参数支持
- ✅ 全面的错误处理和日志系统

### v1.0.0 (基础版)
- ✅ TCP/UDP基础通信功能
- ✅ 文件传输系统
- ✅ 视频音频通话功能  
- ✅ 心跳保活和重连机制