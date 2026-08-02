#ifndef UDPSOCKET_H
#define UDPSOCKET_H

#include <QObject>
#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QHostAddress>

class UdpSocket : public QObject
{
    Q_OBJECT

public:
    explicit UdpSocket(QObject *parent = nullptr);
    ~UdpSocket();
    
    bool bindSocket(quint16 port);
    void sendMessage(const QString &host, quint16 port, const QString &message);

private slots:
    void readPendingDatagrams();

signals:
    void readyRead(const QString &message, const QString &fromAddress, quint16 fromPort);

private:
    QUdpSocket *_socket;
    quint16 _boundPort;
};

#endif // UDPSOCKET_H