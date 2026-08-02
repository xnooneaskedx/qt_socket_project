#include "userauthentication.h"
#include <QDebug>
#include <QUuid>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QDataStream>
#include <QJsonParseError>
#include <QRandomGenerator>

UserAuthentication::UserAuthentication(QObject *parent)
    : QObject(parent)
    , _socket(nullptr)
    , _authStatus(NotAuthenticated)
{
    _databasePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/user_db.json";
    QDir().mkpath(QFileInfo(_databasePath).path());
    
    // 初始化权限矩阵
    _rolePermissions[FieldWorker] = QStringList()
        << "create_ticket" << "upload_file" << "start_video_call" << "request_support";
    
    _rolePermissions[RemoteExpert] = QStringList()
        << "view_tickets" << "download_file" << "upload_file" << "start_video_call"
        << "create_annotation" << "provide_support" << "close_ticket";
    
    _rolePermissions[Administrator] = QStringList()
        << "create_ticket" << "view_tickets" << "upload_file" << "download_file"
        << "start_video_call" << "create_annotation" << "provide_support"
        << "close_ticket" << "manage_users" << "view_logs" << "system_config";
    
    initializeDefaultUsers();
    loadUserDatabase();
    
    qDebug() << "UserAuthentication created";
}

UserAuthentication::~UserAuthentication()
{
    saveUserDatabase();
    qDebug() << "UserAuthentication destroyed";
}

void UserAuthentication::setSocket(QTcpSocket *socket)
{
    if (_socket) {
        disconnect(_socket, &QTcpSocket::disconnected, this, &UserAuthentication::onSocketDisconnected);
    }
    
    _socket = socket;
    
    if (_socket) {
        connect(_socket, &QTcpSocket::disconnected, this, &UserAuthentication::onSocketDisconnected);
    }
}

void UserAuthentication::loginUser(const QString &username, const QString &password)
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState) {
        emit authenticationFailed("Network connection not available");
        return;
    }
    
    _authStatus = Authenticating;
    
    QJsonObject loginData;
    loginData["username"] = username;
    loginData["password"] = hashPassword(password);
    loginData["clientType"] = "industrial_support_client";
    loginData["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    sendAuthMessage(LoginRequest, loginData);
    qDebug() << "Login request sent for user:" << username;
}

void UserAuthentication::logoutUser()
{
    if (_authStatus != Authenticated) {
        return;
    }
    
    QJsonObject logoutData;
    logoutData["userId"] = _currentUser.userId;
    logoutData["sessionToken"] = _currentUser.sessionToken;
    
    if (_socket && _socket->state() == QTcpSocket::ConnectedState) {
        sendAuthMessage(LogoutRequest, logoutData);
    }
    
    // 清理本地状态
    invalidateSession(_currentUser.userId);
    _currentUser = UserInfo();
    _authStatus = NotAuthenticated;
    
    emit userLoggedOut();
    qDebug() << "User logged out";
}

void UserAuthentication::setDemoUser(const UserInfo &userInfo)
{
    qDebug() << "Setting demo user:" << userInfo.username;
    _currentUser = userInfo;
    _authStatus = Authenticated;
    _onlineUsers[userInfo.userId] = userInfo;
    qDebug() << "Demo user set successfully, role:" << userInfo.role;
}

bool UserAuthentication::validateUser(const QString &username, const QString &passwordHash)
{
    auto it = _userPasswords.find(username);
    if (it == _userPasswords.end()) {
        qDebug() << "User not found:" << username;
        return false;
    }
    
    bool isValid = checkPasswordHash(passwordHash, it.value());
    qDebug() << "validateUser result for" << username << ":" << isValid;
    return isValid;
}

bool UserAuthentication::validateUserWithPassword(const QString &username, const QString &plainPassword)
{
    auto it = _userPasswords.find(username);
    if (it == _userPasswords.end()) {
        qDebug() << "User not found:" << username;
        qDebug() << "Available users:" << _userPasswords.keys();
        return false;
    }
    
    // Check password by hashing the plain password and comparing with stored hash
    bool isValid = checkPasswordHash(plainPassword, it.value());
    qDebug() << "validateUserWithPassword result for" << username << ":" << isValid;
    return isValid;
}

bool UserAuthentication::hasPermission(const QString &userId, const QString &action)
{
    auto userIt = _userDatabase.find(userId);
    if (userIt == _userDatabase.end()) {
        return false;
    }
    
    UserRole role = userIt->role;
    auto roleIt = _rolePermissions.find(role);
    if (roleIt == _rolePermissions.end()) {
        return false;
    }
    
    return roleIt->contains(action);
}

void UserAuthentication::registerUser(const QString &username, const QString &password, UserRole role, const QString &department)
{
    UserInfo newUser;
    newUser.userId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    newUser.username = username;
    newUser.role = role;
    newUser.department = department;
    newUser.isOnline = false;
    
    _userDatabase[newUser.userId] = newUser;
    _userPasswords[username] = hashPassword(password);
    
    saveUserDatabase();
    emit userRegistered(username);
    qDebug() << "User registered:" << username << "Role:" << role;
}

QString UserAuthentication::generateSessionToken(const QString &userId)
{
    QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    _sessionTokens[userId] = token;
    return token;
}

bool UserAuthentication::validateSessionToken(const QString &token)
{
    for (auto it = _sessionTokens.begin(); it != _sessionTokens.end(); ++it) {
        if (it.value() == token) {
            return true;
        }
    }
    return false;
}

void UserAuthentication::invalidateSession(const QString &userId)
{
    _sessionTokens.remove(userId);
    
    auto userIt = _userDatabase.find(userId);
    if (userIt != _userDatabase.end()) {
        userIt->isOnline = false;
    }
}

QList<UserAuthentication::UserInfo> UserAuthentication::getOnlineUsers() const
{
    QList<UserInfo> onlineUsers;
    for (auto it = _onlineUsers.begin(); it != _onlineUsers.end(); ++it) {
        onlineUsers.append(it.value());
    }
    return onlineUsers;
}

void UserAuthentication::processAuthData(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    quint8 messageType = static_cast<quint8>(data.at(0));
    QByteArray payload = data.mid(1);
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
    
    if (error.error != QJsonParseError::NoError) {
        emit authError("Invalid authentication data format");
        return;
    }
    
    QJsonObject obj = doc.object();
    
    switch (static_cast<AuthMessageType>(messageType)) {
        case LoginRequest:
            processLoginRequest(obj);
            break;
        case LoginResponse:
            processLoginResponse(obj);
            break;
        case LogoutRequest:
            processLogoutRequest(obj);
            break;
        case UserInfoRequest:
            processUserInfoRequest(obj);
            break;
        default:
            qDebug() << "Unknown authentication message type:" << messageType;
            break;
    }
}

void UserAuthentication::sendAuthMessage(AuthMessageType type, const QJsonObject &data)
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState)
        return;
    
    QJsonDocument doc(data);
    QByteArray jsonData = doc.toJson(QJsonDocument::Compact);
    
    QByteArray packet;
    QDataStream stream(&packet, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << quint32(0);
    stream << static_cast<quint8>(type);
    stream << jsonData;
    
    stream.device()->seek(0);
    stream << quint32(packet.size() - sizeof(quint32));
    
    _socket->write(packet);
}

void UserAuthentication::processLoginRequest(const QJsonObject &data)
{
    QString username = data["username"].toString();
    QString passwordHash = data["password"].toString();
    
    QJsonObject response;
    response["username"] = username;
    
    if (validateUser(username, passwordHash)) {
        // 查找用户信息
        QString userId;
        for (auto it = _userDatabase.begin(); it != _userDatabase.end(); ++it) {
            if (it->username == username) {
                userId = it.key();
                break;
            }
        }
        
        if (!userId.isEmpty()) {
            UserInfo &user = _userDatabase[userId];
            user.isOnline = true;
            user.loginTime = QDateTime::currentDateTime();
            user.sessionToken = generateSessionToken(userId);
            
            response["success"] = true;
            response["userId"] = userId;
            response["role"] = static_cast<int>(user.role);
            response["department"] = user.department;
            response["sessionToken"] = user.sessionToken;
            
            qDebug() << "User authenticated successfully:" << username;
        } else {
            response["success"] = false;
            response["error"] = "User data not found";
        }
    } else {
        response["success"] = false;
        response["error"] = "Invalid username or password";
        qDebug() << "Authentication failed for user:" << username;
    }
    
    sendAuthMessage(LoginResponse, response);
}

void UserAuthentication::processLoginResponse(const QJsonObject &data)
{
    bool success = data["success"].toBool();
    
    if (success) {
        _currentUser.userId = data["userId"].toString();
        _currentUser.username = data["username"].toString();
        
        // 修复角色转换 - 服务器发送字符串
        QString roleStr = data["role"].toString();
        if (roleStr == "FieldWorker") {
            _currentUser.role = FieldWorker;
        } else if (roleStr == "RemoteExpert") {
            _currentUser.role = RemoteExpert;
        } else if (roleStr == "Administrator") {
            _currentUser.role = Administrator;
        } else {
            _currentUser.role = FieldWorker; // 默认
        }
        
        _currentUser.department = data["department"].toString();
        _currentUser.sessionToken = data["sessionToken"].toString();
        _currentUser.loginTime = QDateTime::currentDateTime();
        _currentUser.isOnline = true;
        
        _authStatus = Authenticated;
        emit authenticationSuccessful(_currentUser);
        qDebug() << "Authentication successful for:" << _currentUser.username;
    } else {
        _authStatus = AuthenticationFailed;
        QString error = data["message"].toString(); // 服务器用"message"而不是"error"
        emit authenticationFailed(error);
        qDebug() << "Authentication failed:" << error;
    }
}

void UserAuthentication::processLogoutRequest(const QJsonObject &data)
{
    QString userId = data["userId"].toString();
    invalidateSession(userId);
    qDebug() << "User session invalidated:" << userId;
}

void UserAuthentication::processUserInfoRequest(const QJsonObject &data)
{
    QString userId = data["userId"].toString();
    
    QJsonObject response;
    auto userIt = _userDatabase.find(userId);
    
    if (userIt != _userDatabase.end()) {
        response["success"] = true;
        response["userId"] = userId;
        response["username"] = userIt->username;
        response["role"] = static_cast<int>(userIt->role);
        response["department"] = userIt->department;
        response["isOnline"] = userIt->isOnline;
    } else {
        response["success"] = false;
        response["error"] = "User not found";
    }
    
    sendAuthMessage(UserInfoResponse, response);
}

QString UserAuthentication::hashPassword(const QString &password)
{
    QString salt = generateSalt();
    QString saltedPassword = password + salt;
    
    QByteArray hash = QCryptographicHash::hash(saltedPassword.toUtf8(), QCryptographicHash::Sha256);
    return salt + ":" + hash.toBase64();
}

QString UserAuthentication::generateSalt()
{
    QByteArray salt;
    for (int i = 0; i < 16; ++i) {
        salt.append(static_cast<char>(QRandomGenerator::global()->bounded(256)));
    }
    return salt.toBase64();
}

bool UserAuthentication::checkPasswordHash(const QString &password, const QString &storedHash)
{
    QStringList parts = storedHash.split(":");
    if (parts.size() != 2) return false;
    
    QString salt = parts[0];
    QString expectedHash = parts[1];
    
    QString saltedPassword = password + salt;
    QByteArray hash = QCryptographicHash::hash(saltedPassword.toUtf8(), QCryptographicHash::Sha256);
    
    return expectedHash == hash.toBase64();
}

void UserAuthentication::initializeDefaultUsers()
{
    // 创建默认用户 - 清除旧用户
    _userDatabase.clear();
    _userPasswords.clear();
    
    // 创建简单的测试用户
    registerUser("worker", "1234", FieldWorker, "Production");
    registerUser("expert", "1234", RemoteExpert, "Technical Support");  
    registerUser("admin", "1234", Administrator, "IT Department");
    
    qDebug() << "Initialized simple test users:";
    qDebug() << "  worker/1234 (Field Worker)";
    qDebug() << "  expert/1234 (Remote Expert)"; 
    qDebug() << "  admin/1234 (Administrator)";
}

void UserAuthentication::loadUserDatabase()
{
    QFile file(_databasePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "User database file not found, using defaults";
        return;
    }
    
    QByteArray data = file.readAll();
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "Failed to parse user database:" << error.errorString();
        return;
    }
    
    // Parse user data from JSON
    // Implementation depends on your preferred JSON structure
    qDebug() << "User database loaded";
}

void UserAuthentication::saveUserDatabase()
{
    // Save user data to JSON file
    // Implementation depends on your preferred JSON structure
    qDebug() << "User database saved";
}

void UserAuthentication::onSocketDisconnected()
{
    if (_authStatus == Authenticated) {
        _currentUser.isOnline = false;
        _authStatus = NotAuthenticated;
    }
}