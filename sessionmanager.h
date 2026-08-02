#ifndef SESSIONMANAGER_H
#define SESSIONMANAGER_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QMap>
#include <QQueue>
#include "userauthentication.h"

class SessionManager : public QObject
{
    Q_OBJECT

public:
    enum SessionStatus {
        Idle,           // 空闲
        Requesting,     // 请求支持中
        Connecting,     // 连接中
        Active,         // 会话活跃
        Paused,         // 暂停
        Closing,        // 关闭中
        Closed          // 已关闭
    };

    enum SupportType {
        GeneralSupport,     // 一般支持
        TechnicalIssue,     // 技术问题  
        EmergencySupport,   // 紧急支持
        MaintenanceGuide,   // 维护指导
        TroubleShooting     // 故障排除
    };

    struct SupportRequest {
        QString requestId;
        QString fieldWorkerId;
        QString fieldWorkerName;
        QString title;
        QString description;
        SupportType supportType;
        QString urgencyLevel;
        QDateTime requestTime;
        QString departmentId;
        QJsonObject additionalData;
    };

    struct SupportSession {
        QString sessionId;
        SupportRequest request;
        QString expertId;
        QString expertName;
        SessionStatus status;
        QDateTime startTime;
        QDateTime endTime;
        qint64 duration;
        QStringList participantIds;
        QString notes;
        QJsonObject metadata;
    };

    explicit SessionManager(QObject *parent = nullptr);
    ~SessionManager();

    void setSocket(QTcpSocket *socket);
    void setUserAuthentication(UserAuthentication *auth);

    // 现场人员接口
    QString requestSupport(const QString &title, const QString &description, 
                          SupportType type, const QString &urgencyLevel = "Normal");
    void cancelSupportRequest(const QString &requestId);
    
    // 专家接口
    QList<SupportRequest> getAvailableRequests() const;
    bool acceptSupportRequest(const QString &requestId, const QString &expertId);
    void rejectSupportRequest(const QString &requestId, const QString &reason);
    
    // 会话控制
    void startSession(const QString &sessionId);
    void pauseSession(const QString &sessionId);
    void resumeSession(const QString &sessionId);
    void endSession(const QString &sessionId, const QString &notes = "");
    
    // 查询接口
    SupportSession getSession(const QString &sessionId) const;
    QList<SupportSession> getUserSessions(const QString &userId) const;
    QList<SupportSession> getActiveSessions() const;
    
    // 专家分配
    void setExpertAvailability(const QString &expertId, bool available);
    QStringList getAvailableExperts() const;
    QString getRecommendedExpert(SupportType type, const QString &department = "") const;
    
    // 数据处理
    void processSessionData(const QByteArray &data);

signals:
    void supportRequestCreated(const SupportRequest &request);
    void supportRequestAccepted(const QString &requestId, const QString &expertId);
    void supportRequestRejected(const QString &requestId, const QString &reason);
    void sessionStarted(const SupportSession &session);
    void sessionEnded(const SupportSession &session);
    void sessionStatusChanged(const QString &sessionId, SessionStatus status);
    void expertAssigned(const QString &requestId, const QString &expertId);
    void sessionError(const QString &error);

private slots:
    void onRequestTimeout();
    void onSessionHeartbeat();

private:
    enum SessionMessageType {
        SupportRequestMsg = 15,
        SupportResponseMsg = 16,
        SessionControlMsg = 17,
        SessionStatusMsg = 18,
        ExpertAssignmentMsg = 19,
        SessionHeartbeatMsg = 20
    };

    void sendSessionMessage(SessionMessageType type, const QJsonObject &data);
    void processSupportRequest(const QJsonObject &data);
    void processSupportResponse(const QJsonObject &data);
    void processSessionControl(const QJsonObject &data);
    void processSessionStatus(const QJsonObject &data);
    void processExpertAssignment(const QJsonObject &data);

    QString generateRequestId();
    QString generateSessionId();
    void autoAssignExpert(const SupportRequest &request);
    void cleanupExpiredRequests();
    void updateSessionMetadata(const QString &sessionId, const QString &key, const QJsonValue &value);
    
    QTcpSocket *_socket;
    UserAuthentication *_userAuth;
    
    // 数据存储
    QMap<QString, SupportRequest> _pendingRequests;
    QMap<QString, SupportSession> _activeSessions;
    QMap<QString, SupportSession> _sessionHistory;
    
    // 专家管理
    QMap<QString, bool> _expertAvailability;
    QMap<QString, QStringList> _expertSpecialities; // expertId -> list of specialties
    QMap<QString, int> _expertWorkload; // expertId -> current session count
    
    // 定时器
    QTimer *_cleanupTimer;
    QTimer *_heartbeatTimer;
    
    // 配置
    int _requestTimeoutMinutes;
    int _maxSessionDurationHours;
    int _heartbeatIntervalSeconds;
};

#endif // SESSIONMANAGER_H