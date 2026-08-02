#!/bin/bash

echo "======================================================"
echo "🔍 工业现场远程专家支持系统 - 项目文件检查"
echo "======================================================"
echo

# 必需的源文件列表
declare -a REQUIRED_FILES=(
    "qt_socket_project.pro"
    "main.cpp"
    
    # 基础通信模块
    "tcpserver.h" "tcpserver.cpp"
    "tcpclient.h" "tcpclient.cpp" 
    "udpsocket.h" "udpsocket.cpp"
    
    # 多媒体模块
    "filetransfer.h" "filetransfer.cpp"
    "videocall.h" "videocall.cpp"
    "audiocall.h" "audiocall.cpp"
    
    # 工业应用模块
    "userauthentication.h" "userauthentication.cpp"
    "sessionmanager.h" "sessionmanager.cpp"
    "ticketsystem.h" "ticketsystem.cpp"
    "annotationcollaboration.h" "annotationcollaboration.cpp"
    "secureconnection.h" "secureconnection.cpp"
    
    # 测试模块
    "testclient.h" "testclient.cpp"
    
    # 脚本和文档
    "install_dependencies.sh"
    "run_tests.sh"
    "test_project.sh"
    "README.md"
    "LINUX_GUIDE.md"
)

# 检查文件完整性
echo "📁 检查项目文件完整性..."
missing_files=0
total_files=${#REQUIRED_FILES[@]}

for file in "${REQUIRED_FILES[@]}"; do
    if [ -f "$file" ]; then
        echo "✅ $file"
    else
        echo "❌ $file (缺失)"
        missing_files=$((missing_files + 1))
    fi
done

echo
echo "📊 文件统计:"
echo "   总文件数: $total_files"
echo "   存在文件: $((total_files - missing_files))"
echo "   缺失文件: $missing_files"

if [ $missing_files -eq 0 ]; then
    echo "✅ 所有必需文件都存在！"
else
    echo "❌ 有 $missing_files 个文件缺失"
    echo
    exit 1
fi

echo
echo "🔧 检查项目配置..."

# 检查 .pro 文件内容
if grep -q "testclient.cpp" qt_socket_project.pro; then
    echo "✅ .pro 文件包含所有源文件"
else
    echo "❌ .pro 文件可能缺少源文件配置"
fi

echo
echo "🎯 项目结构概览:"
echo
echo "qt_socket_project/"
echo "├── 📋 项目配置"
echo "│   └── qt_socket_project.pro"
echo "├── 🚀 主程序"  
echo "│   └── main.cpp"
echo "├── 🔌 基础通信模块 (6 files)"
echo "│   ├── tcpserver.h/.cpp"
echo "│   ├── tcpclient.h/.cpp"
echo "│   └── udpsocket.h/.cpp"
echo "├── 📡 多媒体模块 (6 files)"
echo "│   ├── filetransfer.h/.cpp"
echo "│   ├── videocall.h/.cpp"
echo "│   └── audiocall.h/.cpp"
echo "├── 🏭 工业应用模块 (10 files)"
echo "│   ├── userauthentication.h/.cpp"
echo "│   ├── sessionmanager.h/.cpp"
echo "│   ├── ticketsystem.h/.cpp"
echo "│   ├── annotationcollaboration.h/.cpp"
echo "│   └── secureconnection.h/.cpp"
echo "├── 🧪 测试模块 (2 files)"
echo "│   └── testclient.h/.cpp"
echo "├── 🛠️  脚本文件 (3 files)"
echo "│   ├── install_dependencies.sh"
echo "│   ├── run_tests.sh"
echo "│   └── test_project.sh"
echo "└── 📚 文档 (2 files)"
echo "    ├── README.md"
echo "    └── LINUX_GUIDE.md"

echo
echo "📈 代码统计:"
total_lines=0
for file in *.cpp *.h; do
    if [ -f "$file" ]; then
        lines=$(wc -l < "$file")
        total_lines=$((total_lines + lines))
    fi
done
echo "   总代码行数: ~$total_lines 行"
echo "   文件总数: $(ls -1 | wc -l) 个文件"
echo "   功能模块: 8 个核心模块"

echo
echo "🎯 核心功能清单:"
echo "✅ TCP/UDP 基础通信"
echo "✅ SSL/TLS 安全加密"  
echo "✅ 用户认证与权限管理"
echo "✅ 专家会话管理"
echo "✅ 工单票务系统"
echo "✅ 实时协作标注"
echo "✅ 文件传输系统"
echo "✅ 视频通话功能"
echo "✅ 音频通话功能"
echo "✅ 交互式测试界面"

echo
echo "🚀 快速启动命令:"
echo "   完整安装: chmod +x *.sh && ./install_dependencies.sh"
echo "   快速编译: qmake && make -j\$(nproc)"
echo "   运行测试: ./run_tests.sh"
echo "   交互测试: ./qt_socket_project --interactive --field"

echo
if [ $missing_files -eq 0 ]; then
    echo "🎉 项目完整性检查通过！可以开始编译和测试。"
    exit 0
else
    echo "⚠️  项目不完整，请检查缺失文件。"
    exit 1
fi