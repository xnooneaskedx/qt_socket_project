#ifndef SECURECONNECTION_H
#define SECURECONNECTION_H

#include <QObject>
#include <QSslSocket>
#include <QSslConfiguration>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslError>
#include <QString>
#include <QByteArray>
#include <QTimer>
#include <QDateTime>

class SecureConnection : public QObject
{
    Q_OBJECT

public:
    enum SecurityLevel {
        None,           // 无加密
        Basic,          // 基本TLS
        Enhanced,       // 增强TLS
        MutualAuth      // 双向认证
    };

    enum ConnectionState {
        Disconnected,
        Connecting,
        Handshaking,
        Connected,
        Encrypted,
        Error
    };

    explicit SecureConnection(QObject *parent = nullptr);
    ~SecureConnection();

    // SSL配置
    void setSecurityLevel(SecurityLevel level);
    void setCertificate(const QSslCertificate &certificate);
    void setPrivateKey(const QSslKey &key);
    void setCaCertificates(const QList<QSslCertificate> &certificates);
    void setPeerVerifyMode(QSslSocket::PeerVerifyMode mode);
    
    // 连接管理
    void connectToHostSecurely(const QString &host, quint16 port);
    void startServerEncryption();
    void disconnectFromHost();
    
    // 数据传输
    qint64 writeEncrypted(const QByteArray &data);
    QByteArray readEncrypted();
    
    // 状态查询
    ConnectionState getConnectionState() const { return _connectionState; }
    bool isEncrypted() const;
    QString getPeerCertificateInfo() const;
    QSslCipher getCipher() const;
    QString getProtocolVersion() const;
    
    // 证书管理
    bool loadCertificateFromFile(const QString &certPath, const QString &keyPath, const QString &password = "");
    bool generateSelfSignedCertificate(const QString &commonName);
    void saveCertificateToFile(const QString &certPath, const QString &keyPath) const;
    
    // 获取底层socket（用于集成到现有代码）
    QSslSocket* getSocket() { return _sslSocket; }

signals:
    void securelyConnected();
    void encryptionStarted();
    void connectionError(const QString &error);
    void sslErrors(const QList<QSslError> &errors);
    void certificateValidated();
    void dataReceived();
    void connectionStateChanged(ConnectionState state);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onSslErrors(const QList<QSslError> &errors);
    void onEncrypted();
    void onReadyRead();
    void onPeerVerifyError(const QSslError &error);

private:
    void setupSslConfiguration();
    void updateConnectionState(ConnectionState newState);
    QSslConfiguration createSecureConfiguration() const;
    bool validatePeerCertificate(const QSslCertificate &certificate) const;
    QString sslErrorToString(const QSslError &error) const;
    
    QSslSocket *_sslSocket;
    SecurityLevel _securityLevel;
    ConnectionState _connectionState;
    
    // SSL配置
    QSslCertificate _localCertificate;
    QSslKey _privateKey;
    QList<QSslCertificate> _caCertificates;
    QSslSocket::PeerVerifyMode _peerVerifyMode;
    
    // 连接信息
    QString _hostName;
    quint16 _port;
    QDateTime _connectionTime;
    QTimer *_heartbeatTimer;
    
    // 安全配置
    bool _allowSelfSignedCertificates;
    bool _enforceStrongCiphers;
    QStringList _allowedCiphers;
    QStringList _allowedProtocols;
};

#endif // SECURECONNECTION_H