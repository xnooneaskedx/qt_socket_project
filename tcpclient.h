#ifndef TCPCLIENT_H
#define TCPCLIENT_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <QDataStream>
#include <QByteArray>

class TcpClient : public QObject
{
    Q_OBJECT

public:
    explicit TcpClient(QObject *parent = nullptr);
    ~TcpClient();
    
    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    void sendTextMessage(const QString &message);
    
    QTcpSocket* getSocket() const { return _socket; }

private slots:
    void onConnected();
    void onDisconnected();
    void readyRead();
    void onError(QAbstractSocket::SocketError error);
    void sendHeartbeat();
    void checkHeartbeat();

signals:
    void connected();
    void disconnected();
    void newMessage(const QString &message);
    void authDataReceived(const QByteArray &data); // 新增认证数据信号
    void errorOccurred(const QString &error);

private:
    enum MessageType {
        TextMessage = 1,
        HeartbeatRequest = 2,
        HeartbeatResponse = 3,
        // Authentication messages (matching server)
        LoginRequest = 8,
        LoginResponse = 9,
        LogoutRequest = 10,
        UserInfoRequest = 11,
        UserInfoResponse = 12,
        PermissionCheck = 13,
        SessionValidation = 14
    };
    
    void processPacket(const QByteArray &data);
    void sendMessage(MessageType type, const QByteArray &data = QByteArray());
    void startHeartbeat();
    void stopHeartbeat();
    void reconnectToServer();
    
    QTcpSocket *_socket;
    QTimer *_heartbeatTimer;
    QTimer *_heartbeatCheckTimer;
    QTimer *_reconnectTimer;
    
    quint32 _nextBlockSize;
    bool _heartbeatReceived;
    int _reconnectAttempts;
    
    QString _serverHost;
    quint16 _serverPort;
    
    static const int HEARTBEAT_INTERVAL = 30000; // 30 seconds
    static const int HEARTBEAT_TIMEOUT = 60000;  // 60 seconds
    static const int RECONNECT_INTERVAL = 5000;  // 5 seconds
    static const int MAX_RECONNECT_ATTEMPTS = 10;
};

#endif // TCPCLIENT_H