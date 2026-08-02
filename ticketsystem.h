#ifndef TICKETSYSTEM_H
#define TICKETSYSTEM_H

#include <QObject>
#include <QTcpSocket>
#include <QString>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QMap>
#include <QStringList>
#include <QFileInfo>

class TicketSystem : public QObject
{
    Q_OBJECT

public:
    enum TicketStatus {
        Open,           // 开放
        InProgress,     // 处理中
        Resolved,       // 已解决
        Closed,         // 已关闭
        Reopened        // 重新打开
    };

    enum TicketPriority {
        Low = 1,
        Normal = 2,
        High = 3,
        Critical = 4,
        Emergency = 5
    };

    enum TicketCategory {
        Equipment_Failure,      // 设备故障
        Process_Issue,          // 工艺问题
        Safety_Concern,         // 安全问题
        Maintenance_Request,    // 维护请求
        Technical_Question,     // 技术咨询
        Documentation_Request,  // 文档请求
        Training_Request,       // 培训请求
        Other                   // 其他
    };

    struct TicketAttachment {
        QString attachmentId;
        QString fileName;
        QString filePath;
        QString fileType;
        qint64 fileSize;
        QDateTime uploadTime;
        QString uploadedBy;
        QString description;
    };

    struct TicketComment {
        QString commentId;
        QString authorId;
        QString authorName;
        QString content;
        QDateTime timestamp;
        bool isInternal; // 内部评论还是客户可见
        QList<TicketAttachment> attachments;
    };

    struct WorkOrderTicket {
        QString ticketId;
        QString title;
        QString description;
        QString createdBy;
        QString createdByName;
        QString assignedTo;
        QString assignedToName;
        QDateTime createdTime;
        QDateTime updatedTime;
        QDateTime resolvedTime;
        TicketStatus status;
        TicketPriority priority;
        TicketCategory category;
        QString departmentId;
        QString equipmentId;
        QString location;
        
        // 会话关联
        QString sessionId;
        qint64 sessionDuration;
        
        // 解决方案
        QString resolution;
        QStringList keywords;
        QString knowledgeBaseId;
        
        // 附件和评论
        QList<TicketAttachment> attachments;
        QList<TicketComment> comments;
        
        // 元数据
        QJsonObject customFields;
        QJsonObject metadata;
    };

    explicit TicketSystem(QObject *parent = nullptr);
    ~TicketSystem();

    void setSocket(QTcpSocket *socket);

    // 工单管理
    QString createTicket(const QString &title, const QString &description,
                        TicketCategory category, TicketPriority priority = Normal,
                        const QString &equipmentId = "", const QString &location = "");
    
    bool updateTicket(const QString &ticketId, const QJsonObject &updates);
    bool closeTicket(const QString &ticketId, const QString &resolution);
    bool reopenTicket(const QString &ticketId, const QString &reason);
    
    // 分配管理
    bool assignTicket(const QString &ticketId, const QString &expertId);
    bool reassignTicket(const QString &ticketId, const QString &newExpertId, const QString &reason);
    
    // 评论系统
    QString addComment(const QString &ticketId, const QString &content, bool isInternal = false);
    bool updateComment(const QString &commentId, const QString &content);
    bool deleteComment(const QString &commentId);
    
    // 附件管理
    QString addAttachment(const QString &ticketId, const QString &filePath, const QString &description = "");
    bool removeAttachment(const QString &attachmentId);
    QList<TicketAttachment> getTicketAttachments(const QString &ticketId) const;
    
    // 查询接口
    WorkOrderTicket getTicket(const QString &ticketId) const;
    QList<WorkOrderTicket> getTicketsByUser(const QString &userId) const;
    QList<WorkOrderTicket> getTicketsByStatus(TicketStatus status) const;
    QList<WorkOrderTicket> getTicketsByCategory(TicketCategory category) const;
    QList<WorkOrderTicket> searchTickets(const QString &query) const;
    
    // 统计信息
    QJsonObject getTicketStatistics() const;
    QJsonObject getUserWorkload(const QString &userId) const;
    QList<WorkOrderTicket> getRecentTickets(int days = 7) const;
    
    // 知识库
    void linkToKnowledgeBase(const QString &ticketId, const QString &knowledgeBaseId);
    QStringList suggestSimilarTickets(const QString &ticketId) const;
    void generateKnowledgeBaseEntry(const QString &ticketId);
    
    // 会话关联
    void linkToSession(const QString &ticketId, const QString &sessionId);
    QString getTicketFromSession(const QString &sessionId) const;
    
    // 数据处理
    void processTicketData(const QByteArray &data);

signals:
    void ticketCreated(const WorkOrderTicket &ticket);
    void ticketCreated(const QString &ticketId);  // For simple ID notification
    void ticketUpdated(const WorkOrderTicket &ticket);
    void ticketAssigned(const QString &ticketId, const QString &expertId);
    void ticketClosed(const WorkOrderTicket &ticket);
    void commentAdded(const QString &ticketId, const TicketComment &comment);
    void attachmentAdded(const QString &ticketId, const TicketAttachment &attachment);
    void ticketError(const QString &error);

private:
    enum TicketMessageType {
        CreateTicketMsg = 21,
        UpdateTicketMsg = 22,
        CommentMsg = 23,
        AttachmentMsg = 24,
        TicketQueryMsg = 25,
        TicketResponseMsg = 26,
        StatisticsMsg = 27
    };

    void sendTicketMessage(TicketMessageType type, const QJsonObject &data);
    void processCreateTicket(const QJsonObject &data);
    void processUpdateTicket(const QJsonObject &data);
    void processComment(const QJsonObject &data);
    void processAttachment(const QJsonObject &data);
    void processTicketQuery(const QJsonObject &data);
    
    QString generateTicketId();
    QString generateCommentId();
    QString generateAttachmentId();
    
    QJsonObject ticketToJson(const WorkOrderTicket &ticket) const;
    WorkOrderTicket ticketFromJson(const QJsonObject &json) const;
    
    void saveTicketDatabase();
    void loadTicketDatabase();
    void updateTicketSearchIndex(const WorkOrderTicket &ticket);
    QStringList extractKeywords(const QString &text) const;
    
    QTcpSocket *_socket;
    
    // 数据存储
    QMap<QString, WorkOrderTicket> _tickets;
    QMap<QString, QString> _sessionToTicket; // sessionId -> ticketId
    QMap<QString, QStringList> _userTickets; // userId -> list of ticketIds
    
    // 搜索索引
    QMap<QString, QStringList> _keywordIndex; // keyword -> list of ticketIds
    QMap<TicketCategory, QStringList> _categoryIndex;
    QMap<TicketStatus, QStringList> _statusIndex;
    
    QString _databasePath;
    QString _attachmentPath;
};

#endif // TICKETSYSTEM_H