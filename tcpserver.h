#ifndef TCPSERVER_H
#define TCPSERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>
#include <QDataStream>
#include <QByteArray>
#include <QHostAddress>
#include <QJsonObject>
#include <QJsonDocument>

class TcpServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit TcpServer(QObject *parent = nullptr);
    ~TcpServer();
    
    bool startServer(quint16 port);
    void stopServer();

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void readyRead();
    void disconnected();

signals:
    void newMessage(const QString &message, const QString &from);
    void clientConnected(const QString &address);
    void clientDisconnected(const QString &address);

private:
    enum MessageType {
        TextMessage = 1,
        HeartbeatRequest = 2,
        HeartbeatResponse = 3,
        // Authentication messages (matching UserAuthentication)
        LoginRequest = 8,
        LoginResponse = 9,
        LogoutRequest = 10,
        UserInfoRequest = 11,
        UserInfoResponse = 12,
        PermissionCheck = 13,
        SessionValidation = 14
    };
    
    void processPacket(QTcpSocket *socket, const QByteArray &data);
    void processLoginRequest(QTcpSocket *socket, const QByteArray &data);
    void sendMessage(QTcpSocket *socket, MessageType type, const QByteArray &data = QByteArray());
    void broadcastMessage(MessageType type, const QByteArray &data = QByteArray());
    
    QList<QTcpSocket*> _sockets;
    quint32 _nextBlockSize;
};

#endif // TCPSERVER_H