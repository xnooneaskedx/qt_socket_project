#!/bin/bash

echo "======================================================"
echo "🚀 工业现场远程专家支持系统 - 完整测试脚本"
echo "======================================================"
echo

# 检查是否在正确的目录中
if [ ! -f "qt_socket_project.pro" ]; then
    echo "❌ 错误: 请在项目根目录中运行此脚本"
    echo "   应该包含 qt_socket_project.pro 文件"
    exit 1
fi

echo "🔧 步骤 1: 检查系统依赖..."

# 检查Qt环境
if ! command -v qmake &> /dev/null; then
    echo "❌ qmake 未找到，正在尝试安装依赖..."
    if [ -f "install_dependencies.sh" ]; then
        chmod +x install_dependencies.sh
        ./install_dependencies.sh
    else
        echo "请先运行: sudo apt install qt5-qmake qtbase5-dev qtmultimedia5-dev build-essential"
        exit 1
    fi
fi

echo "✅ Qt环境检查通过"

echo
echo "🏗️  步骤 2: 编译项目..."

# 清理之前的编译文件
if [ -f "Makefile" ]; then
    echo "🧹 清理之前的编译文件..."
    make clean &> /dev/null
    rm -f Makefile qt_socket_project
fi

# 生成Makefile
echo "📝 生成Makefile..."
if ! qmake; then
    echo "❌ qmake 失败"
    exit 1
fi

# 编译项目
echo "🔨 编译项目..."
if ! make -j$(nproc); then
    echo "❌ 编译失败，请检查错误信息"
    exit 1
fi

echo "✅ 编译成功！"

echo
echo "🎯 步骤 3: 启动测试..."

# 创建日志目录
mkdir -p logs

# 函数：启动服务器
start_server() {
    echo "🖥️  启动服务器..."
    ./qt_socket_project --server --port 8080 > logs/server.log 2>&1 &
    SERVER_PID=$!
    echo "服务器 PID: $SERVER_PID"
    sleep 2
    
    if kill -0 $SERVER_PID 2>/dev/null; then
        echo "✅ 服务器启动成功"
        return 0
    else
        echo "❌ 服务器启动失败"
        return 1
    fi
}

# 函数：启动测试客户端
start_test_client() {
    local client_name=$1
    local client_role=$2
    local delay=$3
    
    echo "🤖 启动${client_name}客户端 (${client_role})..."
    sleep $delay
    ./qt_socket_project --interactive --${client_role} --host 127.0.0.1 --port 8080 > logs/${client_name}.log 2>&1 &
    local pid=$!
    echo "${client_name}客户端 PID: $pid"
    return $pid
}

# 选择测试模式
echo "请选择测试模式:"
echo "1. 自动演示模式 (服务器 + 自动测试客户端)"
echo "2. 交互式服务器 + 现场人员客户端"
echo "3. 交互式服务器 + 远程专家客户端"
echo "4. 完整系统演示 (服务器 + 现场人员 + 远程专家)"
echo "5. 仅启动服务器"
echo "6. 基础网络测试"

read -p "请选择 (1-6): " choice

case $choice in
    1)
        echo "🎬 启动自动演示模式..."
        start_server
        if [ $? -eq 0 ]; then
            echo "⏱️  等待5秒后启动自动测试..."
            sleep 5
            ./qt_socket_project --test
        fi
        ;;
        
    2)
        echo "🏭 启动服务器 + 现场人员客户端..."
        start_server
        if [ $? -eq 0 ]; then
            echo "⏱️  等待3秒后启动现场人员客户端..."
            sleep 3
            echo "💡 现场人员客户端功能:"
            echo "   - 用户认证登录"
            echo "   - 创建支持请求"
            echo "   - 创建工单"
            echo "   - 发送消息和文件"
            echo "   - 使用标注功能"
            echo ""
            ./qt_socket_project --interactive --field
        fi
        ;;
        
    3)
        echo "👨‍💻 启动服务器 + 远程专家客户端..."
        start_server
        if [ $? -eq 0 ]; then
            echo "⏱️  等待3秒后启动远程专家客户端..."
            sleep 3
            echo "💡 远程专家客户端功能:"
            echo "   - 用户认证登录"
            echo "   - 接受支持请求"
            echo "   - 处理工单"
            echo "   - 提供技术支持"
            echo "   - 创建标注指导"
            echo ""
            ./qt_socket_project --interactive --expert
        fi
        ;;
        
    4)
        echo "🌟 启动完整系统演示..."
        start_server
        if [ $? -eq 0 ]; then
            echo "📋 完整系统包含:"
            echo "   ✓ TCP/UDP服务器 (端口8080/9090)"
            echo "   ✓ 现场人员客户端"
            echo "   ✓ 远程专家客户端"
            echo "   ✓ 所有工业应用功能"
            echo ""
            echo "🎯 测试建议:"
            echo "1. 打开两个新终端窗口"
            echo "2. 在第一个终端运行: ./qt_socket_project --interactive --field"
            echo "3. 在第二个终端运行: ./qt_socket_project --interactive --expert"
            echo "4. 在两个客户端中测试不同功能"
            echo ""
            echo "💡 或者按任意键自动启动演示客户端..."
            read -p "按回车键继续..." 
            
            # 启动演示客户端
            ./qt_socket_project --test &
            TEST_PID=$!
            
            echo "演示客户端已启动 (PID: $TEST_PID)"
            echo "请观察日志输出，演示将运行30秒"
            
        fi
        ;;
        
    5)
        echo "🖥️  仅启动服务器模式..."
        start_server
        if [ $? -eq 0 ]; then
            echo "✅ 服务器已启动，可以使用以下方式测试:"
            echo ""
            echo "🔧 TCP测试:"
            echo "   telnet localhost 8080"
            echo "   nc localhost 8080"
            echo ""
            echo "🔧 UDP测试:"
            echo "   echo 'test' | nc -u localhost 9090"
            echo ""
            echo "🔧 启动客户端:"
            echo "   ./qt_socket_project --interactive --field"
            echo "   ./qt_socket_project --interactive --expert"
            echo ""
            echo "按 Ctrl+C 停止服务器"
        fi
        ;;
        
    6)
        echo "🌐 基础网络测试..."
        start_server
        if [ $? -eq 0 ]; then
            echo "📡 测试TCP连接..."
            timeout 5 bash -c "</dev/tcp/localhost/8080" && echo "✅ TCP端口8080可访问" || echo "❌ TCP端口8080不可访问"
            
            echo "📡 测试UDP连接..."
            echo "UDP测试消息" | timeout 3 nc -u localhost 9090 && echo "✅ UDP端口9090可访问" || echo "❌ UDP端口9090不可访问"
            
            echo "📊 显示端口状态..."
            netstat -tulpn | grep -E ":8080|:9090"
            
            echo "🔧 可以使用以下命令进行手动测试:"
            echo "   echo 'hello' | nc localhost 8080"
            echo "   echo 'hello udp' | nc -u localhost 9090"
        fi
        ;;
        
    *)
        echo "❌ 无效选择"
        exit 1
        ;;
esac

# 信号处理函数
cleanup() {
    echo ""
    echo "🛑 正在清理进程..."
    
    if [ ! -z "$SERVER_PID" ]; then
        kill $SERVER_PID 2>/dev/null && echo "✅ 服务器已停止"
    fi
    
    if [ ! -z "$TEST_PID" ]; then
        kill $TEST_PID 2>/dev/null && echo "✅ 测试客户端已停止"
    fi
    
    # 清理所有相关进程
    pkill -f qt_socket_project 2>/dev/null
    
    echo "🧹 清理完成"
    exit 0
}

# 设置信号捕获
trap cleanup SIGINT SIGTERM

# 等待用户输入或进程结束
if [ "$choice" = "5" ] || [ "$choice" = "6" ]; then
    echo "⏸️  服务器运行中... (按 Ctrl+C 停止)"
    wait $SERVER_PID
else
    echo "⏸️  系统运行中... (按 Ctrl+C 停止)"
    wait
fi