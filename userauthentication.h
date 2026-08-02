#ifndef USERAUTHENTICATION_H
#define USERAUTHENTICATION_H

#include <QObject>
#include <QTcpSocket>
#include <QString>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QMap>

class UserAuthentication : public QObject
{
    Q_OBJECT

public:
    enum UserRole {
        FieldWorker = 1,    // 现场人员
        RemoteExpert = 2,   // 远程专家
        Administrator = 3   // 管理员
    };

    enum AuthStatus {
        NotAuthenticated,
        Authenticating,
        Authenticated,
        AuthenticationFailed
    };

    struct UserInfo {
        QString userId;
        QString username;
        UserRole role;
        QString department;
        QDateTime loginTime;
        QString sessionToken;
        bool isOnline;
    };

    explicit UserAuthentication(QObject *parent = nullptr);
    ~UserAuthentication();

    void setSocket(QTcpSocket *socket);
    
    // 客户端认证方法
    void loginUser(const QString &username, const QString &password);
    void logoutUser();
    
    // Demo模式方法
    void setDemoUser(const UserInfo &userInfo);
    
    // 服务端验证方法
    bool validateUser(const QString &username, const QString &passwordHash);
    bool validateUserWithPassword(const QString &username, const QString &plainPassword);
    bool hasPermission(const QString &userId, const QString &action);
    void registerUser(const QString &username, const QString &password, UserRole role, const QString &department = "");
    
    // 状态查询
    AuthStatus getAuthStatus() const { return _authStatus; }
    UserInfo getCurrentUser() const { return _currentUser; }
    QList<UserInfo> getOnlineUsers() const;
    
    // 会话管理
    QString generateSessionToken(const QString &userId);
    bool validateSessionToken(const QString &token);
    void invalidateSession(const QString &userId);

    // 数据处理
    void processAuthData(const QByteArray &data);
    
    // 密码处理方法 - Public method
    QString hashPassword(const QString &password);

signals:
    void authenticationSuccessful(const UserInfo &userInfo);
    void authenticationFailed(const QString &reason);
    void userLoggedOut();
    void userRegistered(const QString &username);
    void authError(const QString &error);

private slots:
    void onSocketDisconnected();

private:
    enum AuthMessageType {
        LoginRequest = 8,
        LoginResponse = 9,
        LogoutRequest = 10,
        UserInfoRequest = 11,
        UserInfoResponse = 12,
        PermissionCheck = 13,
        SessionValidation = 14
    };

    void sendAuthMessage(AuthMessageType type, const QJsonObject &data);
    void processLoginRequest(const QJsonObject &data);
    void processLoginResponse(const QJsonObject &data);
    void processLogoutRequest(const QJsonObject &data);
    void processUserInfoRequest(const QJsonObject &data);
    
    QString generateSalt();
    bool checkPasswordHash(const QString &password, const QString &storedHash);
    
    void initializeDefaultUsers();
    void loadUserDatabase();
    void saveUserDatabase();
    
    QTcpSocket *_socket;
    AuthStatus _authStatus;
    UserInfo _currentUser;
    
    // 用户数据库 (实际项目中应使用真实数据库)
    QMap<QString, UserInfo> _userDatabase;
    QMap<QString, UserInfo> _onlineUsers;  // userId -> UserInfo for online users
    QMap<QString, QString> _userPasswords; // username -> passwordHash
    QMap<QString, QString> _sessionTokens; // userId -> sessionToken
    
    QString _databasePath;
    
    // 权限矩阵
    QMap<UserRole, QStringList> _rolePermissions;
};

#endif // USERAUTHENTICATION_H