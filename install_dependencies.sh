#!/bin/bash

echo "===== 工业现场远程专家支持系统 - 环境安装脚本 ====="
echo

# 检查操作系统
if [ -f /etc/os-release ]; then
    . /etc/os-release
    echo "🐧 检测到操作系统: $NAME $VERSION"
else
    echo "❌ 无法检测操作系统版本"
    exit 1
fi

echo
echo "🔧 开始安装系统依赖..."

# Ubuntu/Debian系统
if [[ "$ID" == "ubuntu" ]] || [[ "$ID" == "debian" ]]; then
    echo "📦 更新软件包列表..."
    sudo apt update

    echo "📦 安装Qt开发环境..."
    sudo apt install -y qt5-qmake qtbase5-dev qtmultimedia5-dev

    echo "📦 安装编译工具..."
    sudo apt install -y build-essential

    echo "📦 安装网络工具..."
    sudo apt install -y netcat-openbsd telnet

    echo "📦 安装多媒体工具..."
    sudo apt install -y v4l-utils alsa-utils pavucontrol

    echo "📦 安装SSL开发库..."
    sudo apt install -y libssl-dev

# CentOS/RHEL/Fedora系统
elif [[ "$ID" == "centos" ]] || [[ "$ID" == "rhel" ]] || [[ "$ID" == "fedora" ]]; then
    if [[ "$ID" == "fedora" ]]; then
        PKG_MGR="dnf"
    else
        PKG_MGR="yum"
    fi
    
    echo "📦 安装Qt开发环境..."
    sudo $PKG_MGR install -y qt5-qtbase-devel qt5-qtmultimedia-devel

    echo "📦 安装编译工具..."
    sudo $PKG_MGR groupinstall -y "Development Tools"

    echo "📦 安装网络工具..."
    sudo $PKG_MGR install -y nc telnet

    echo "📦 安装多媒体工具..."
    sudo $PKG_MGR install -y v4l-utils alsa-utils

    echo "📦 安装SSL开发库..."
    sudo $PKG_MGR install -y openssl-devel

else
    echo "❌ 不支持的操作系统: $ID"
    echo "请手动安装以下依赖:"
    echo "- Qt 5.12+ 开发环境"
    echo "- C++编译工具"
    echo "- 网络测试工具 (netcat, telnet)"
    echo "- 多媒体开发库"
    exit 1
fi

echo
echo "🔐 设置用户权限..."
echo "添加当前用户到 video 和 audio 组以访问摄像头和麦克风"
sudo usermod -a -G video $USER
sudo usermod -a -G audio $USER

echo
echo "📁 创建测试目录..."
mkdir -p ~/qt_test_files
echo "测试文件" > ~/qt_test_files/test.txt
echo "Industrial Remote Support System Test" > ~/qt_test_files/readme.txt

# 创建测试图片（如果有ImageMagick）
if command -v convert &> /dev/null; then
    convert -size 100x100 xc:red ~/qt_test_files/test_red.png 2>/dev/null || true
    convert -size 100x100 xc:blue ~/qt_test_files/test_blue.png 2>/dev/null || true
    echo "✅ 创建了测试图片文件"
fi

echo
echo "✅ 系统依赖安装完成！"
echo
echo "📋 安装总结："
echo "✓ Qt 开发环境"
echo "✓ C++ 编译工具"
echo "✓ 网络测试工具"
echo "✓ 多媒体支持库"
echo "✓ 用户权限设置"
echo "✓ 测试文件创建"
echo
echo "⚠️  重要提醒："
echo "请注销并重新登录以使用户组权限生效，或运行:"
echo "newgrp video && newgrp audio"
echo
echo "然后可以运行项目编译和测试脚本。"