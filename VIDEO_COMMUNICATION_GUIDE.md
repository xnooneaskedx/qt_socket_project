# 🎥 双客户端视频通信测试指南

## 🛠️ 准备工作

### 1. Ubuntu Linux 摄像头设置
```bash
# 运行摄像头设置脚本
./setup_camera_linux.sh

# 手动设置权限（如果需要）
sudo usermod -a -G video $USER
sudo chmod 666 /dev/video0

# 测试摄像头
cheese  # 或者
v4l2-ctl --list-devices
```

### 2. 编译项目
```bash
cd qt_socket_project
qmake
make

# 如果遇到multimedia库问题
sudo apt install qtmultimedia5-dev libqt5multimedia5-plugins
```

## 🚀 运行双客户端视频通信测试

### 步骤1: 启动服务器
```bash
# 终端1
./qt_socket_project --server
# 应该显示: "TCP Server started on port 9000"
```

### 步骤2: 启动第一个客户端 (现场工人)
```bash
# 终端2
./qt_socket_project --gui
```
**操作:**
1. 点击 "🔌 Connect to Server"
2. 输入用户名: `worker1`
3. 点击 "🔧 Demo Login (No Auth)"
4. 进入 📹 **Multimedia** 标签页
5. 点击 **"📹 Start Video"** 开启摄像头

### 步骤3: 启动第二个客户端 (远程专家)
```bash
# 终端3
./qt_socket_project --gui
```
**操作:**
1. 点击 "🔌 Connect to Server" 
2. 输入用户名: `expert1`
3. 点击 "🔧 Demo Login (No Auth)"
4. 进入 📹 **Multimedia** 标签页
5. 应该能看到来自worker1的视频流

## 🎯 预期结果

### ✅ 成功情况
- **客户端1**: 自己的摄像头画面显示在video display area
- **客户端2**: 能看到客户端1传来的视频画面
- **服务器终端**: 显示视频数据传输日志
- **控制台输出**: 显示摄像头启动成功信息

### ❌ 问题排查

**摄像头无法启动:**
```bash
# 检查设备
ls -la /dev/video*

# 检查权限
groups $USER | grep video

# 重新设置权限
sudo chmod 666 /dev/video*
```

**Qt Multimedia错误:**
```bash
# 安装缺失包
sudo apt install libqt5multimedia5-plugins qtmultimedia5-dev

# 检查插件
find /usr -name "*multimedia*" -type f 2>/dev/null
```

**网络连接问题:**
- 检查防火墙设置
- 确保端口9000可用
- 尝试本地回环连接

## 🔧 调试信息

项目会在控制台输出详细调试信息:
- 摄像头检测结果
- 权限检查状态
- 视频流传输状态
- 网络连接状态

## 📝 测试场景

1. **基本连接**: 两个客户端都能连接服务器
2. **单向视频**: 客户端A开摄像头，客户端B能看到
3. **双向视频**: 两个客户端都开摄像头，互相能看到对方
4. **断开重连**: 断开网络后重新连接，视频继续工作
5. **多客户端**: 3个或更多客户端同时视频通信

## 🎪 Demo模式说明

- 当前为Demo版本，任何密码都可以登录
- 跳过了复杂的权限验证
- 适合快速功能测试和演示
- 所有GUI功能都可用