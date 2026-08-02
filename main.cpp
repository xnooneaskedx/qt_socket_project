#include <QCoreApplication>
#include <QApplication>
#include <QDebug>
#include <QTimer>
#include <QDir>
#include <QStandardPaths>
#include <QCommandLineParser>
#include <QCommandLineOption>

// 基础通信模块
#include "tcpserver.h"
#include "tcpclient.h"
#include "udpsocket.h"

// 多媒体模块
#include "filetransfer.h"
#include "videocall.h"
#include "audiocall.h"

// 工业应用扩展模块
#include "userauthentication.h"
#include "sessionmanager.h"
#include "ticketsystem.h"
#include "annotationcollaboration.h"
#include "secureconnection.h"
#include "testclient.h"
#include "clientwindow.h"

int main(int argc, char *argv[])
{
    // 检查是否需要GUI
    bool needsGUI = false;
    for (int i = 1; i < argc; i++) {
        QString arg = QString::fromUtf8(argv[i]);
        if (arg == "--gui" || arg == "--client-gui") {
            needsGUI = true;
            break;
        }
    }
    
    if (needsGUI) {
        QApplication app(argc, argv);
        app.setApplicationName("Industrial Remote Expert Support System");
        app.setApplicationVersion("2.0.0");
        app.setOrganizationName("Industrial Solutions");
        
        // 简化的GUI启动
        ClientWindow window("GUI Client");
        window.show();
        
        qDebug() << "=== GUI Client Started ===";
        qDebug() << "Client Type: GUI Client";
        qDebug() << "Default Server: localhost:8080";
        qDebug() << "===========================";
        
        return app.exec();
    } else {
        QCoreApplication app(argc, argv);
        app.setApplicationName("Industrial Remote Expert Support System");
        app.setApplicationVersion("2.0.0");
        app.setOrganizationName("Industrial Solutions");
        
        // 命令行参数解析
        QCommandLineParser parser;
        parser.setApplicationDescription("Industrial Remote Expert Support System - Socket Communication Module");
        parser.addHelpOption();
        parser.addVersionOption();
        
        QCommandLineOption serverModeOption("server", "Run in server mode");
        QCommandLineOption clientModeOption("client", "Run in client mode");
        QCommandLineOption portOption(QStringList() << "p" << "port", "Port number", "port", "9000");
        QCommandLineOption udpPortOption("udp-port", "UDP port number", "udp-port", "9091");
        QCommandLineOption hostOption(QStringList() << "h" << "host", "Host address", "host", "localhost");
        QCommandLineOption secureOption("secure", "Enable SSL/TLS encryption");
        QCommandLineOption testModeOption("test", "Run in test mode with demo data");
        QCommandLineOption interactiveOption("interactive", "Run interactive test client");
        QCommandLineOption fieldWorkerOption("field", "Start as field worker client");
        QCommandLineOption expertOption("expert", "Start as remote expert client");
        
        parser.addOption(serverModeOption);
        parser.addOption(clientModeOption);
        parser.addOption(portOption);
        parser.addOption(udpPortOption);
        parser.addOption(hostOption);
        parser.addOption(secureOption);
        parser.addOption(testModeOption);
        parser.addOption(interactiveOption);
        parser.addOption(fieldWorkerOption);
        parser.addOption(expertOption);
        
        parser.process(app);
        
        bool isServer = parser.isSet(serverModeOption);
        bool isClient = parser.isSet(clientModeOption);
        bool useSecure = parser.isSet(secureOption);
        bool testMode = parser.isSet(testModeOption);
        bool interactiveMode = parser.isSet(interactiveOption);
        bool isFieldWorker = parser.isSet(fieldWorkerOption);
        bool isExpert = parser.isSet(expertOption);
        quint16 port = parser.value(portOption).toUInt();
        quint16 udpPort = parser.value(udpPortOption).toUInt();
        QString host = parser.value(hostOption);
        
        // 交互式模式优先级最高
        if (interactiveMode) {
            TestClient::ClientRole role = TestClient::FieldWorker;
            QString clientName = "InteractiveClient";
            
            if (isExpert) {
                role = TestClient::RemoteExpert;
                clientName = "ExpertClient";
            } else if (isFieldWorker) {
                role = TestClient::FieldWorker;
                clientName = "FieldClient";
            }
            
            qDebug() << "=== 启动交互式测试客户端 ===";
            qDebug() << "客户端名称:" << clientName;
            qDebug() << "客户端角色:" << (role == TestClient::FieldWorker ? "现场人员" : "远程专家");
            qDebug() << "服务器地址:" << host << ":" << port;
            qDebug() << "==============================";
            
            TestClient testClient(clientName, role);
            testClient.connectToServer(host, port);
            
            // 延迟启动交互模式，等待连接建立
            QTimer::singleShot(2000, [&testClient]() {
                testClient.startInteractiveMode();
            });
            
            return app.exec();
        }
        
        if (!isServer && !isClient) {
            // 默认运行模式：强制运行服务器用于测试
            isServer = true;
            isClient = false;
            testMode = false;
            qDebug() << "🔧 Force starting server mode for testing";
        }
        
        qDebug() << "=== Industrial Remote Expert Support System ===";
        qDebug() << "Version:" << app.applicationVersion();
        qDebug() << "Mode:" << (isServer ? "Server" : "") << (isClient ? "Client" : "");
        qDebug() << "Security:" << (useSecure ? "Enabled (SSL/TLS)" : "Disabled");
        qDebug() << "Host:" << host << "Port:" << port;
        qDebug() << "Test Mode:" << (testMode ? "Enabled" : "Disabled");
        qDebug() << "================================================";
        
        // 创建核心组件
        TcpServer *server = nullptr;
        TcpClient *client = nullptr;
        UdpSocket *udpSocket = nullptr;
        
        // 创建工业应用模块
        UserAuthentication *userAuth = new UserAuthentication(&app);
        SessionManager *sessionManager = new SessionManager(&app);
        TicketSystem *ticketSystem = new TicketSystem(&app);
        AnnotationCollaboration *annotation = new AnnotationCollaboration(&app);
        SecureConnection *secureConn = nullptr;
        
        // 多媒体功能
        FileTransfer *fileTransfer = new FileTransfer(&app);
        VideoCall *videoCall = new VideoCall(&app);
        AudioCall *audioCall = new AudioCall(&app);
        
        // 配置安全连接
        if (useSecure) {
            secureConn = new SecureConnection(&app);
            secureConn->setSecurityLevel(SecureConnection::Enhanced);
        }
        
        if (isServer) {
            // 创建TCP服务器
            server = new TcpServer(&app);
            if (!server->startServer(port)) {
                qDebug() << "❌ Failed to start server on port" << port;
                return -1;
            }
            qDebug() << "✅ TCP Server started on port" << port;
            
            // 服务器信号连接
            QObject::connect(server, &TcpServer::clientConnected, [](const QString &address) {
                qDebug() << "🔗 Server: Client connected from" << address;
            });
            
            QObject::connect(server, &TcpServer::clientDisconnected, [](const QString &address) {
                qDebug() << "📴 Server: Client disconnected from" << address;
            });
            
            QObject::connect(server, &TcpServer::newMessage, [](const QString &message, const QString &from) {
                qDebug() << "📥 Server received from" << from << ":" << message;
            });
        }
        
        if (isClient) {
            // 创建TCP客户端
            client = new TcpClient(&app);
            
            // 客户端信号连接
            QObject::connect(client, &TcpClient::connected, []() {
                qDebug() << "✅ Client: Connected to server";
            });
            
            QObject::connect(client, &TcpClient::disconnected, []() {
                qDebug() << "📴 Client: Disconnected from server";
            });
            
            QObject::connect(client, &TcpClient::newMessage, [](const QString &message) {
                qDebug() << "📨 Client received:" << message;
            });
            
            QObject::connect(client, &TcpClient::errorOccurred, [](const QString &error) {
                qDebug() << "❌ Client error:" << error;
            });
            
            // 设置多媒体组件的socket连接
            QTimer::singleShot(1500, [&]() {
                if (client->getSocket()) {
                    fileTransfer->setSocket(client->getSocket());
                    videoCall->setSocket(client->getSocket());
                    audioCall->setSocket(client->getSocket());
                    userAuth->setSocket(client->getSocket());
                    sessionManager->setSocket(client->getSocket());
                    ticketSystem->setSocket(client->getSocket());
                    annotation->setSocket(client->getSocket());
                }
            });
        }
        
        // 创建UDP套接字
        udpSocket = new UdpSocket(&app);
        if (!udpSocket->bindSocket(udpPort)) {
            qDebug() << "❌ Failed to bind UDP socket to port" << udpPort;
        } else {
            qDebug() << "✅ UDP Socket bound to port" << udpPort;
        }
        
        QObject::connect(udpSocket, &UdpSocket::readyRead, [udpSocket](const QString &message, const QString &from, quint16 port) {
            qDebug() << "📡 UDP received from" << from << ":" << port << "-" << message;
            udpSocket->sendMessage(from, port, "UDP Echo: " + message);
        });
        
        // 配置工业应用模块之间的连接
        sessionManager->setUserAuthentication(userAuth);
        
        if (testMode) {
            qDebug() << "🧪 Starting test mode demonstrations...";
            
            // 连接客户端到服务器
            if (client && server) {
                QTimer::singleShot(1000, [client, host, port]() {
                    client->connectToServer(host, port);
                });
            }
            
            // 测试用户认证
            QTimer::singleShot(2000, [userAuth]() {
                qDebug() << "Testing user authentication...";
                userAuth->loginUser("expert", "expert123");
            });
            
            // 测试文本消息
            QTimer::singleShot(3000, [client]() {
                if (client) {
                    client->sendTextMessage("Hello from Industrial Support Client!");
                }
            });
        }
        
        qDebug() << "";
        qDebug() << "🚀 Industrial Remote Expert Support System is running...";
        qDebug() << "💡 Features available:";
        qDebug() << "   • TCP/UDP Communication with SSL/TLS support";
        qDebug() << "   • User Authentication & Role Management";
        qDebug() << "   • Expert Session Management & Assignment";
        qDebug() << "   • Work Order Ticket System";
        qDebug() << "   • Real-time Annotation & Collaboration";
        qDebug() << "   • File Transfer (Documents, Images, Videos)";
        qDebug() << "   • Video Calling & Screen Sharing";
        qDebug() << "   • Audio Communication";
        qDebug() << "";
        qDebug() << "👨‍💻 For manual testing:";
        qDebug() << "   TCP: telnet" << host << port;
        qDebug() << "   UDP: echo 'test' | nc -u" << host << udpPort;
        qDebug() << "";
        qDebug() << "⏹️  Press Ctrl+C to exit";
        
        return app.exec();
    }
}