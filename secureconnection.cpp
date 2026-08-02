#include "secureconnection.h"
#include <QDebug>
#include <QSslCipher>
#include <QNetworkProxy>
#include <QFile>
#include <QStandardPaths>
#include <QDir>
#include <QCryptographicHash>
#include <QRandomGenerator>

SecureConnection::SecureConnection(QObject *parent)
    : QObject(parent)
    , _sslSocket(new QSslSocket(this))
    , _securityLevel(Enhanced)
    , _connectionState(Disconnected)
    , _peerVerifyMode(QSslSocket::VerifyPeer)
    , _port(0)
    , _heartbeatTimer(new QTimer(this))
    , _allowSelfSignedCertificates(false)
    , _enforceStrongCiphers(true)
{
    // 连接SSL socket信号
    connect(_sslSocket, &QSslSocket::connected, this, &SecureConnection::onSocketConnected);
    connect(_sslSocket, &QSslSocket::disconnected, this, &SecureConnection::onSocketDisconnected);
    connect(_sslSocket, SIGNAL(error(QAbstractSocket::SocketError)),
            this, SLOT(onSocketError(QAbstractSocket::SocketError)));
    connect(_sslSocket, SIGNAL(sslErrors(QList<QSslError>)),
            this, SLOT(onSslErrors(QList<QSslError>)));
    connect(_sslSocket, &QSslSocket::encrypted, this, &SecureConnection::onEncrypted);
    connect(_sslSocket, &QSslSocket::readyRead, this, &SecureConnection::onReadyRead);
    connect(_sslSocket, &QSslSocket::peerVerifyError, this, &SecureConnection::onPeerVerifyError);
    
    // 设置心跳定时器
    _heartbeatTimer->setInterval(30000); // 30秒心跳
    _heartbeatTimer->setSingleShot(false);
    
    // 配置强加密套件
    _allowedCiphers = QStringList()
        << "ECDHE-RSA-AES256-GCM-SHA384"
        << "ECDHE-RSA-AES128-GCM-SHA256"
        << "ECDHE-ECDSA-AES256-GCM-SHA384"
        << "ECDHE-ECDSA-AES128-GCM-SHA256"
        << "DHE-RSA-AES256-GCM-SHA384"
        << "DHE-RSA-AES128-GCM-SHA256";
    
    _allowedProtocols = QStringList()
        << "TLSv1.2"
        << "TLSv1.3";
    
    setupSslConfiguration();
    
    qDebug() << "SecureConnection created with security level:" << _securityLevel;
}

SecureConnection::~SecureConnection()
{
    if (_sslSocket->state() != QAbstractSocket::UnconnectedState) {
        _sslSocket->disconnectFromHost();
        _sslSocket->waitForDisconnected(3000);
    }
    
    qDebug() << "SecureConnection destroyed";
}

void SecureConnection::setSecurityLevel(SecurityLevel level)
{
    _securityLevel = level;
    setupSslConfiguration();
    qDebug() << "Security level updated to:" << level;
}

void SecureConnection::setCertificate(const QSslCertificate &certificate)
{
    _localCertificate = certificate;
    setupSslConfiguration();
    qDebug() << "Local certificate set:" << certificate.subjectInfo(QSslCertificate::CommonName).first();
}

void SecureConnection::setPrivateKey(const QSslKey &key)
{
    _privateKey = key;
    setupSslConfiguration();
    qDebug() << "Private key set, type:" << key.type();
}

void SecureConnection::setCaCertificates(const QList<QSslCertificate> &certificates)
{
    _caCertificates = certificates;
    setupSslConfiguration();
    qDebug() << "CA certificates set, count:" << certificates.size();
}

void SecureConnection::setPeerVerifyMode(QSslSocket::PeerVerifyMode mode)
{
    _peerVerifyMode = mode;
    setupSslConfiguration();
    qDebug() << "Peer verify mode set to:" << mode;
}

void SecureConnection::connectToHostSecurely(const QString &host, quint16 port)
{
    if (_connectionState != Disconnected) {
        qDebug() << "Already connected or connecting";
        return;
    }
    
    _hostName = host;
    _port = port;
    
    updateConnectionState(Connecting);
    
    qDebug() << "Connecting securely to" << host << ":" << port;
    
    if (_securityLevel == None) {
        // 普通TCP连接
        _sslSocket->connectToHost(host, port);
    } else {
        // SSL/TLS连接
        _sslSocket->connectToHostEncrypted(host, port);
    }
}

void SecureConnection::startServerEncryption()
{
    if (_sslSocket->state() != QAbstractSocket::ConnectedState) {
        emit connectionError("Socket not connected, cannot start encryption");
        return;
    }
    
    if (_securityLevel == None) {
        qDebug() << "No encryption configured";
        return;
    }
    
    updateConnectionState(Handshaking);
    _sslSocket->startServerEncryption();
    
    qDebug() << "Server-side encryption started";
}

void SecureConnection::disconnectFromHost()
{
    if (_connectionState == Disconnected) {
        return;
    }
    
    _heartbeatTimer->stop();
    _sslSocket->disconnectFromHost();
    
    qDebug() << "Disconnecting from host";
}

qint64 SecureConnection::writeEncrypted(const QByteArray &data)
{
    if (_connectionState != Connected && _connectionState != Encrypted) {
        qDebug() << "Cannot write: not connected";
        return -1;
    }
    
    qint64 written = _sslSocket->write(data);
    if (written == -1) {
        qDebug() << "Write failed:" << _sslSocket->errorString();
    }
    
    return written;
}

QByteArray SecureConnection::readEncrypted()
{
    if (_connectionState != Connected && _connectionState != Encrypted) {
        qDebug() << "Cannot read: not connected";
        return QByteArray();
    }
    
    return _sslSocket->readAll();
}

bool SecureConnection::isEncrypted() const
{
    return _sslSocket->isEncrypted();
}

QString SecureConnection::getPeerCertificateInfo() const
{
    if (!_sslSocket->isEncrypted()) {
        return "Not encrypted";
    }
    
    QSslCertificate peerCert = _sslSocket->peerCertificate();
    if (peerCert.isNull()) {
        return "No peer certificate";
    }
    
    QStringList info;
    info << "Subject: " + (peerCert.subjectInfo(QSslCertificate::CommonName).isEmpty() ? 
                         "Unknown" : peerCert.subjectInfo(QSslCertificate::CommonName).first());
    info << "Issuer: " + (peerCert.issuerInfo(QSslCertificate::CommonName).isEmpty() ? 
                        "Unknown" : peerCert.issuerInfo(QSslCertificate::CommonName).first());
    info << "Valid from: " + peerCert.effectiveDate().toString(Qt::ISODate);
    info << "Valid to: " + peerCert.expiryDate().toString(Qt::ISODate);
    info << "Serial: " + peerCert.serialNumber();
    
    return info.join("\\n");
}

QSslCipher SecureConnection::getCipher() const
{
    return _sslSocket->sessionCipher();
}

QString SecureConnection::getProtocolVersion() const
{
    if (!_sslSocket->isEncrypted()) {
        return "Not encrypted";
    }
    
    return _sslSocket->sslConfiguration().protocol() == QSsl::TlsV1_2 ? "TLSv1.2" : "TLS";
}

bool SecureConnection::loadCertificateFromFile(const QString &certPath, const QString &keyPath, const QString &password)
{
    // 加载证书
    QFile certFile(certPath);
    if (!certFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to open certificate file:" << certPath;
        return false;
    }
    
    QSslCertificate certificate(&certFile, QSsl::Pem);
    certFile.close();
    
    if (certificate.isNull()) {
        qDebug() << "Invalid certificate file:" << certPath;
        return false;
    }
    
    // 加载私钥
    QFile keyFile(keyPath);
    if (!keyFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to open private key file:" << keyPath;
        return false;
    }
    
    QSslKey privateKey(&keyFile, QSsl::Rsa, QSsl::Pem, QSsl::PrivateKey, password.toUtf8());
    keyFile.close();
    
    if (privateKey.isNull()) {
        qDebug() << "Invalid private key file:" << keyPath;
        return false;
    }
    
    setCertificate(certificate);
    setPrivateKey(privateKey);
    
    qDebug() << "Certificate and key loaded successfully";
    return true;
}

bool SecureConnection::generateSelfSignedCertificate(const QString &commonName)
{
    // 注意：这是一个简化的实现，实际项目中应该使用专业的证书生成库
    qDebug() << "Self-signed certificate generation not implemented in this demo";
    qDebug() << "In production, use OpenSSL or similar library to generate certificates";
    qDebug() << "For testing, create certificates with: openssl req -x509 -newkey rsa:4096 -keyout key.pem -out cert.pem -days 365 -nodes";
    
    Q_UNUSED(commonName)
    return false;
}

void SecureConnection::saveCertificateToFile(const QString &certPath, const QString &keyPath) const
{
    if (_localCertificate.isNull() || _privateKey.isNull()) {
        qDebug() << "No certificate or key to save";
        return;
    }
    
    // 保存证书
    QFile certFile(certPath);
    if (certFile.open(QIODevice::WriteOnly)) {
        certFile.write(_localCertificate.toPem());
        certFile.close();
        qDebug() << "Certificate saved to:" << certPath;
    } else {
        qDebug() << "Failed to save certificate to:" << certPath;
    }
    
    // 保存私钥
    QFile keyFile(keyPath);
    if (keyFile.open(QIODevice::WriteOnly)) {
        keyFile.write(_privateKey.toPem());
        keyFile.close();
        qDebug() << "Private key saved to:" << keyPath;
    } else {
        qDebug() << "Failed to save private key to:" << keyPath;
    }
}

void SecureConnection::onSocketConnected()
{
    qDebug() << "Socket connected to" << _hostName << ":" << _port;
    
    if (_securityLevel == None) {
        updateConnectionState(Connected);
        emit securelyConnected();
    } else {
        updateConnectionState(Handshaking);
    }
}

void SecureConnection::onSocketDisconnected()
{
    qDebug() << "Socket disconnected";
    _heartbeatTimer->stop();
    updateConnectionState(Disconnected);
}

void SecureConnection::onSocketError(QAbstractSocket::SocketError error)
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
        case QAbstractSocket::SslHandshakeFailedError:
            errorString = "SSL handshake failed";
            break;
        default:
            errorString = _sslSocket->errorString();
            break;
    }
    
    qDebug() << "Socket error:" << errorString;
    updateConnectionState(Error);
    emit connectionError(errorString);
}

void SecureConnection::onSslErrors(const QList<QSslError> &errors)
{
    QStringList errorStrings;
    bool hasBlockingError = false;
    
    for (const QSslError &error : errors) {
        QString errorStr = sslErrorToString(error);
        errorStrings.append(errorStr);
        
        // 检查是否为可接受的错误
        bool isAcceptable = false;
        
        if (_allowSelfSignedCertificates) {
            if (error.error() == QSslError::SelfSignedCertificate ||
                error.error() == QSslError::SelfSignedCertificateInChain) {
                isAcceptable = true;
            }
        }
        
        if (error.error() == QSslError::HostNameMismatch && _hostName == "localhost") {
            isAcceptable = true; // 允许localhost的主机名不匹配
        }
        
        if (!isAcceptable) {
            hasBlockingError = true;
        }
        
        qDebug() << "SSL Error:" << errorStr << (isAcceptable ? "(Acceptable)" : "(Blocking)");
    }
    
    emit sslErrors(errors);
    
    if (!hasBlockingError) {
        // 忽略可接受的SSL错误
        _sslSocket->ignoreSslErrors(errors);
        qDebug() << "SSL errors ignored, continuing connection";
    } else {
        qDebug() << "Blocking SSL errors detected, connection will be terminated";
        updateConnectionState(Error);
    }
}

void SecureConnection::onEncrypted()
{
    qDebug() << "SSL encryption established";
    qDebug() << "Protocol:" << getProtocolVersion();
    qDebug() << "Cipher:" << _sslSocket->sessionCipher().name();
    
    updateConnectionState(Encrypted);
    _connectionTime = QDateTime::currentDateTime();
    _heartbeatTimer->start();
    
    emit encryptionStarted();
    emit securelyConnected();
}

void SecureConnection::onReadyRead()
{
    emit dataReceived();
}

void SecureConnection::onPeerVerifyError(const QSslError &error)
{
    qDebug() << "Peer verify error:" << sslErrorToString(error);
    
    // 根据安全策略决定是否接受错误
    bool acceptError = false;
    
    if (_allowSelfSignedCertificates && 
        (error.error() == QSslError::SelfSignedCertificate || 
         error.error() == QSslError::SelfSignedCertificateInChain)) {
        acceptError = true;
    }
    
    if (acceptError) {
        qDebug() << "Peer verify error accepted based on security policy";
    }
}

void SecureConnection::setupSslConfiguration()
{
    QSslConfiguration config = createSecureConfiguration();
    _sslSocket->setSslConfiguration(config);
}

void SecureConnection::updateConnectionState(ConnectionState newState)
{
    if (_connectionState != newState) {
        _connectionState = newState;
        emit connectionStateChanged(newState);
        
        QString stateStr;
        switch (newState) {
            case Disconnected: stateStr = "Disconnected"; break;
            case Connecting: stateStr = "Connecting"; break;
            case Handshaking: stateStr = "Handshaking"; break;
            case Connected: stateStr = "Connected"; break;
            case Encrypted: stateStr = "Encrypted"; break;
            case Error: stateStr = "Error"; break;
        }
        
        qDebug() << "Connection state changed to:" << stateStr;
    }
}

QSslConfiguration SecureConnection::createSecureConfiguration() const
{
    QSslConfiguration config;
    
    // 设置协议版本
    switch (_securityLevel) {
        case None:
            return config; // 返回默认配置，不使用SSL
            
        case Basic:
            config.setProtocol(QSsl::TlsV1_2OrLater);
            break;
            
        case Enhanced:
        case MutualAuth:
            config.setProtocol(QSsl::TlsV1_2OrLater);
            break;
    }
    
    // 设置证书和私钥
    if (!_localCertificate.isNull()) {
        config.setLocalCertificate(_localCertificate);
    }
    
    if (!_privateKey.isNull()) {
        config.setPrivateKey(_privateKey);
    }
    
    // 设置CA证书
    if (!_caCertificates.isEmpty()) {
        config.setCaCertificates(_caCertificates);
    }
    
    // 设置对等方验证模式
    config.setPeerVerifyMode(_peerVerifyMode);
    
    // 设置强加密套件
    if (_enforceStrongCiphers) {
        QList<QSslCipher> allowedCiphers;
        QList<QSslCipher> allCiphers = QSslSocket::supportedCiphers();
        
        for (const QSslCipher &cipher : allCiphers) {
            if (_allowedCiphers.contains(cipher.name())) {
                allowedCiphers.append(cipher);
            }
        }
        
        if (!allowedCiphers.isEmpty()) {
            config.setCiphers(allowedCiphers);
        }
    }
    
    // 其他安全配置
    config.setSslOption(QSsl::SslOptionDisableEmptyFragments, true);
    config.setSslOption(QSsl::SslOptionDisableSessionTickets, false);
    config.setSslOption(QSsl::SslOptionDisableCompression, true);
    config.setSslOption(QSsl::SslOptionDisableServerNameIndication, false);
    
    return config;
}

bool SecureConnection::validatePeerCertificate(const QSslCertificate &certificate) const
{
    if (certificate.isNull()) {
        return false;
    }
    
    // 检查证书有效期
    QDateTime now = QDateTime::currentDateTime();
    if (certificate.effectiveDate() > now || certificate.expiryDate() < now) {
        qDebug() << "Certificate is not within valid date range";
        return false;
    }
    
    // 检查证书主体信息
    QStringList commonNames = certificate.subjectInfo(QSslCertificate::CommonName);
    if (commonNames.isEmpty()) {
        qDebug() << "Certificate has no common name";
        return false;
    }
    
    // 检查主机名匹配（简化版）
    bool hostMatched = false;
    for (const QString &cn : commonNames) {
        if (cn == _hostName || cn == "*." + _hostName.split('.').mid(1).join('.')) {
            hostMatched = true;
            break;
        }
    }
    
    if (!hostMatched && !_allowSelfSignedCertificates) {
        qDebug() << "Certificate hostname does not match:" << commonNames.join(", ") << "vs" << _hostName;
        return false;
    }
    
    return true;
}

QString SecureConnection::sslErrorToString(const QSslError &error) const
{
    QString errorStr;
    
    switch (error.error()) {
        case QSslError::NoError:
            errorStr = "No error";
            break;
        case QSslError::UnableToGetIssuerCertificate:
            errorStr = "Unable to get issuer certificate";
            break;
        case QSslError::UnableToDecryptCertificateSignature:
            errorStr = "Unable to decrypt certificate signature";
            break;
        case QSslError::UnableToDecodeIssuerPublicKey:
            errorStr = "Unable to decode issuer public key";
            break;
        case QSslError::CertificateSignatureFailed:
            errorStr = "Certificate signature failed";
            break;
        case QSslError::CertificateNotYetValid:
            errorStr = "Certificate not yet valid";
            break;
        case QSslError::CertificateExpired:
            errorStr = "Certificate expired";
            break;
        case QSslError::InvalidNotBeforeField:
            errorStr = "Invalid not before field";
            break;
        case QSslError::InvalidNotAfterField:
            errorStr = "Invalid not after field";
            break;
        case QSslError::SelfSignedCertificate:
            errorStr = "Self signed certificate";
            break;
        case QSslError::SelfSignedCertificateInChain:
            errorStr = "Self signed certificate in chain";
            break;
        case QSslError::UnableToGetLocalIssuerCertificate:
            errorStr = "Unable to get local issuer certificate";
            break;
        case QSslError::UnableToVerifyFirstCertificate:
            errorStr = "Unable to verify first certificate";
            break;
        case QSslError::CertificateRevoked:
            errorStr = "Certificate revoked";
            break;
        case QSslError::InvalidCaCertificate:
            errorStr = "Invalid CA certificate";
            break;
        case QSslError::PathLengthExceeded:
            errorStr = "Path length exceeded";
            break;
        case QSslError::InvalidPurpose:
            errorStr = "Invalid purpose";
            break;
        case QSslError::CertificateUntrusted:
            errorStr = "Certificate untrusted";
            break;
        case QSslError::CertificateRejected:
            errorStr = "Certificate rejected";
            break;
        case QSslError::SubjectIssuerMismatch:
            errorStr = "Subject issuer mismatch";
            break;
        case QSslError::AuthorityIssuerSerialNumberMismatch:
            errorStr = "Authority issuer serial number mismatch";
            break;
        case QSslError::NoPeerCertificate:
            errorStr = "No peer certificate";
            break;
        case QSslError::HostNameMismatch:
            errorStr = "Host name mismatch";
            break;
        case QSslError::UnspecifiedError:
            errorStr = "Unspecified error";
            break;
        case QSslError::NoSslSupport:
            errorStr = "No SSL support";
            break;
        case QSslError::CertificateBlacklisted:
            errorStr = "Certificate blacklisted";
            break;
        default:
            errorStr = "Unknown SSL error";
            break;
    }
    
    return errorStr + " (" + error.errorString() + ")";
}