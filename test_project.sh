#!/bin/bash

# Qt Socket项目测试脚本
# 使用方法: ./test_project.sh

echo "=== Qt Socket项目测试脚本 ==="
echo

# 检查是否在项目目录中
if [ ! -f "qt_socket_project.pro" ]; then
    echo "❌ 错误: 请在项目根目录中运行此脚本"
    echo "   应该包含 qt_socket_project.pro 文件"
    exit 1
fi

echo "🔧 检查系统依赖..."

# 检查Qt安装
if ! command -v qmake &> /dev/null; then
    echo "❌ qmake 未找到，请安装Qt开发环境"
    echo "   Ubuntu/Debian: sudo apt install qt5-qmake qtbase5-dev qtmultimedia5-dev"
    exit 1
else
    echo "✅ Qt qmake 已安装: $(qmake --version | head -n 1)"
fi

# 检查编译器
if ! command -v g++ &> /dev/null; then
    echo "❌ g++ 编译器未找到"
    echo "   Ubuntu/Debian: sudo apt install build-essential"
    exit 1
else
    echo "✅ g++ 编译器已安装: $(g++ --version | head -n 1)"
fi

echo
echo "🏗️  开始编译项目..."

# 清理之前的编译文件
if [ -f "Makefile" ]; then
    echo "清理之前的编译文件..."
    make clean &> /dev/null
    rm -f Makefile qt_socket_project
fi

# 生成Makefile
echo "生成Makefile..."
if ! qmake; then
    echo "❌ qmake 失败"
    exit 1
fi

# 编译项目
echo "编译项目..."
if ! make; then
    echo "❌ 编译失败"
    exit 1
fi

echo "✅ 编译成功！"
echo

echo "🧪 运行功能测试..."

# 创建测试文件
echo "创建测试文件..."
mkdir -p test_files
echo "这是一个测试文件" > test_files/test.txt

# 创建示例图片（如果有convert命令）
if command -v convert &> /dev/null; then
    convert -size 100x100 xc:red test_files/test_image.png 2>/dev/null || true
fi

echo
echo "🚀 启动应用程序测试..."
echo "   应用程序将运行30秒进行自动测试"
echo "   查看输出信息以确认各功能是否正常工作"
echo

# 运行程序，30秒后自动终止
timeout 30s ./qt_socket_project

echo
echo "✅ 测试完成！"
echo

echo "📋 手动测试说明："
echo "1. 基本TCP测试:"
echo "   telnet localhost 8080"
echo "   然后输入消息测试回显"
echo
echo "2. UDP测试:"
echo "   echo 'Hello UDP' | nc -u localhost 9090"
echo
echo "3. 文件传输测试:"
echo "   需要修改代码调用 fileTransfer.sendFile(\"/path/to/file\")"
echo
echo "4. 检查系统摄像头和麦克风:"
echo "   ls /dev/video*  # 检查摄像头设备"
echo "   arecord -l      # 检查音频输入设备"
echo "   aplay -l        # 检查音频输出设备"
echo

echo "🎯 扩展测试建议："
echo "• 安装 v4l2-ctl 测试摄像头: sudo apt install v4l-utils"
echo "• 安装 pavucontrol 管理音频: sudo apt install pavucontrol"
echo "• 使用 tcpdump 监控网络流量: sudo tcpdump -i lo port 8080"
echo

# 清理测试文件
if [ "$1" != "--keep-files" ]; then
    rm -rf test_files
    echo "🧹 已清理测试文件"
    echo "   使用 --keep-files 参数保留测试文件"
fi

echo
echo "测试脚本执行完成！"