#include "tcpclient.h"
#include <QDebug>
#include <QHostAddress>

TcpClient::TcpClient(QObject *parent)
    : QObject(parent)
    , _socket(new QTcpSocket(this))
    , _heartbeatTimer(new QTimer(this))
    , _heartbeatCheckTimer(new QTimer(this))
    , _reconnectTimer(new QTimer(this))
    , _nextBlockSize(0)
    , _heartbeatReceived(false)
    , _reconnectAttempts(0)
    , _serverPort(0)
{
    connect(_socket, &QTcpSocket::connected, this, &TcpClient::onConnected);
    connect(_socket, &QTcpSocket::disconnected, this, &TcpClient::onDisconnected);
    connect(_socket, &QTcpSocket::readyRead, this, &TcpClient::readyRead);
    connect(_socket, SIGNAL(error(QAbstractSocket::SocketError)),
            this, SLOT(onError(QAbstractSocket::SocketError)));
    
    connect(_heartbeatTimer, &QTimer::timeout, this, &TcpClient::sendHeartbeat);
    connect(_heartbeatCheckTimer, &QTimer::timeout, this, &TcpClient::checkHeartbeat);
    connect(_reconnectTimer, &QTimer::timeout, this, &TcpClient::reconnectToServer);
    
    _heartbeatTimer->setSingleShot(false);
    _heartbeatCheckTimer->setSingleShot(true);
    _reconnectTimer->setSingleShot(true);
    
    qDebug() << "TcpClient created";
}

TcpClient::~TcpClient()
{
    disconnectFromServer();
    qDebug() << "TcpClient destroyed";
}

void TcpClient::connectToServer(const QString &host, quint16 port)
{
    _serverHost = host;
    _serverPort = port;
    _reconnectAttempts = 0;
    
    if (_socket->state() == QTcpSocket::ConnectedState) {
        qDebug() << "Already connected to server";
        return;
    }
    
    qDebug() << "Connecting to server" << host << ":" << port;
    _socket->connectToHost(host, port);
}

void TcpClient::disconnectFromServer()
{
    stopHeartbeat();
    _reconnectTimer->stop();
    
    if (_socket->state() == QTcpSocket::ConnectedState) {
        _socket->disconnectFromHost();
    }
}

void TcpClient::sendTextMessage(const QString &message)
{
    if (_socket->state() != QTcpSocket::ConnectedState) {
        qDebug() << "Cannot send message: not connected to server";
        return;
    }
    
    sendMessage(TextMessage, message.toUtf8());
    qDebug() << "Sent text message:" << message;
}

void TcpClient::onConnected()
{
    _reconnectAttempts = 0;
    _reconnectTimer->stop();
    
    qDebug() << "Connected to server";
    startHeartbeat();
    emit connected();
}

void TcpClient::onDisconnected()
{
    stopHeartbeat();
    qDebug() << "Disconnected from server";
    emit disconnected();
    
    // Attempt to reconnect if we haven't exceeded max attempts
    if (_reconnectAttempts < MAX_RECONNECT_ATTEMPTS && !_serverHost.isEmpty()) {
        qDebug() << "Will attempt to reconnect in" << (RECONNECT_INTERVAL / 1000) << "seconds...";
        _reconnectTimer->start(RECONNECT_INTERVAL);
    }
}

void TcpClient::readyRead()
{
    QDataStream stream(_socket);
    stream.setVersion(QDataStream::Qt_5_12);
    
    forever {
        if (_nextBlockSize == 0) {
            if (_socket->bytesAvailable() < sizeof(quint32))
                break;
            stream >> _nextBlockSize;
        }
        
        if (_socket->bytesAvailable() < _nextBlockSize)
            break;
            
        QByteArray data;
        stream >> data;
        
        processPacket(data);
        
        _nextBlockSize = 0;
    }
}

void TcpClient::onError(QAbstractSocket::SocketError error)
{
    QString errorString;
    switch (error) {
        case QAbstractSocket::ConnectionRefusedError:
            errorString = "Connection refused";
            break;
        case QAbstractSocket::RemoteHostClosedError:
            errorString = "Remote host closed connection";
            break;
        case QAbstractSocket::HostNotFoundError:
            errorString = "Host not found";
            break;
        case QAbstractSocket::SocketTimeoutError:
            errorString = "Socket timeout";
            break;
        case QAbstractSocket::NetworkError:
            errorString = "Network error";
            break;
        default:
            errorString = _socket->errorString();
            break;
    }
    
    qDebug() << "Socket error:" << errorString;
    emit errorOccurred(errorString);
}

void TcpClient::sendHeartbeat()
{
    if (_socket->state() == QTcpSocket::ConnectedState) {
        sendMessage(HeartbeatRequest);
        _heartbeatReceived = false;
        _heartbeatCheckTimer->start(HEARTBEAT_TIMEOUT);
        qDebug() << "Sent heartbeat request";
    }
}

void TcpClient::checkHeartbeat()
{
    if (!_heartbeatReceived) {
        qDebug() << "Heartbeat timeout - disconnecting";
        _socket->disconnectFromHost();
    }
}

void TcpClient::processPacket(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    MessageType type = static_cast<MessageType>(data.at(0));
    QByteArray payload = data.mid(1);
    
    switch (type) {
        case TextMessage: {
            QString message = QString::fromUtf8(payload);
            qDebug() << "Received text message:" << message;
            emit newMessage(message);
            break;
        }
        case HeartbeatRequest:
            qDebug() << "Received heartbeat request";
            sendMessage(HeartbeatResponse);
            break;
        case HeartbeatResponse:
            qDebug() << "Received heartbeat response";
            _heartbeatReceived = true;
            _heartbeatCheckTimer->stop();
            break;
        case LoginResponse:
        case LogoutRequest:
        case UserInfoRequest:
        case UserInfoResponse:
        case PermissionCheck:
        case SessionValidation:
            qDebug() << "Received authentication message type:" << type;
            emit authDataReceived(data); // 发送完整的消息数据给认证模块
            break;
        default:
            qDebug() << "Unknown message type" << type;
            break;
    }
}

void TcpClient::sendMessage(MessageType type, const QByteArray &data)
{
    if (_socket->state() != QTcpSocket::ConnectedState)
        return;
        
    QByteArray packet;
    packet.append(static_cast<char>(type));
    packet.append(data);
    
    QByteArray block;
    QDataStream stream(&block, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << quint32(0);
    stream << packet;
    stream.device()->seek(0);
    stream << quint32(block.size() - sizeof(quint32));
    
    _socket->write(block);
}

void TcpClient::startHeartbeat()
{
    _heartbeatTimer->start(HEARTBEAT_INTERVAL);
    _heartbeatReceived = true;
}

void TcpClient::stopHeartbeat()
{
    _heartbeatTimer->stop();
    _heartbeatCheckTimer->stop();
}

void TcpClient::reconnectToServer()
{
    if (_reconnectAttempts >= MAX_RECONNECT_ATTEMPTS) {
        qDebug() << "Maximum reconnection attempts reached";
        return;
    }
    
    _reconnectAttempts++;
    qDebug() << "Reconnection attempt" << _reconnectAttempts << "of" << MAX_RECONNECT_ATTEMPTS;
    
    _socket->connectToHost(_serverHost, _serverPort);
}