#include "ticketsystem.h"
#include <QDebug>
#include <QUuid>
#include <QDataStream>
#include <QJsonParseError>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QRegularExpression>

TicketSystem::TicketSystem(QObject *parent)
    : QObject(parent)
    , _socket(nullptr)
{
    // 设置数据路径
    QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    _databasePath = dataPath + "/tickets.json";
    _attachmentPath = dataPath + "/attachments";
    
    // 创建目录
    QDir().mkpath(QFileInfo(_databasePath).path());
    QDir().mkpath(_attachmentPath);
    
    loadTicketDatabase();
    
    qDebug() << "TicketSystem created";
}

TicketSystem::~TicketSystem()
{
    saveTicketDatabase();
    qDebug() << "TicketSystem destroyed";
}

void TicketSystem::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

QString TicketSystem::createTicket(const QString &title, const QString &description,
                                  TicketCategory category, TicketPriority priority,
                                  const QString &equipmentId, const QString &location)
{
    WorkOrderTicket ticket;
    ticket.ticketId = generateTicketId();
    ticket.title = title;
    ticket.description = description;
    ticket.category = category;
    ticket.priority = priority;
    ticket.equipmentId = equipmentId;
    ticket.location = location;
    ticket.status = Open;
    ticket.createdTime = QDateTime::currentDateTime();
    ticket.updatedTime = ticket.createdTime;
    
    // 从当前用户信息获取创建者（需要集成用户认证模块）
    // ticket.createdBy = currentUserId;
    // ticket.createdByName = currentUserName;
    
    // 提取关键词
    ticket.keywords = extractKeywords(title + " " + description);
    
    // 存储工单
    _tickets[ticket.ticketId] = ticket;
    
    // 更新索引
    updateTicketSearchIndex(ticket);
    _statusIndex[ticket.status].append(ticket.ticketId);
    _categoryIndex[ticket.category].append(ticket.ticketId);
    
    // 发送到服务器
    QJsonObject ticketData = ticketToJson(ticket);
    sendTicketMessage(CreateTicketMsg, ticketData);
    
    emit ticketCreated(ticket);
    emit ticketCreated(ticket.ticketId);  // Also emit just the ID
    
    qDebug() << "Ticket created:" << ticket.ticketId << "Title:" << title;
    return ticket.ticketId;
}

bool TicketSystem::updateTicket(const QString &ticketId, const QJsonObject &updates)
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt == _tickets.end()) {
        return false;
    }
    
    WorkOrderTicket &ticket = ticketIt.value();
    
    // 更新字段
    if (updates.contains("title")) {
        ticket.title = updates["title"].toString();
    }
    if (updates.contains("description")) {
        ticket.description = updates["description"].toString();
    }
    if (updates.contains("status")) {
        TicketStatus newStatus = static_cast<TicketStatus>(updates["status"].toInt());
        
        // 更新状态索引
        _statusIndex[ticket.status].removeAll(ticketId);
        _statusIndex[newStatus].append(ticketId);
        
        ticket.status = newStatus;
        
        if (newStatus == Resolved) {
            ticket.resolvedTime = QDateTime::currentDateTime();
        }
    }
    if (updates.contains("priority")) {
        ticket.priority = static_cast<TicketPriority>(updates["priority"].toInt());
    }
    if (updates.contains("assignedTo")) {
        ticket.assignedTo = updates["assignedTo"].toString();
        ticket.assignedToName = updates["assignedToName"].toString();
    }
    if (updates.contains("resolution")) {
        ticket.resolution = updates["resolution"].toString();
    }
    
    ticket.updatedTime = QDateTime::currentDateTime();
    
    // 重新提取关键词
    ticket.keywords = extractKeywords(ticket.title + " " + ticket.description);
    updateTicketSearchIndex(ticket);
    
    // 发送更新到服务器
    QJsonObject updateData;
    updateData["ticketId"] = ticketId;
    updateData["updates"] = updates;
    updateData["timestamp"] = ticket.updatedTime.toString(Qt::ISODate);
    
    sendTicketMessage(UpdateTicketMsg, updateData);
    
    emit ticketUpdated(ticket);
    
    qDebug() << "Ticket updated:" << ticketId;
    return true;
}

bool TicketSystem::closeTicket(const QString &ticketId, const QString &resolution)
{
    QJsonObject updates;
    updates["status"] = static_cast<int>(Closed);
    updates["resolution"] = resolution;
    
    bool success = updateTicket(ticketId, updates);
    if (success) {
        auto ticketIt = _tickets.find(ticketId);
        if (ticketIt != _tickets.end()) {
            emit ticketClosed(ticketIt.value());
        }
    }
    
    return success;
}

bool TicketSystem::reopenTicket(const QString &ticketId, const QString &reason)
{
    QJsonObject updates;
    updates["status"] = static_cast<int>(Reopened);
    
    // 添加重开原因作为评论
    addComment(ticketId, "Ticket reopened: " + reason, false);
    
    return updateTicket(ticketId, updates);
}

bool TicketSystem::assignTicket(const QString &ticketId, const QString &expertId)
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt == _tickets.end()) {
        return false;
    }
    
    QJsonObject updates;
    updates["assignedTo"] = expertId;
    updates["status"] = static_cast<int>(InProgress);
    
    bool success = updateTicket(ticketId, updates);
    if (success) {
        emit ticketAssigned(ticketId, expertId);
        qDebug() << "Ticket assigned:" << ticketId << "to expert:" << expertId;
    }
    
    return success;
}

bool TicketSystem::reassignTicket(const QString &ticketId, const QString &newExpertId, const QString &reason)
{
    // 添加重新分配原因作为评论
    addComment(ticketId, "Ticket reassigned: " + reason, true);
    
    return assignTicket(ticketId, newExpertId);
}

QString TicketSystem::addComment(const QString &ticketId, const QString &content, bool isInternal)
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt == _tickets.end()) {
        return QString();
    }
    
    TicketComment comment;
    comment.commentId = generateCommentId();
    comment.content = content;
    comment.isInternal = isInternal;
    comment.timestamp = QDateTime::currentDateTime();
    
    // 从当前用户信息获取作者（需要集成用户认证模块）
    // comment.authorId = currentUserId;
    // comment.authorName = currentUserName;
    
    ticketIt->comments.append(comment);
    ticketIt->updatedTime = QDateTime::currentDateTime();
    
    // 发送到服务器
    QJsonObject commentData;
    commentData["action"] = "add";
    commentData["ticketId"] = ticketId;
    commentData["commentId"] = comment.commentId;
    commentData["content"] = content;
    commentData["isInternal"] = isInternal;
    commentData["timestamp"] = comment.timestamp.toString(Qt::ISODate);
    
    sendTicketMessage(CommentMsg, commentData);
    
    emit commentAdded(ticketId, comment);
    
    qDebug() << "Comment added to ticket:" << ticketId << "Internal:" << isInternal;
    return comment.commentId;
}

bool TicketSystem::updateComment(const QString &commentId, const QString &content)
{
    // 查找并更新评论
    for (auto ticketIt = _tickets.begin(); ticketIt != _tickets.end(); ++ticketIt) {
        for (auto &comment : ticketIt->comments) {
            if (comment.commentId == commentId) {
                comment.content = content;
                ticketIt->updatedTime = QDateTime::currentDateTime();
                
                QJsonObject commentData;
                commentData["action"] = "update";
                commentData["commentId"] = commentId;
                commentData["content"] = content;
                
                sendTicketMessage(CommentMsg, commentData);
                return true;
            }
        }
    }
    
    return false;
}

bool TicketSystem::deleteComment(const QString &commentId)
{
    // 查找并删除评论
    for (auto ticketIt = _tickets.begin(); ticketIt != _tickets.end(); ++ticketIt) {
        for (int i = 0; i < ticketIt->comments.size(); ++i) {
            if (ticketIt->comments[i].commentId == commentId) {
                ticketIt->comments.removeAt(i);
                ticketIt->updatedTime = QDateTime::currentDateTime();
                
                QJsonObject commentData;
                commentData["action"] = "delete";
                commentData["commentId"] = commentId;
                
                sendTicketMessage(CommentMsg, commentData);
                return true;
            }
        }
    }
    
    return false;
}

QString TicketSystem::addAttachment(const QString &ticketId, const QString &filePath, const QString &description)
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt == _tickets.end()) {
        return QString();
    }
    
    QFileInfo fileInfo(filePath);
    if (!fileInfo.exists()) {
        emit ticketError("Attachment file does not exist: " + filePath);
        return QString();
    }
    
    TicketAttachment attachment;
    attachment.attachmentId = generateAttachmentId();
    attachment.fileName = fileInfo.fileName();
    attachment.fileType = fileInfo.suffix();
    attachment.fileSize = fileInfo.size();
    attachment.description = description;
    attachment.uploadTime = QDateTime::currentDateTime();
    
    // 复制文件到附件目录
    QString destPath = _attachmentPath + "/" + attachment.attachmentId + "_" + attachment.fileName;
    if (QFile::copy(filePath, destPath)) {
        attachment.filePath = destPath;
        
        ticketIt->attachments.append(attachment);
        ticketIt->updatedTime = QDateTime::currentDateTime();
        
        // 发送到服务器
        QJsonObject attachmentData;
        attachmentData["action"] = "add";
        attachmentData["ticketId"] = ticketId;
        attachmentData["attachmentId"] = attachment.attachmentId;
        attachmentData["fileName"] = attachment.fileName;
        attachmentData["fileSize"] = attachment.fileSize;
        attachmentData["fileType"] = attachment.fileType;
        attachmentData["description"] = attachment.description;
        
        sendTicketMessage(AttachmentMsg, attachmentData);
        
        emit attachmentAdded(ticketId, attachment);
        
        qDebug() << "Attachment added:" << attachment.fileName << "to ticket:" << ticketId;
        return attachment.attachmentId;
    } else {
        emit ticketError("Failed to copy attachment file");
        return QString();
    }
}

bool TicketSystem::removeAttachment(const QString &attachmentId)
{
    for (auto ticketIt = _tickets.begin(); ticketIt != _tickets.end(); ++ticketIt) {
        for (int i = 0; i < ticketIt->attachments.size(); ++i) {
            if (ticketIt->attachments[i].attachmentId == attachmentId) {
                TicketAttachment attachment = ticketIt->attachments[i];
                
                // 删除文件
                QFile::remove(attachment.filePath);
                
                // 从列表中移除
                ticketIt->attachments.removeAt(i);
                ticketIt->updatedTime = QDateTime::currentDateTime();
                
                QJsonObject attachmentData;
                attachmentData["action"] = "remove";
                attachmentData["attachmentId"] = attachmentId;
                
                sendTicketMessage(AttachmentMsg, attachmentData);
                return true;
            }
        }
    }
    
    return false;
}

QList<TicketSystem::TicketAttachment> TicketSystem::getTicketAttachments(const QString &ticketId) const
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt != _tickets.end()) {
        return ticketIt->attachments;
    }
    return QList<TicketAttachment>();
}

TicketSystem::WorkOrderTicket TicketSystem::getTicket(const QString &ticketId) const
{
    auto ticketIt = _tickets.find(ticketId);
    if (ticketIt != _tickets.end()) {
        return ticketIt.value();
    }
    return WorkOrderTicket();
}

QList<TicketSystem::WorkOrderTicket> TicketSystem::getTicketsByUser(const QString &userId) const
{
    QList<WorkOrderTicket> userTickets;
    
    for (auto it = _tickets.begin(); it != _tickets.end(); ++it) {
        if (it->createdBy == userId || it->assignedTo == userId) {
            userTickets.append(it.value());
        }
    }
    
    return userTickets;
}

QList<TicketSystem::WorkOrderTicket> TicketSystem::getTicketsByStatus(TicketStatus status) const
{
    QList<WorkOrderTicket> statusTickets;
    
    auto statusIt = _statusIndex.find(status);
    if (statusIt != _statusIndex.end()) {
        for (const QString &ticketId : statusIt.value()) {
            auto ticketIt = _tickets.find(ticketId);
            if (ticketIt != _tickets.end()) {
                statusTickets.append(ticketIt.value());
            }
        }
    }
    
    return statusTickets;
}

QList<TicketSystem::WorkOrderTicket> TicketSystem::getTicketsByCategory(TicketCategory category) const
{
    QList<WorkOrderTicket> categoryTickets;
    
    auto categoryIt = _categoryIndex.find(category);
    if (categoryIt != _categoryIndex.end()) {
        for (const QString &ticketId : categoryIt.value()) {
            auto ticketIt = _tickets.find(ticketId);
            if (ticketIt != _tickets.end()) {
                categoryTickets.append(ticketIt.value());
            }
        }
    }
    
    return categoryTickets;
}

QList<TicketSystem::WorkOrderTicket> TicketSystem::searchTickets(const QString &query) const
{
    QList<WorkOrderTicket> results;
    QStringList keywords = extractKeywords(query);
    QMap<QString, int> ticketScores; // ticketId -> relevance score
    
    // 基于关键词搜索
    for (const QString &keyword : keywords) {
        auto keywordIt = _keywordIndex.find(keyword.toLower());
        if (keywordIt != _keywordIndex.end()) {
            for (const QString &ticketId : keywordIt.value()) {
                ticketScores[ticketId]++;
            }
        }
    }
    
    // 按相关度排序
    QList<QPair<int, QString>> scoredTickets;
    for (auto it = ticketScores.begin(); it != ticketScores.end(); ++it) {
        scoredTickets.append(qMakePair(it.value(), it.key()));
    }
    
    std::sort(scoredTickets.begin(), scoredTickets.end(), 
              [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
                  return a.first > b.first;
              });
    
    // 返回结果
    for (const auto &pair : scoredTickets) {
        auto ticketIt = _tickets.find(pair.second);
        if (ticketIt != _tickets.end()) {
            results.append(ticketIt.value());
        }
    }
    
    return results;
}

QJsonObject TicketSystem::getTicketStatistics() const
{
    QJsonObject stats;
    
    // 按状态统计
    QJsonObject statusStats;
    for (auto it = _statusIndex.begin(); it != _statusIndex.end(); ++it) {
        statusStats[QString::number(static_cast<int>(it.key()))] = it->size();
    }
    stats["byStatus"] = statusStats;
    
    // 按类别统计
    QJsonObject categoryStats;
    for (auto it = _categoryIndex.begin(); it != _categoryIndex.end(); ++it) {
        categoryStats[QString::number(static_cast<int>(it.key()))] = it->size();
    }
    stats["byCategory"] = categoryStats;
    
    // 总体统计
    stats["totalTickets"] = _tickets.size();
    stats["openTickets"] = _statusIndex[Open].size();
    stats["inProgressTickets"] = _statusIndex[InProgress].size();
    stats["resolvedTickets"] = _statusIndex[Resolved].size();
    stats["closedTickets"] = _statusIndex[Closed].size();
    
    return stats;
}

void TicketSystem::processTicketData(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    quint8 messageType = static_cast<quint8>(data.at(0));
    QByteArray payload = data.mid(1);
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
    
    if (error.error != QJsonParseError::NoError) {
        emit ticketError("Invalid ticket data format");
        return;
    }
    
    QJsonObject obj = doc.object();
    
    switch (static_cast<TicketMessageType>(messageType)) {
        case CreateTicketMsg:
            processCreateTicket(obj);
            break;
        case UpdateTicketMsg:
            processUpdateTicket(obj);
            break;
        case CommentMsg:
            processComment(obj);
            break;
        case AttachmentMsg:
            processAttachment(obj);
            break;
        case TicketQueryMsg:
            processTicketQuery(obj);
            break;
        default:
            qDebug() << "Unknown ticket message type:" << messageType;
            break;
    }
}

void TicketSystem::sendTicketMessage(TicketMessageType type, const QJsonObject &data)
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

QString TicketSystem::generateTicketId()
{
    return "TK_" + QDateTime::currentDateTime().toString("yyyyMMdd") + "_" + 
           QUuid::createUuid().toString(QUuid::WithoutBraces).mid(0, 8).toUpper();
}

QString TicketSystem::generateCommentId()
{
    return "CM_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString TicketSystem::generateAttachmentId()
{
    return "AT_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QStringList TicketSystem::extractKeywords(const QString &text) const
{
    QStringList keywords;
    
    // 简单的关键词提取：分词并过滤停用词
    QRegularExpression re("\\b\\w{3,}\\b"); // 至少3个字符的单词
    QRegularExpressionMatchIterator it = re.globalMatch(text.toLower());
    
    QStringList stopWords = {"the", "and", "for", "are", "but", "not", "you", "all", "can", "had", "her", "was", "one", "our", "out", "day", "get", "has", "him", "his", "how", "man", "new", "now", "old", "see", "two", "way", "who", "boy", "did", "its", "let", "put", "say", "she", "too", "use"};
    
    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();
        QString word = match.captured(0);
        
        if (!stopWords.contains(word) && !keywords.contains(word)) {
            keywords.append(word);
        }
    }
    
    return keywords;
}

void TicketSystem::updateTicketSearchIndex(const WorkOrderTicket &ticket)
{
    // 清理旧索引
    for (auto it = _keywordIndex.begin(); it != _keywordIndex.end(); ++it) {
        it->removeAll(ticket.ticketId);
    }
    
    // 添加新索引
    for (const QString &keyword : ticket.keywords) {
        _keywordIndex[keyword.toLower()].append(ticket.ticketId);
    }
}

QJsonObject TicketSystem::ticketToJson(const WorkOrderTicket &ticket) const
{
    QJsonObject json;
    
    json["ticketId"] = ticket.ticketId;
    json["title"] = ticket.title;
    json["description"] = ticket.description;
    json["status"] = static_cast<int>(ticket.status);
    json["priority"] = static_cast<int>(ticket.priority);
    json["category"] = static_cast<int>(ticket.category);
    json["createdTime"] = ticket.createdTime.toString(Qt::ISODate);
    json["updatedTime"] = ticket.updatedTime.toString(Qt::ISODate);
    json["resolution"] = ticket.resolution;
    
    return json;
}

void TicketSystem::processCreateTicket(const QJsonObject &data)
{
    WorkOrderTicket ticket = ticketFromJson(data);
    _tickets[ticket.ticketId] = ticket;
    updateTicketSearchIndex(ticket);
    
    emit ticketCreated(ticket);
    emit ticketCreated(ticket.ticketId);  // Also emit just the ID
}

void TicketSystem::processUpdateTicket(const QJsonObject &data)
{
    QString ticketId = data["ticketId"].toString();
    auto ticketIt = _tickets.find(ticketId);
    
    if (ticketIt != _tickets.end()) {
        // 应用更新
        QJsonObject updates = data["updates"].toObject();
        updateTicket(ticketId, updates);
    }
}

void TicketSystem::processComment(const QJsonObject &data)
{
    QString action = data["action"].toString();
    
    if (action == "add") {
        // 处理添加评论
    } else if (action == "update") {
        // 处理更新评论  
    } else if (action == "delete") {
        // 处理删除评论
    }
}

void TicketSystem::processAttachment(const QJsonObject &data)
{
    QString action = data["action"].toString();
    
    if (action == "add") {
        // 处理添加附件
    } else if (action == "remove") {
        // 处理删除附件
    }
}

void TicketSystem::processTicketQuery(const QJsonObject &data)
{
    // 处理工单查询请求
}

TicketSystem::WorkOrderTicket TicketSystem::ticketFromJson(const QJsonObject &json) const
{
    WorkOrderTicket ticket;
    
    ticket.ticketId = json["ticketId"].toString();
    ticket.title = json["title"].toString();
    ticket.description = json["description"].toString();
    ticket.status = static_cast<TicketStatus>(json["status"].toInt());
    ticket.priority = static_cast<TicketPriority>(json["priority"].toInt());
    ticket.category = static_cast<TicketCategory>(json["category"].toInt());
    ticket.createdTime = QDateTime::fromString(json["createdTime"].toString(), Qt::ISODate);
    ticket.updatedTime = QDateTime::fromString(json["updatedTime"].toString(), Qt::ISODate);
    ticket.resolution = json["resolution"].toString();
    
    return ticket;
}

void TicketSystem::saveTicketDatabase()
{
    // 保存工单数据到JSON文件
    QJsonObject rootObj;
    QJsonArray ticketsArray;
    
    for (auto it = _tickets.begin(); it != _tickets.end(); ++it) {
        ticketsArray.append(ticketToJson(it.value()));
    }
    
    rootObj["tickets"] = ticketsArray;
    rootObj["version"] = "1.0";
    rootObj["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    QJsonDocument doc(rootObj);
    
    QFile file(_databasePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson());
        qDebug() << "Ticket database saved";
    } else {
        qDebug() << "Failed to save ticket database";
    }
}

void TicketSystem::loadTicketDatabase()
{
    QFile file(_databasePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Ticket database file not found";
        return;
    }
    
    QByteArray data = file.readAll();
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "Failed to parse ticket database:" << error.errorString();
        return;
    }
    
    QJsonObject rootObj = doc.object();
    QJsonArray ticketsArray = rootObj["tickets"].toArray();
    
    for (const QJsonValue &value : ticketsArray) {
        WorkOrderTicket ticket = ticketFromJson(value.toObject());
        _tickets[ticket.ticketId] = ticket;
        updateTicketSearchIndex(ticket);
        
        // 更新索引
        _statusIndex[ticket.status].append(ticket.ticketId);
        _categoryIndex[ticket.category].append(ticket.ticketId);
    }
    
    qDebug() << "Loaded" << _tickets.size() << "tickets from database";
}