#include "testclient.h"
#include <QDebug>
#include <QCoreApplication>
#include <QStandardPaths>
#include <iostream>

TestClient::TestClient(const QString &clientName, ClientRole role, QObject *parent)
    : QObject(parent)
    , _clientName(clientName)
    , _role(role)
    , _tcpClient(new TcpClient(this))
    , _userAuth(new UserAuthentication(this))
    , _sessionManager(new SessionManager(this))
    , _ticketSystem(new TicketSystem(this))
    , _annotation(new AnnotationCollaboration(this))
    , _fileTransfer(new FileTransfer(this))
    , _videoCall(new VideoCall(this))
    , _audioCall(new AudioCall(this))
    , _cin(new QTextStream(stdin))
    , _inputNotifier(new QSocketNotifier(fileno(stdin), QSocketNotifier::Read, this))
    , _inputTimer(new QTimer(this))
    , _isConnected(false)
    , _isAuthenticated(false)
{
    setupConnections();
    
    // 设置输入检测
    connect(_inputNotifier, &QSocketNotifier::activated, this, &TestClient::processUserInput);
    connect(_inputTimer, &QTimer::timeout, this, &TestClient::processUserInput);
    _inputTimer->setSingleShot(false);
    _inputTimer->start(100);
    
    qDebug() << "🤖" << _clientName << "客户端创建完成 - 角色:" << (_role == FieldWorker ? "现场人员" : "远程专家");
}

TestClient::~TestClient()
{
    qDebug() << "🤖" << _clientName << "客户端销毁";
}

void TestClient::connectToServer(const QString &host, quint16 port)
{
    qDebug() << "🔌" << _clientName << "正在连接到服务器" << host << ":" << port;
    _tcpClient->connectToServer(host, port);
}

void TestClient::setupConnections()
{
    // TCP连接信号
    connect(_tcpClient, SIGNAL(connected()), this, SLOT(onConnected()));
    connect(_tcpClient, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
    connect(_tcpClient, SIGNAL(newMessage(QString)), this, SLOT(onMessageReceived(QString)));
    
    // 认证信号
    connect(_userAuth, SIGNAL(authenticationSuccessful()), 
            this, SLOT(onAuthenticationSuccess()));
    
    // 文件传输信号
    connect(_fileTransfer, SIGNAL(fileTransferProgress(qint64,qint64)),
            this, SLOT(onFileTransferProgress(qint64,qint64)));
    
    connect(_fileTransfer, SIGNAL(fileTransferCompleted(QString)),
            this, SLOT(onFileTransferCompleted(QString)));
    
    // 工单系统信号
    connect(_ticketSystem, SIGNAL(ticketCreated(TicketSystem::WorkOrderTicket)),
            this, SLOT(onTicketCreated(TicketSystem::WorkOrderTicket)));
    
    // 会话管理信号
    connect(_sessionManager, SIGNAL(supportRequestCreated(QString)),
            this, SLOT(onSupportRequestCreated(QString)));
    
    // 标注协作信号
    connect(_annotation, SIGNAL(annotationCreated(QString)),
            this, SLOT(onAnnotationCreated(QString)));
}

void TestClient::onConnected()
{
    _isConnected = true;
    qDebug() << "✅" << _clientName << "已连接到服务器";
    
    // 设置各模块的socket连接
    _userAuth->setSocket(_tcpClient->getSocket());
    _sessionManager->setSocket(_tcpClient->getSocket());
    _ticketSystem->setSocket(_tcpClient->getSocket());
    _annotation->setSocket(_tcpClient->getSocket());
    _fileTransfer->setSocket(_tcpClient->getSocket());
    _videoCall->setSocket(_tcpClient->getSocket());
    _audioCall->setSocket(_tcpClient->getSocket());
    
    _sessionManager->setUserAuthentication(_userAuth);
    
    qDebug() << "🎯" << _clientName << "系统组件已初始化，准备就绪";
}

void TestClient::onDisconnected()
{
    _isConnected = false;
    _isAuthenticated = false;
    qDebug() << "❌" << _clientName << "与服务器断开连接";
}

void TestClient::onMessageReceived(const QString &message)
{
    qDebug() << "📨" << _clientName << "收到消息:" << message;
}

void TestClient::onAuthenticationSuccess()
{
    _isAuthenticated = true;
    UserAuthentication::UserInfo userInfo = _userAuth->getCurrentUser();
    _currentUserId = userInfo.userId;
    qDebug() << "👤 ✅" << _clientName << "用户认证成功:" << userInfo.username 
             << "角色:" << userInfo.role;
}

void TestClient::onFileTransferProgress(qint64 bytes, qint64 total)
{
    int progress = (bytes * 100) / total;
    if (progress % 10 == 0 || progress > 95) {  // 减少日志输出
        qDebug() << "📊" << _clientName << "文件传输进度:" << progress << "%";
    }
}

void TestClient::onFileTransferCompleted(const QString &fileName)
{
    // Assume success since we don't have success parameter
    qDebug() << "📁 ✅" << _clientName << "文件传输完成:" << fileName;
}

void TestClient::onTicketCreated(const TicketSystem::WorkOrderTicket &ticket)
{
    qDebug() << "📋 ✅" << _clientName << "工单已创建 ID:" << ticket.ticketId 
             << "标题:" << ticket.title;
}

void TestClient::onSupportRequestCreated(const QString &requestId)
{
    qDebug() << "🎫 ✅" << _clientName << "支持请求已创建 ID:" << requestId;
}

void TestClient::onAnnotationCreated(const QString &annotationId)
{
    qDebug() << "✏️ ✅" << _clientName << "标注已创建 ID:" << annotationId;
}

void TestClient::startInteractiveMode()
{
    qDebug() << "";
    qDebug() << "🎮" << _clientName << "进入交互模式";
    qDebug() << "===========================================";
    showMainMenu();
}

void TestClient::showMainMenu()
{
    std::cout << "\n=== " << _clientName.toStdString() << " 交互式测试菜单 ===" << std::endl;
    std::cout << "1. 测试基础通信" << std::endl;
    std::cout << "2. 用户认证登录" << std::endl;
    std::cout << "3. 发送消息给其他客户端" << std::endl;
    std::cout << "4. 创建支持请求 (现场人员)" << std::endl;
    std::cout << "5. 创建工单" << std::endl;
    std::cout << "6. 测试文件传输" << std::endl;
    std::cout << "7. 测试标注功能" << std::endl;
    std::cout << "8. 测试多媒体功能" << std::endl;
    std::cout << "9. 显示系统状态" << std::endl;
    std::cout << "0. 退出程序" << std::endl;
    std::cout << "\n请选择操作 (0-9): ";
    std::cout.flush();
}

void TestClient::processUserInput()
{
    if (_cin->atEnd()) return;
    
    QString input = _cin->readLine().trimmed();
    if (input.isEmpty()) return;
    
    bool ok;
    int choice = input.toInt(&ok);
    
    if (ok && choice >= 0 && choice <= 9) {
        handleMenuChoice(choice);
    } else {
        std::cout << "❌ 无效选择，请输入 0-9 之间的数字" << std::endl;
    }
    
    // 显示菜单
    if (choice != 0) {
        QTimer::singleShot(1000, this, &TestClient::showMainMenu);
    }
}

void TestClient::handleMenuChoice(int choice)
{
    switch (choice) {
        case 0:
            std::cout << "👋 " << _clientName.toStdString() << " 退出程序" << std::endl;
            QCoreApplication::quit();
            break;
            
        case 1:
            testBasicCommunication();
            break;
            
        case 2:
            testUserAuthentication();
            break;
            
        case 3:
            sendMessageToOtherClients();
            break;
            
        case 4:
            testSupportRequest();
            break;
            
        case 5:
            testTicketSystem();
            break;
            
        case 6:
            testFileTransfer();
            break;
            
        case 7:
            testAnnotation();
            break;
            
        case 8:
            testMultimedia();
            break;
            
        case 9:
            showSystemStatus();
            break;
            
        default:
            std::cout << "❌ 功能开发中..." << std::endl;
            break;
    }
}

void TestClient::testBasicCommunication()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    QString message = QString("Hello from %1 - %2").arg(_clientName).arg(QDateTime::currentDateTime().toString());
    _tcpClient->sendTextMessage(message);
    std::cout << "📤 已发送测试消息: " << message.toStdString() << std::endl;
}

void TestClient::testUserAuthentication()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    QString username, password;
    if (_role == FieldWorker) {
        username = "field_worker";
        password = "password123";
    } else {
        username = "expert";
        password = "expert123";
    }
    
    std::cout << "🔐 正在尝试登录用户: " << username.toStdString() << std::endl;
    _userAuth->loginUser(username, password);
}

void TestClient::sendMessageToOtherClients()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    std::cout << "💬 请输入要发送的消息: ";
    std::cout.flush();
    
    // 简化处理，直接发送预设消息
    QString message = QString("[%1] 向所有客户端问好！当前时间: %2")
                      .arg(_clientName)
                      .arg(QDateTime::currentDateTime().toString("hh:mm:ss"));
    
    _tcpClient->sendTextMessage(message);
    std::cout << "📤 已发送消息: " << message.toStdString() << std::endl;
}

void TestClient::testSupportRequest()
{
    if (!_isAuthenticated) {
        std::cout << "❌ 请先登录用户认证" << std::endl;
        return;
    }
    
    if (_role != FieldWorker) {
        std::cout << "⚠️ 只有现场人员可以创建支持请求" << std::endl;
        return;
    }
    
    QString requestId = _sessionManager->requestSupport(
        "设备故障紧急支持",
        QString("来自%1的紧急求助：生产线发生故障，需要专家远程指导").arg(_clientName),
        SessionManager::TechnicalIssue,
        "Critical"
    );
    
    std::cout << "🎫 已创建支持请求 ID: " << requestId.toStdString() << std::endl;
}

void TestClient::testTicketSystem()
{
    if (!_isAuthenticated) {
        std::cout << "❌ 请先登录用户认证" << std::endl;
        return;
    }
    
    QString ticketId = _ticketSystem->createTicket(
        QString("来自%1的工单").arg(_clientName),
        QString("这是一个由%1客户端创建的测试工单，用于验证工单系统功能").arg(_clientName),
        TicketSystem::Equipment_Failure,
        TicketSystem::Normal,
        "EQUIP_001",
        "Production Line A"
    );
    
    std::cout << "📋 已创建工单 ID: " << ticketId.toStdString() << std::endl;
    
    // 添加评论
    _ticketSystem->addComment(ticketId, QString("来自%1的评论：已确认问题并开始处理").arg(_clientName), false);
}

void TestClient::testFileTransfer()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    // 创建测试文件
    QString testFilePath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + 
                          QString("/test_file_%1.txt").arg(_clientName);
    
    QFile testFile(testFilePath);
    if (testFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&testFile);
        out << QString("This is a test file from %1\\n").arg(_clientName);
        out << QString("Created at: %1\\n").arg(QDateTime::currentDateTime().toString());
        out << QString("File size test content for transfer verification.\\n");
        for (int i = 0; i < 100; ++i) {
            out << QString("Line %1: Lorem ipsum dolor sit amet, consectetur adipiscing elit.\\n").arg(i);
        }
        testFile.close();
        
        std::cout << "📁 正在传输文件: " << testFile.fileName().toStdString() << std::endl;
        _fileTransfer->sendFile(testFilePath);
    } else {
        std::cout << "❌ 无法创建测试文件" << std::endl;
    }
}

void TestClient::testAnnotation()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    QList<QPointF> points = {
        QPointF(0.2, 0.3),
        QPointF(0.8, 0.7)
    };
    
    QString annotationId = _annotation->createAnnotation(
        AnnotationCollaboration::Arrow,
        AnnotationCollaboration::ImageFile,
        QString("test_diagram_%1").arg(_clientName),
        points,
        Qt::red,
        3
    );
    
    std::cout << "✏️ 已创建标注 ID: " << annotationId.toStdString() << std::endl;
    
    // 更新光标位置
    _annotation->updateCursorPosition(QPointF(0.5, 0.5));
}

void TestClient::testMultimedia()
{
    if (!_isConnected) {
        std::cout << "❌ 未连接到服务器" << std::endl;
        return;
    }
    
    std::cout << "🎬 正在测试多媒体功能..." << std::endl;
    
    // 测试视频捕获
    if (_videoCall->startCapture()) {
        std::cout << "📹 视频捕获启动成功" << std::endl;
        
        QTimer::singleShot(5000, [this]() {
            _videoCall->stopCapture();
            std::cout << "📹 视频捕获已停止" << std::endl;
        });
    } else {
        std::cout << "⚠️ 视频捕获不可用（无摄像头或权限不足）" << std::endl;
    }
    
    // 测试音频
    if (_audioCall->startCapture()) {
        std::cout << "🎤 音频捕获启动成功" << std::endl;
        
        if (_audioCall->startPlayback()) {
            std::cout << "🔊 音频播放启动成功" << std::endl;
        }
        
        QTimer::singleShot(8000, [this]() {
            _audioCall->stopCapture();
            _audioCall->stopPlayback();
            std::cout << "🎤🔊 音频功能已停止" << std::endl;
        });
    } else {
        std::cout << "⚠️ 音频功能不可用（无麦克风或权限不足）" << std::endl;
    }
}

void TestClient::showSystemStatus()
{
    std::cout << "\n=== " << _clientName.toStdString() << " 系统状态 ===" << std::endl;
    std::cout << "🔌 连接状态: " << (_isConnected ? "已连接" : "未连接") << std::endl;
    std::cout << "👤 认证状态: " << (_isAuthenticated ? "已认证" : "未认证") << std::endl;
    
    if (_isAuthenticated) {
        std::cout << "🆔 用户ID: " << _currentUserId.toStdString() << std::endl;
    }
    
    std::cout << "🤖 客户端角色: " << (_role == FieldWorker ? "现场人员" : "远程专家") << std::endl;
    
    // 显示工单统计
    if (_isAuthenticated) {
        QJsonObject stats = _ticketSystem->getTicketStatistics();
        std::cout << "📊 工单统计: " << QJsonDocument(stats).toJson(QJsonDocument::Compact).toStdString() << std::endl;
    }
    
    std::cout << "⏰ 当前时间: " << QDateTime::currentDateTime().toString().toStdString() << std::endl;
    std::cout << "========================\n" << std::endl;
}