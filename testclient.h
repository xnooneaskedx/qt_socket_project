#ifndef TESTCLIENT_H
#define TESTCLIENT_H

#include <QObject>
#include <QTimer>
#include <QTextStream>
#include <QSocketNotifier>
#include <QThread>
#include "tcpclient.h"
#include "userauthentication.h"
#include "sessionmanager.h"
#include "ticketsystem.h"
#include "annotationcollaboration.h"
#include "filetransfer.h"
#include "videocall.h"
#include "audiocall.h"

class TestClient : public QObject
{
    Q_OBJECT

public:
    enum ClientRole {
        FieldWorker,
        RemoteExpert
    };

    explicit TestClient(const QString &clientName, ClientRole role, QObject *parent = nullptr);
    ~TestClient();

    void connectToServer(const QString &host, quint16 port);
    void startInteractiveMode();

private slots:
    void onConnected();
    void onDisconnected();
    void onMessageReceived(const QString &message);
    void onAuthenticationSuccess();
    void onFileTransferProgress(qint64 bytes, qint64 total);
    void onFileTransferCompleted(const QString &fileName);
    void onTicketCreated(const TicketSystem::WorkOrderTicket &ticket);
    void onSupportRequestCreated(const QString &requestId);
    void onAnnotationCreated(const QString &annotationId);
    void processUserInput();

private:
    void setupConnections();
    void showMainMenu();
    void handleMenuChoice(int choice);
    
    // 功能测试方法
    void testBasicCommunication();
    void testFileTransfer();
    void testUserAuthentication();
    void testSupportRequest();
    void testTicketSystem();
    void testAnnotation();
    void testMultimedia();
    void sendMessageToOtherClients();
    void showSystemStatus();
    
    QString _clientName;
    ClientRole _role;
    
    // 核心组件
    TcpClient *_tcpClient;
    UserAuthentication *_userAuth;
    SessionManager *_sessionManager;
    TicketSystem *_ticketSystem;
    AnnotationCollaboration *_annotation;
    FileTransfer *_fileTransfer;
    VideoCall *_videoCall;
    AudioCall *_audioCall;
    
    // UI组件
    QTextStream *_cin;
    QSocketNotifier *_inputNotifier;
    QTimer *_inputTimer;
    
    bool _isConnected;
    bool _isAuthenticated;
    QString _currentUserId;
};

#endif // TESTCLIENT_H