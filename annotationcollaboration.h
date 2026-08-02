#ifndef ANNOTATIONCOLLABORATION_H
#define ANNOTATIONCOLLABORATION_H

#include <QObject>
#include <QTcpSocket>
#include <QString>
#include <QPoint>
#include <QPointF>
#include <QColor>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QPixmap>
#include <QPainter>
#include <QMap>
#include <QList>

class AnnotationCollaboration : public QObject
{
    Q_OBJECT

public:
    enum AnnotationType {
        Arrow,          // 箭头
        Circle,         // 圆圈
        Rectangle,      // 矩形
        Line,           // 直线
        FreeDrawing,    // 自由绘制
        Text,           // 文本标注
        Marker,         // 标记点
        Dimension,      // 尺寸标注
        Warning,        // 警告标记
        CheckMark       // 检查标记
    };

    enum AnnotationTarget {
        VideoFrame,     // 视频帧
        ImageFile,      // 图片文件
        DocumentPage,   // 文档页面
        ScreenCapture,  // 屏幕截图
        Drawing         // 绘图板
    };

    struct AnnotationPoint {
        QPointF position;   // 相对坐标 (0.0-1.0)
        qint64 timestamp;
    };

    struct AnnotationData {
        QString annotationId;
        QString sessionId;
        QString authorId;
        QString authorName;
        AnnotationType type;
        AnnotationTarget target;
        QString targetId;       // 目标文件ID或视频帧ID
        
        // 几何数据
        QList<AnnotationPoint> points;
        QColor color;
        int lineWidth;
        QString text;
        QPointF textPosition;
        
        // 时间信息
        QDateTime createdTime;
        QDateTime updatedTime;
        qint64 duration;        // 显示持续时间(毫秒)
        
        // 元数据
        bool isVisible;
        bool isPersistent;      // 是否持久化保存
        int zOrder;            // 图层顺序
        QJsonObject properties; // 扩展属性
    };

    struct CollaborationCursor {
        QString userId;
        QString userName;
        QPointF position;
        QColor color;
        QDateTime lastUpdate;
        bool isActive;
    };

    explicit AnnotationCollaboration(QObject *parent = nullptr);
    ~AnnotationCollaboration();

    void setSocket(QTcpSocket *socket);

    // 标注管理
    QString createAnnotation(AnnotationType type, AnnotationTarget target, 
                           const QString &targetId, const QList<QPointF> &points, 
                           const QColor &color = Qt::red, int lineWidth = 2);
    
    bool updateAnnotation(const QString &annotationId, const QList<QPointF> &points);
    bool updateAnnotationText(const QString &annotationId, const QString &text, const QPointF &position);
    bool updateAnnotationStyle(const QString &annotationId, const QColor &color, int lineWidth);
    bool deleteAnnotation(const QString &annotationId);
    
    // 协作功能
    void updateCursorPosition(const QPointF &position);
    void broadcastCursorPosition(const QString &userId, const QPointF &position);
    
    // 查询接口
    QList<AnnotationData> getAnnotations(const QString &targetId) const;
    QList<AnnotationData> getSessionAnnotations(const QString &sessionId) const;
    QList<CollaborationCursor> getActiveCursors() const;
    AnnotationData getAnnotation(const QString &annotationId) const;
    
    // 渲染支持
    QPixmap renderAnnotations(const QPixmap &baseImage, const QString &targetId) const;
    void drawAnnotation(QPainter &painter, const AnnotationData &annotation, const QSize &canvasSize) const;
    
    // 导入导出
    bool exportAnnotations(const QString &targetId, const QString &filePath) const;
    bool importAnnotations(const QString &filePath, const QString &targetId);
    
    // 权限控制
    bool canUserAnnotate(const QString &userId) const;
    void setAnnotationPermission(const QString &userId, bool canAnnotate);
    
    // 快照功能
    QString createSnapshot(const QString &targetId, const QString &description = "");
    QStringList getSnapshots(const QString &targetId) const;
    bool restoreSnapshot(const QString &snapshotId);
    
    // 数据处理
    void processAnnotationData(const QByteArray &data);

signals:
    void annotationCreated(const AnnotationData &annotation);
    void annotationUpdated(const AnnotationData &annotation);
    void annotationDeleted(const QString &annotationId);
    void cursorPositionChanged(const CollaborationCursor &cursor);
    void cursorRemoved(const QString &userId);
    void snapshotCreated(const QString &snapshotId, const QString &targetId);
    void annotationError(const QString &error);

private slots:
    void onCursorTimeout();

private:
    enum AnnotationMessageType {
        CreateAnnotationMsg = 28,
        UpdateAnnotationMsg = 29,
        DeleteAnnotationMsg = 30,
        CursorPositionMsg = 31,
        SnapshotMsg = 32,
        PermissionMsg = 33
    };

    void sendAnnotationMessage(AnnotationMessageType type, const QJsonObject &data);
    void processCreateAnnotation(const QJsonObject &data);
    void processUpdateAnnotation(const QJsonObject &data);
    void processDeleteAnnotation(const QJsonObject &data);
    void processCursorPosition(const QJsonObject &data);
    void processSnapshot(const QJsonObject &data);
    
    QString generateAnnotationId();
    QString generateSnapshotId();
    
    QJsonObject annotationToJson(const AnnotationData &annotation) const;
    AnnotationData annotationFromJson(const QJsonObject &json) const;
    
    QPointF absoluteToRelative(const QPointF &absolute, const QSize &canvasSize) const;
    QPointF relativeToAbsolute(const QPointF &relative, const QSize &canvasSize) const;
    
    void drawArrow(QPainter &painter, const QPointF &start, const QPointF &end, const QColor &color, int width) const;
    void drawDimensionLine(QPainter &painter, const QPointF &start, const QPointF &end, const QString &text, const QColor &color, int width) const;
    
    void cleanupExpiredCursors();
    void saveAnnotationDatabase();
    void loadAnnotationDatabase();
    
    QTcpSocket *_socket;
    
    // 数据存储
    QMap<QString, AnnotationData> _annotations;
    QMap<QString, QStringList> _targetAnnotations; // targetId -> list of annotationIds
    QMap<QString, QStringList> _sessionAnnotations; // sessionId -> list of annotationIds
    
    // 协作状态
    QMap<QString, CollaborationCursor> _activeCursors; // userId -> cursor
    QMap<QString, bool> _userPermissions; // userId -> canAnnotate
    
    // 快照系统
    QMap<QString, QJsonObject> _snapshots; // snapshotId -> snapshot data
    QMap<QString, QStringList> _targetSnapshots; // targetId -> list of snapshotIds
    
    // 配置
    QTimer *_cursorCleanupTimer;
    int _cursorTimeoutSeconds;
    QString _databasePath;
    
    // 渲染缓存
    mutable QMap<QString, QPixmap> _renderCache;
};

#endif // ANNOTATIONCOLLABORATION_H