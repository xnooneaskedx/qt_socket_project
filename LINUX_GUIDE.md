# Linux 环境运行指南

## 🚀 快速开始

### 方法一：一键运行（推荐）

```bash
# 1. 进入项目目录
cd qt_socket_project

# 2. 给脚本执行权限
chmod +x *.sh

# 3. 运行完整测试
./run_tests.sh
```

### 方法二：手动步骤

## 📋 详细运行步骤

### 步骤 1: 安装系统依赖

```bash
# Ubuntu/Debian 系统
./install_dependencies.sh

# 或者手动安装
sudo apt update
sudo apt install qt5-qmake qtbase5-dev qtmultimedia5-dev build-essential netcat-openbsd telnet v4l-utils alsa-utils
```

### 步骤 2: 编译项目

```bash
# 生成 Makefile
qmake

# 编译项目 (使用多核编译加速)
make -j$(nproc)

# 验证编译结果
ls -la qt_socket_project
```

### 步骤 3: 运行系统

#### 3.1 完整系统演示（推荐新手）

```bash
# 自动演示模式 - 显示所有功能
./qt_socket_project --test

# 观察输出，你会看到：
# ✅ TCP服务器启动
# ✅ TCP客户端连接
# ✅ 用户认证测试
# ✅ 支持请求创建
# ✅ 工单系统测试
# ✅ 文件传输演示
# ✅ 视频/音频测试（如果有设备）
```

#### 3.2 交互式客户端测试

**终端 1: 启动服务器**
```bash
./qt_socket_project --server --port 8080
```

**终端 2: 启动现场人员客户端**
```bash
./qt_socket_project --interactive --field --host 127.0.0.1 --port 8080
```

**终端 3: 启动远程专家客户端**
```bash
./qt_socket_project --interactive --expert --host 127.0.0.1 --port 8080
```

## 🎮 交互式客户端使用说明

启动交互式客户端后，你会看到以下菜单：

```
=== ExpertClient 交互式测试菜单 ===
1. 测试基础通信
2. 用户认证登录
3. 发送消息给其他客户端
4. 创建支持请求 (现场人员)
5. 创建工单
6. 测试文件传输
7. 测试标注功能
8. 测试多媒体功能
9. 显示系统状态
0. 退出程序

请选择操作 (0-9):
```

### 功能测试建议顺序：

1. **首先进行用户认证 (选择 2)**
   - 现场人员客户端会自动使用 `field_worker/password123`
   - 专家客户端会自动使用 `expert/expert123`

2. **测试基础通信 (选择 1,3)**
   - 验证客户端之间可以相互通信
   - 观察服务器转发消息

3. **测试工业功能 (选择 4,5)**
   - 现场人员创建支持请求
   - 专家或现场人员创建工单

4. **测试文件传输 (选择 6)**
   - 自动创建测试文件并传输
   - 观察传输进度

5. **测试协作标注 (选择 7)**
   - 创建箭头、圆圈等标注
   - 测试实时协作光标

6. **测试多媒体功能 (选择 8)**
   - 测试视频捕获（需要摄像头）
   - 测试音频捕获（需要麦克风）

## 🔧 手动网络测试

### TCP 测试
```bash
# 方法 1: 使用 telnet
telnet localhost 8080
# 输入消息后按回车，观察回显

# 方法 2: 使用 netcat
echo "Hello TCP" | nc localhost 8080

# 方法 3: 交互式 netcat
nc localhost 8080
# 然后输入消息
```

### UDP 测试
```bash
# 发送 UDP 消息
echo "Hello UDP" | nc -u localhost 9090

# 交互式 UDP
nc -u localhost 9090
# 然后输入消息
```

### 网络监控
```bash
# 监控 TCP 流量
sudo tcpdump -i lo port 8080 -A

# 监控 UDP 流量
sudo tcpdump -i lo port 9090 -A

# 查看端口状态
netstat -tulpn | grep -E ":8080|:9090"
```

## 📊 系统功能验证清单

运行系统后，验证以下功能是否正常：

### ✅ 基础通信功能
- [ ] TCP服务器启动 (端口 8080)
- [ ] UDP套接字绑定 (端口 9090)
- [ ] 客户端连接服务器
- [ ] 消息发送和接收
- [ ] 心跳保活机制

### ✅ 用户认证功能
- [ ] 现场人员登录 (`field_worker`)
- [ ] 远程专家登录 (`expert`)
- [ ] 管理员登录 (`admin`)
- [ ] 权限验证机制

### ✅ 工业应用功能
- [ ] 支持请求创建和分配
- [ ] 工单系统创建和管理
- [ ] 实时协作标注
- [ ] 会话状态管理

### ✅ 多媒体功能
- [ ] 文件传输 (任意文件类型)
- [ ] 视频捕获和传输 (如果有摄像头)
- [ ] 音频捕获和播放 (如果有麦克风)
- [ ] 传输进度监控

### ✅ 安全功能
- [ ] 密码哈希存储
- [ ] 会话令牌管理
- [ ] 基于角色的权限控制
- [ ] SSL/TLS 加密支持 (使用 --secure)

## 🐛 常见问题排查

### 编译问题

**问题**: `qmake: command not found`
```bash
# 解决方案
sudo apt install qt5-qmake qtbase5-dev
```

**问题**: 编译错误 `fatal error: QApplication: No such file`
```bash
# 解决方案
sudo apt install qtbase5-dev qtmultimedia5-dev
```

### 运行时问题

**问题**: `Address already in use`
```bash
# 查找占用端口的进程
sudo lsof -i :8080

# 杀死占用进程
sudo kill -9 <PID>
```

**问题**: 摄像头/麦克风权限不足
```bash
# 添加用户到相应组
sudo usermod -a -G video $USER
sudo usermod -a -G audio $USER

# 注销重新登录，或运行
newgrp video
newgrp audio
```

**问题**: 视频捕获失败
```bash
# 检查摄像头设备
ls /dev/video*

# 测试摄像头
v4l2-ctl --list-devices
v4l2-ctl --device=/dev/video0 --info
```

**问题**: 音频功能不可用
```bash
# 检查音频设备
arecord -l    # 录音设备
aplay -l      # 播放设备

# 测试音频录制
arecord -f S16_LE -r 16000 -c 1 test.wav
```

## 🎯 高级测试场景

### 场景 1: 多客户端通信测试

1. 启动服务器: `./qt_socket_project --server`
2. 启动客户端 A: `./qt_socket_project --interactive --field`
3. 启动客户端 B: `./qt_socket_project --interactive --expert`
4. 在客户端 A 中选择功能 4 创建支持请求
5. 在客户端 B 中选择功能 5 创建工单响应
6. 测试文件传输和标注协作

### 场景 2: 网络性能测试

```bash
# 启动性能监控
htop &
iftop -i lo &

# 运行压力测试
for i in {1..10}; do
    echo "Client $i message" | nc localhost 8080 &
done

# 观察系统资源使用情况
```

### 场景 3: 安全通信测试

```bash
# 启用 SSL 加密
./qt_socket_project --server --secure &
./qt_socket_project --interactive --field --secure

# 使用 openssl 测试 SSL 连接
openssl s_client -connect localhost:8080
```

## 📈 性能监控

```bash
# 监控进程资源使用
top -p $(pgrep qt_socket_project)

# 监控网络连接
ss -tuln | grep -E ":8080|:9090"

# 监控网络流量
iftop -i lo

# 实时日志查看
tail -f logs/server.log
```

## 🎨 日志说明

系统使用彩色 emoji 标识不同的事件类型：

- 🔗 连接事件
- 📥📨 消息传输
- 👤 用户认证
- 🎫 支持请求
- 📋 工单操作
- ✏️ 标注协作
- 📁 文件传输
- 📹🎤 多媒体功能
- ⚠️ 警告信息
- ❌ 错误信息
- ✅ 成功操作

## 🚀 生产环境部署建议

1. **服务器配置**
```bash
# 启动生产服务器
./qt_socket_project --server --port 8080 --secure > /var/log/industrial-support.log 2>&1 &

# 设置开机自启
sudo systemctl enable industrial-support
```

2. **防火墙配置**
```bash
sudo ufw allow 8080/tcp
sudo ufw allow 9090/udp
```

3. **SSL 证书配置**
```bash
# 生成自签名证书（测试用）
openssl req -x509 -newkey rsa:4096 -keyout server.key -out server.pem -days 365 -nodes

# 生产环境使用 Let's Encrypt 或商业证书
```

这个系统现在完全可以在 Linux 环境中运行，提供完整的工业现场远程专家支持功能！