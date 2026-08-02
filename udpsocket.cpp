#include "udpsocket.h"
#include <QDebug>

UdpSocket::UdpSocket(QObject *parent)
    : QObject(parent)
    , _socket(new QUdpSocket(this))
    , _boundPort(0)
{
    connect(_socket, &QUdpSocket::readyRead, this, &UdpSocket::readPendingDatagrams);
    qDebug() << "UdpSocket created";
}

UdpSocket::~UdpSocket()
{
    if (_socket->state() == QUdpSocket::BoundState) {
        _socket->close();
    }
    qDebug() << "UdpSocket destroyed";
}

bool UdpSocket::bindSocket(quint16 port)
{
    if (_socket->bind(QHostAddress::Any, port)) {
        _boundPort = port;
        qDebug() << "UDP socket bound to port" << port;
        return true;
    } else {
        qDebug() << "Failed to bind UDP socket to port" << port << ":" << _socket->errorString();
        return false;
    }
}

void UdpSocket::sendMessage(const QString &host, quint16 port, const QString &message)
{
    QByteArray data = message.toUtf8();
    QHostAddress address(host);
    
    qint64 bytesWritten = _socket->writeDatagram(data, address, port);
    if (bytesWritten == -1) {
        qDebug() << "Failed to send UDP message to" << host << ":" << port << "-" << _socket->errorString();
    } else {
        qDebug() << "Sent UDP message to" << host << ":" << port << "-" << message;
    }
}

void UdpSocket::readPendingDatagrams()
{
    while (_socket->hasPendingDatagrams()) {
        QNetworkDatagram datagram = _socket->receiveDatagram();
        
        if (datagram.isValid()) {
            QString message = QString::fromUtf8(datagram.data());
            QString senderAddress = datagram.senderAddress().toString();
            quint16 senderPort = datagram.senderPort();
            
            qDebug() << "Received UDP datagram from" << senderAddress << ":" << senderPort << "-" << message;
            emit readyRead(message, senderAddress, senderPort);
        } else {
            qDebug() << "Received invalid UDP datagram";
        }
    }
}