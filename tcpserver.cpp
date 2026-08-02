#include "tcpserver.h"
#include <QDebug>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

TcpServer::TcpServer(QObject *parent)
    : QTcpServer(parent)
    , _nextBlockSize(0)
{
    qDebug() << "TcpServer created";
}

TcpServer::~TcpServer()
{
    stopServer();
    qDebug() << "TcpServer destroyed";
}

bool TcpServer::startServer(quint16 port)
{
    if (listen(QHostAddress::Any, port)) {
        qDebug() << "TcpServer listening on port" << port;
        return true;
    } else {
        qDebug() << "TcpServer failed to start:" << errorString();
        return false;
    }
}

void TcpServer::stopServer()
{
    // Disconnect all clients
    for (QTcpSocket *socket : _sockets) {
        socket->disconnectFromHost();
        socket->deleteLater();
    }
    _sockets.clear();
    
    close();
    qDebug() << "TcpServer stopped";
}

void TcpServer::incomingConnection(qintptr socketDescriptor)
{
    QTcpSocket *socket = new QTcpSocket(this);
    if (socket->setSocketDescriptor(socketDescriptor)) {
        _sockets.append(socket);
        
        connect(socket, &QTcpSocket::readyRead, this, &TcpServer::readyRead);
        connect(socket, &QTcpSocket::disconnected, this, &TcpServer::disconnected);
        
        QString clientAddress = socket->peerAddress().toString();
        qDebug() << "New client connected:" << clientAddress;
        emit clientConnected(clientAddress);
    } else {
        socket->deleteLater();
        qDebug() << "Failed to set socket descriptor";
    }
}

void TcpServer::readyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;
    
    // 先检查是否有足够的数据用于二进制协议
    if (socket->bytesAvailable() >= sizeof(quint32)) {
        // 尝试二进制协议
        QDataStream stream(socket);
        stream.setVersion(QDataStream::Qt_5_12);
        
        forever {
            if (_nextBlockSize == 0) {
                if (socket->bytesAvailable() < sizeof(quint32))
                    break;
                stream >> _nextBlockSize;
            }
            
            if (socket->bytesAvailable() < _nextBlockSize)
                break;
                
            QByteArray data;
            stream >> data;
            
            processPacket(socket, data);
            
            _nextBlockSize = 0;
        }
        return;
    }
    
    // 如果不是二进制协议，尝试原始文本数据（用于telnet/nc测试）
    QByteArray rawData = socket->readAll();
    if (!rawData.isEmpty()) {
        QString textMessage = QString::fromUtf8(rawData).trimmed();
        if (!textMessage.isEmpty()) {
            qDebug() << "📥 Server received from" << socket->peerAddress().toString() << ":" << textMessage;
            
            // 回显消息
            QString response = "Echo: " + textMessage + "\r\n";
            socket->write(response.toUtf8());
            socket->flush();
            
            emit newMessage(textMessage, socket->peerAddress().toString());
        }
    }
}

void TcpServer::disconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;
    
    QString clientAddress = socket->peerAddress().toString();
    _sockets.removeAll(socket);
    socket->deleteLater();
    
    qDebug() << "Client disconnected:" << clientAddress;
    emit clientDisconnected(clientAddress);
}

void TcpServer::processPacket(QTcpSocket *socket, const QByteArray &data)
{
    if (data.size() < 1) return;
    
    MessageType type = static_cast<MessageType>(data.at(0));
    QByteArray payload = data.mid(1);
    
    QString clientAddress = socket->peerAddress().toString();
    
    switch (type) {
        case TextMessage: {
            QString message = QString::fromUtf8(payload);
            qDebug() << "📥 Received text message from" << clientAddress << ":" << message;
            emit newMessage(message, clientAddress);
            
            // 获取发送者的简化地址（只取IP最后一段）
            QString shortAddress = clientAddress.split(".").last();
            QString senderName = QString("Client-%1").arg(shortAddress);
            
            // 广播消息给所有连接的客户端
            QString broadcastMsg = QString("%1: %2").arg(senderName, message);
            broadcastMessage(TextMessage, broadcastMsg.toUtf8());
            break;
        }
        case HeartbeatRequest:
            qDebug() << "Received heartbeat request from" << clientAddress;
            sendMessage(socket, HeartbeatResponse);
            break;
        case HeartbeatResponse:
            qDebug() << "Received heartbeat response from" << clientAddress;
            break;
        case LoginRequest: {
            qDebug() << "📥 Received login request from" << clientAddress;
            processLoginRequest(socket, payload);
            break;
        }
        case LogoutRequest:
            qDebug() << "📥 Received logout request from" << clientAddress;
            // Handle logout
            break;
        default:
            qDebug() << "Unknown message type" << type << "from" << clientAddress;
            break;
    }
}

void TcpServer::processLoginRequest(QTcpSocket *socket, const QByteArray &data)
{
    QString clientAddress = socket->peerAddress().toString();
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "❌ Failed to parse login JSON from" << clientAddress;
        return;
    }
    
    QJsonObject loginData = doc.object();
    QString username = loginData["username"].toString();
    QString hashedPassword = loginData["password"].toString();
    
    qDebug() << "🔐 Processing login for user:" << username;
    
    // 简化的认证逻辑 - 在实际环境中应该从数据库验证
    bool authSuccess = false;
    QString userRole = "FieldWorker";
    
    // 预定义的测试用户
    if (username == "field_worker" && !hashedPassword.isEmpty()) {
        authSuccess = true;
        userRole = "FieldWorker";
    } else if (username == "expert" && !hashedPassword.isEmpty()) {
        authSuccess = true;
        userRole = "RemoteExpert";
    } else if (username == "admin" && !hashedPassword.isEmpty()) {
        authSuccess = true;
        userRole = "Administrator";
    }
    
    // 构建响应
    QJsonObject response;
    if (authSuccess) {
        response["success"] = true;
        response["userId"] = username + "_" + QString::number(qrand() % 10000);
        response["username"] = username;
        response["role"] = userRole;
        response["sessionToken"] = "session_" + QString::number(qrand() % 100000);
        response["message"] = "Authentication successful";
        qDebug() << "✅ Authentication successful for" << username << "from" << clientAddress;
    } else {
        response["success"] = false;
        response["message"] = "Invalid username or password";
        qDebug() << "❌ Authentication failed for" << username << "from" << clientAddress;
    }
    
    // 发送响应
    QJsonDocument responseDoc(response);
    sendMessage(socket, LoginResponse, responseDoc.toJson(QJsonDocument::Compact));
}

void TcpServer::sendMessage(QTcpSocket *socket, MessageType type, const QByteArray &data)
{
    if (!socket || socket->state() != QTcpSocket::ConnectedState)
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
    
    socket->write(block);
}

void TcpServer::broadcastMessage(MessageType type, const QByteArray &data)
{
    qDebug() << "📢 Broadcasting message to" << _sockets.size() << "clients";
    
    for (QTcpSocket *socket : _sockets) {
        if (socket && socket->state() == QTcpSocket::ConnectedState) {
            sendMessage(socket, type, data);
        }
    }
}