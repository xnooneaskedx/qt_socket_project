#include "sessionmanager.h"
#include <QDebug>
#include <QUuid>
#include <QDataStream>
#include <QJsonParseError>

SessionManager::SessionManager(QObject *parent)
    : QObject(parent)
    , _socket(nullptr)
    , _userAuth(nullptr)
    , _cleanupTimer(new QTimer(this))
    , _heartbeatTimer(new QTimer(this))
    , _requestTimeoutMinutes(30)
    , _maxSessionDurationHours(8)
    , _heartbeatIntervalSeconds(60)
{
    // 设置定时器
    _cleanupTimer->setInterval(5 * 60 * 1000); // 5分钟清理一次
    _cleanupTimer->setSingleShot(false);
    connect(_cleanupTimer, &QTimer::timeout, this, &SessionManager::onRequestTimeout);
    _cleanupTimer->start();
    
    _heartbeatTimer->setInterval(_heartbeatIntervalSeconds * 1000);
    _heartbeatTimer->setSingleShot(false);
    connect(_heartbeatTimer, &QTimer::timeout, this, &SessionManager::onSessionHeartbeat);
    _heartbeatTimer->start();
    
    // 初始化专家特长数据
    _expertSpecialities["expert_001"] = QStringList() << "mechanical" << "electrical" << "plc_programming";
    _expertSpecialities["expert_002"] = QStringList() << "hydraulic" << "pneumatic" << "safety_systems";
    _expertSpecialities["expert_003"] = QStringList() << "automation" << "scada" << "network_systems";
    
    qDebug() << "SessionManager created";
}

SessionManager::~SessionManager()
{
    // 结束所有活跃会话
    for (auto it = _activeSessions.begin(); it != _activeSessions.end(); ++it) {
        endSession(it.key(), "System shutdown");
    }
    
    qDebug() << "SessionManager destroyed";
}

void SessionManager::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

void SessionManager::setUserAuthentication(UserAuthentication *auth)
{
    _userAuth = auth;
}

QString SessionManager::requestSupport(const QString &title, const QString &description, 
                                     SupportType type, const QString &urgencyLevel)
{
    if (!_userAuth || _userAuth->getAuthStatus() != UserAuthentication::Authenticated) {
        emit sessionError("User not authenticated");
        return QString();
    }
    
    UserAuthentication::UserInfo currentUser = _userAuth->getCurrentUser();
    
    // Allow any role to create support requests in demo mode
    // In production, you might want to restrict this to FieldWorker only
    qDebug() << "Creating support request for user:" << currentUser.username << "role:" << currentUser.role;
    
    SupportRequest request;
    request.requestId = generateRequestId();
    request.fieldWorkerId = currentUser.userId;
    request.fieldWorkerName = currentUser.username;
    request.title = title;
    request.description = description;
    request.supportType = type;
    request.urgencyLevel = urgencyLevel;
    request.requestTime = QDateTime::currentDateTime();
    request.departmentId = currentUser.department;
    
    _pendingRequests[request.requestId] = request;
    
    // 发送支持请求到服务器
    QJsonObject requestData;
    requestData["requestId"] = request.requestId;
    requestData["fieldWorkerId"] = request.fieldWorkerId;
    requestData["fieldWorkerName"] = request.fieldWorkerName;
    requestData["title"] = request.title;
    requestData["description"] = request.description;
    requestData["supportType"] = static_cast<int>(request.supportType);
    requestData["urgencyLevel"] = request.urgencyLevel;
    requestData["requestTime"] = request.requestTime.toString(Qt::ISODate);
    requestData["departmentId"] = request.departmentId;
    
    sendSessionMessage(SupportRequestMsg, requestData);
    emit supportRequestCreated(request);
    
    // 尝试自动分配专家
    autoAssignExpert(request);
    
    qDebug() << "Support request created:" << request.requestId << "Title:" << title;
    return request.requestId;
}

void SessionManager::cancelSupportRequest(const QString &requestId)
{
    auto it = _pendingRequests.find(requestId);
    if (it != _pendingRequests.end()) {
        QJsonObject cancelData;
        cancelData["action"] = "cancel_request";
        cancelData["requestId"] = requestId;
        
        sendSessionMessage(SessionControlMsg, cancelData);
        _pendingRequests.erase(it);
        
        qDebug() << "Support request cancelled:" << requestId;
    }
}

QList<SessionManager::SupportRequest> SessionManager::getAvailableRequests() const
{
    return _pendingRequests.values();
}

bool SessionManager::acceptSupportRequest(const QString &requestId, const QString &expertId)
{
    auto reqIt = _pendingRequests.find(requestId);
    if (reqIt == _pendingRequests.end()) {
        return false;
    }
    
    if (!_userAuth || _userAuth->getCurrentUser().userId != expertId) {
        emit sessionError("Expert authentication mismatch");
        return false;
    }
    
    UserAuthentication::UserInfo currentUser = _userAuth->getCurrentUser();
    if (currentUser.role != UserAuthentication::RemoteExpert) {
        emit sessionError("Only experts can accept support requests");
        return false;
    }
    
    // 创建新会话
    SupportSession session;
    session.sessionId = generateSessionId();
    session.request = reqIt.value();
    session.expertId = expertId;
    session.expertName = currentUser.username;
    session.status = Connecting;
    session.startTime = QDateTime::currentDateTime();
    session.participantIds << session.request.fieldWorkerId << expertId;
    
    _activeSessions[session.sessionId] = session;
    _pendingRequests.erase(reqIt);
    
    // 通知相关方
    QJsonObject responseData;
    responseData["action"] = "accept";
    responseData["requestId"] = requestId;
    responseData["sessionId"] = session.sessionId;
    responseData["expertId"] = expertId;
    responseData["expertName"] = session.expertName;
    
    sendSessionMessage(SupportResponseMsg, responseData);
    emit supportRequestAccepted(requestId, expertId);
    emit sessionStarted(session);
    
    qDebug() << "Support request accepted:" << requestId << "by expert:" << expertId;
    return true;
}

void SessionManager::rejectSupportRequest(const QString &requestId, const QString &reason)
{
    auto reqIt = _pendingRequests.find(requestId);
    if (reqIt == _pendingRequests.end()) {
        return;
    }
    
    QJsonObject responseData;
    responseData["action"] = "reject";
    responseData["requestId"] = requestId;
    responseData["reason"] = reason;
    
    sendSessionMessage(SupportResponseMsg, responseData);
    emit supportRequestRejected(requestId, reason);
    
    qDebug() << "Support request rejected:" << requestId << "Reason:" << reason;
}

void SessionManager::startSession(const QString &sessionId)
{
    auto sessionIt = _activeSessions.find(sessionId);
    if (sessionIt == _activeSessions.end()) {
        return;
    }
    
    sessionIt->status = Active;
    sessionIt->startTime = QDateTime::currentDateTime();
    
    QJsonObject statusData;
    statusData["sessionId"] = sessionId;
    statusData["status"] = "active";
    statusData["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    sendSessionMessage(SessionStatusMsg, statusData);
    emit sessionStatusChanged(sessionId, Active);
    
    qDebug() << "Session started:" << sessionId;
}

void SessionManager::pauseSession(const QString &sessionId)
{
    auto sessionIt = _activeSessions.find(sessionId);
    if (sessionIt == _activeSessions.end()) {
        return;
    }
    
    sessionIt->status = Paused;
    
    QJsonObject statusData;
    statusData["sessionId"] = sessionId;
    statusData["status"] = "paused";
    statusData["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    sendSessionMessage(SessionStatusMsg, statusData);
    emit sessionStatusChanged(sessionId, Paused);
    
    qDebug() << "Session paused:" << sessionId;
}

void SessionManager::resumeSession(const QString &sessionId)
{
    auto sessionIt = _activeSessions.find(sessionId);
    if (sessionIt == _activeSessions.end()) {
        return;
    }
    
    sessionIt->status = Active;
    
    QJsonObject statusData;
    statusData["sessionId"] = sessionId;
    statusData["status"] = "active";
    statusData["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    sendSessionMessage(SessionStatusMsg, statusData);
    emit sessionStatusChanged(sessionId, Active);
    
    qDebug() << "Session resumed:" << sessionId;
}

void SessionManager::endSession(const QString &sessionId, const QString &notes)
{
    auto sessionIt = _activeSessions.find(sessionId);
    if (sessionIt == _activeSessions.end()) {
        return;
    }
    
    sessionIt->status = Closed;
    sessionIt->endTime = QDateTime::currentDateTime();
    sessionIt->duration = sessionIt->startTime.secsTo(sessionIt->endTime);
    sessionIt->notes = notes;
    
    // 移动到历史记录
    _sessionHistory[sessionId] = sessionIt.value();
    
    QJsonObject statusData;
    statusData["sessionId"] = sessionId;
    statusData["status"] = "closed";
    statusData["endTime"] = sessionIt->endTime.toString(Qt::ISODate);
    statusData["duration"] = sessionIt->duration;
    statusData["notes"] = notes;
    
    sendSessionMessage(SessionStatusMsg, statusData);
    emit sessionEnded(sessionIt.value());
    
    _activeSessions.erase(sessionIt);
    
    qDebug() << "Session ended:" << sessionId << "Duration:" << (sessionIt->duration / 60) << "minutes";
}

SessionManager::SupportSession SessionManager::getSession(const QString &sessionId) const
{
    auto activeIt = _activeSessions.find(sessionId);
    if (activeIt != _activeSessions.end()) {
        return activeIt.value();
    }
    
    auto historyIt = _sessionHistory.find(sessionId);
    if (historyIt != _sessionHistory.end()) {
        return historyIt.value();
    }
    
    return SupportSession(); // 返回空会话
}

QList<SessionManager::SupportSession> SessionManager::getUserSessions(const QString &userId) const
{
    QList<SupportSession> userSessions;
    
    // 检查活跃会话
    for (auto it = _activeSessions.begin(); it != _activeSessions.end(); ++it) {
        if (it->participantIds.contains(userId)) {
            userSessions.append(it.value());
        }
    }
    
    // 检查历史会话
    for (auto it = _sessionHistory.begin(); it != _sessionHistory.end(); ++it) {
        if (it->participantIds.contains(userId)) {
            userSessions.append(it.value());
        }
    }
    
    return userSessions;
}

QList<SessionManager::SupportSession> SessionManager::getActiveSessions() const
{
    return _activeSessions.values();
}

void SessionManager::setExpertAvailability(const QString &expertId, bool available)
{
    _expertAvailability[expertId] = available;
    qDebug() << "Expert availability updated:" << expertId << "Available:" << available;
}

QStringList SessionManager::getAvailableExperts() const
{
    QStringList availableExperts;
    for (auto it = _expertAvailability.begin(); it != _expertAvailability.end(); ++it) {
        if (it.value()) {
            availableExperts.append(it.key());
        }
    }
    return availableExperts;
}

QString SessionManager::getRecommendedExpert(SupportType type, const QString &department) const
{
    QStringList availableExperts = getAvailableExperts();
    if (availableExperts.isEmpty()) {
        return QString();
    }
    
    // 简单的专家推荐算法：基于工作负载和特长匹配
    QString bestExpert;
    int lowestWorkload = INT_MAX;
    
    for (const QString &expertId : availableExperts) {
        int workload = _expertWorkload.value(expertId, 0);
        
        // 检查特长匹配（这里简化处理）
        bool hasSpecialty = true; // 在实际系统中应该检查专家特长
        
        if (hasSpecialty && workload < lowestWorkload) {
            bestExpert = expertId;
            lowestWorkload = workload;
        }
    }
    
    return bestExpert;
}

void SessionManager::processSessionData(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    quint8 messageType = static_cast<quint8>(data.at(0));
    QByteArray payload = data.mid(1);
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
    
    if (error.error != QJsonParseError::NoError) {
        emit sessionError("Invalid session data format");
        return;
    }
    
    QJsonObject obj = doc.object();
    
    switch (static_cast<SessionMessageType>(messageType)) {
        case SupportRequestMsg:
            processSupportRequest(obj);
            break;
        case SupportResponseMsg:
            processSupportResponse(obj);
            break;
        case SessionControlMsg:
            processSessionControl(obj);
            break;
        case SessionStatusMsg:
            processSessionStatus(obj);
            break;
        case ExpertAssignmentMsg:
            processExpertAssignment(obj);
            break;
        default:
            qDebug() << "Unknown session message type:" << messageType;
            break;
    }
}

void SessionManager::sendSessionMessage(SessionMessageType type, const QJsonObject &data)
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

void SessionManager::processSupportRequest(const QJsonObject &data)
{
    SupportRequest request;
    request.requestId = data["requestId"].toString();
    request.fieldWorkerId = data["fieldWorkerId"].toString();
    request.fieldWorkerName = data["fieldWorkerName"].toString();
    request.title = data["title"].toString();
    request.description = data["description"].toString();
    request.supportType = static_cast<SupportType>(data["supportType"].toInt());
    request.urgencyLevel = data["urgencyLevel"].toString();
    request.requestTime = QDateTime::fromString(data["requestTime"].toString(), Qt::ISODate);
    request.departmentId = data["departmentId"].toString();
    
    _pendingRequests[request.requestId] = request;
    emit supportRequestCreated(request);
    
    qDebug() << "Support request received:" << request.requestId;
}

void SessionManager::processSupportResponse(const QJsonObject &data)
{
    QString action = data["action"].toString();
    QString requestId = data["requestId"].toString();
    
    if (action == "accept") {
        QString sessionId = data["sessionId"].toString();
        QString expertId = data["expertId"].toString();
        emit supportRequestAccepted(requestId, expertId);
    } else if (action == "reject") {
        QString reason = data["reason"].toString();
        emit supportRequestRejected(requestId, reason);
    }
}

void SessionManager::processSessionControl(const QJsonObject &data)
{
    QString action = data["action"].toString();
    
    if (action == "cancel_request") {
        QString requestId = data["requestId"].toString();
        _pendingRequests.remove(requestId);
    }
}

void SessionManager::processSessionStatus(const QJsonObject &data)
{
    QString sessionId = data["sessionId"].toString();
    QString status = data["status"].toString();
    
    auto sessionIt = _activeSessions.find(sessionId);
    if (sessionIt != _activeSessions.end()) {
        if (status == "active") {
            sessionIt->status = Active;
        } else if (status == "paused") {
            sessionIt->status = Paused;
        } else if (status == "closed") {
            sessionIt->status = Closed;
        }
        
        emit sessionStatusChanged(sessionId, sessionIt->status);
    }
}

void SessionManager::processExpertAssignment(const QJsonObject &data)
{
    QString requestId = data["requestId"].toString();
    QString expertId = data["expertId"].toString();
    
    emit expertAssigned(requestId, expertId);
}

QString SessionManager::generateRequestId()
{
    return "REQ_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString SessionManager::generateSessionId()
{
    return "SES_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void SessionManager::autoAssignExpert(const SupportRequest &request)
{
    QString recommendedExpert = getRecommendedExpert(request.supportType, request.departmentId);
    
    if (!recommendedExpert.isEmpty()) {
        QJsonObject assignmentData;
        assignmentData["requestId"] = request.requestId;
        assignmentData["expertId"] = recommendedExpert;
        assignmentData["autoAssigned"] = true;
        
        sendSessionMessage(ExpertAssignmentMsg, assignmentData);
        emit expertAssigned(request.requestId, recommendedExpert);
        
        qDebug() << "Auto-assigned expert:" << recommendedExpert << "to request:" << request.requestId;
    } else {
        qDebug() << "No available expert found for request:" << request.requestId;
    }
}

void SessionManager::onRequestTimeout()
{
    cleanupExpiredRequests();
}

void SessionManager::onSessionHeartbeat()
{
    // 发送心跳消息保持会话活跃
    for (auto it = _activeSessions.begin(); it != _activeSessions.end(); ++it) {
        if (it->status == Active) {
            QJsonObject heartbeatData;
            heartbeatData["sessionId"] = it.key();
            heartbeatData["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
            
            sendSessionMessage(SessionHeartbeatMsg, heartbeatData);
        }
    }
}

void SessionManager::cleanupExpiredRequests()
{
    QDateTime now = QDateTime::currentDateTime();
    QStringList expiredRequests;
    
    for (auto it = _pendingRequests.begin(); it != _pendingRequests.end(); ++it) {
        if (it->requestTime.secsTo(now) > (_requestTimeoutMinutes * 60)) {
            expiredRequests.append(it.key());
        }
    }
    
    for (const QString &requestId : expiredRequests) {
        _pendingRequests.remove(requestId);
        qDebug() << "Expired support request removed:" << requestId;
    }
}