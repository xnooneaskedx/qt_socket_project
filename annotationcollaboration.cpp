#include "annotationcollaboration.h"
#include <QDebug>
#include <QUuid>
#include <QDataStream>
#include <QJsonParseError>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTimer>
#include <QPainterPath>
#include <QFontMetrics>
#include <qmath.h>

AnnotationCollaboration::AnnotationCollaboration(QObject *parent)
    : QObject(parent)
    , _socket(nullptr)
    , _cursorCleanupTimer(new QTimer(this))
    , _cursorTimeoutSeconds(10)
{
    // 设置数据路径
    QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    _databasePath = dataPath + "/annotations.json";
    QDir().mkpath(QFileInfo(_databasePath).path());
    
    // 设置光标清理定时器
    _cursorCleanupTimer->setInterval(5000); // 5秒清理一次
    _cursorCleanupTimer->setSingleShot(false);
    connect(_cursorCleanupTimer, &QTimer::timeout, this, &AnnotationCollaboration::onCursorTimeout);
    _cursorCleanupTimer->start();
    
    loadAnnotationDatabase();
    
    qDebug() << "AnnotationCollaboration created";
}

AnnotationCollaboration::~AnnotationCollaboration()
{
    saveAnnotationDatabase();
    qDebug() << "AnnotationCollaboration destroyed";
}

void AnnotationCollaboration::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

QString AnnotationCollaboration::createAnnotation(AnnotationType type, AnnotationTarget target,
                                                 const QString &targetId, const QList<QPointF> &points,
                                                 const QColor &color, int lineWidth)
{
    AnnotationData annotation;
    annotation.annotationId = generateAnnotationId();
    annotation.type = type;
    annotation.target = target;
    annotation.targetId = targetId;
    annotation.color = color;
    annotation.lineWidth = lineWidth;
    annotation.createdTime = QDateTime::currentDateTime();
    annotation.updatedTime = annotation.createdTime;
    annotation.isVisible = true;
    annotation.isPersistent = true;
    annotation.zOrder = _annotations.size(); // 简单的图层管理
    
    // 转换为相对坐标并存储
    for (const QPointF &point : points) {
        AnnotationPoint annotationPoint;
        annotationPoint.position = point; // 假设已经是相对坐标
        annotationPoint.timestamp = QDateTime::currentMSecsSinceEpoch();
        annotation.points.append(annotationPoint);
    }
    
    // 获取当前用户信息（需要集成用户认证模块）
    // annotation.authorId = currentUserId;
    // annotation.authorName = currentUserName;
    
    // 存储标注
    _annotations[annotation.annotationId] = annotation;
    _targetAnnotations[targetId].append(annotation.annotationId);
    
    // 清理渲染缓存
    _renderCache.remove(targetId);
    
    // 发送到服务器
    QJsonObject annotationData = annotationToJson(annotation);
    sendAnnotationMessage(CreateAnnotationMsg, annotationData);
    
    emit annotationCreated(annotation);
    
    qDebug() << "Annotation created:" << annotation.annotationId << "Type:" << type << "Target:" << targetId;
    return annotation.annotationId;
}

bool AnnotationCollaboration::updateAnnotation(const QString &annotationId, const QList<QPointF> &points)
{
    auto annotationIt = _annotations.find(annotationId);
    if (annotationIt == _annotations.end()) {
        return false;
    }
    
    AnnotationData &annotation = annotationIt.value();
    
    // 更新点数据
    annotation.points.clear();
    for (const QPointF &point : points) {
        AnnotationPoint annotationPoint;
        annotationPoint.position = point;
        annotationPoint.timestamp = QDateTime::currentMSecsSinceEpoch();
        annotation.points.append(annotationPoint);
    }
    
    annotation.updatedTime = QDateTime::currentDateTime();
    
    // 清理渲染缓存
    _renderCache.remove(annotation.targetId);
    
    // 发送更新到服务器
    QJsonObject updateData;
    updateData["annotationId"] = annotationId;
    updateData["points"] = QJsonArray(); // 转换点数据
    updateData["updatedTime"] = annotation.updatedTime.toString(Qt::ISODate);
    
    sendAnnotationMessage(UpdateAnnotationMsg, updateData);
    
    emit annotationUpdated(annotation);
    
    qDebug() << "Annotation updated:" << annotationId;
    return true;
}

bool AnnotationCollaboration::updateAnnotationText(const QString &annotationId, const QString &text, const QPointF &position)
{
    auto annotationIt = _annotations.find(annotationId);
    if (annotationIt == _annotations.end()) {
        return false;
    }
    
    AnnotationData &annotation = annotationIt.value();
    annotation.text = text;
    annotation.textPosition = position;
    annotation.updatedTime = QDateTime::currentDateTime();
    
    // 清理渲染缓存
    _renderCache.remove(annotation.targetId);
    
    QJsonObject updateData;
    updateData["annotationId"] = annotationId;
    updateData["text"] = text;
    updateData["textPosition"] = QJsonObject{{"x", position.x()}, {"y", position.y()}};
    updateData["updatedTime"] = annotation.updatedTime.toString(Qt::ISODate);
    
    sendAnnotationMessage(UpdateAnnotationMsg, updateData);
    
    emit annotationUpdated(annotation);
    
    qDebug() << "Annotation text updated:" << annotationId << "Text:" << text;
    return true;
}

bool AnnotationCollaboration::updateAnnotationStyle(const QString &annotationId, const QColor &color, int lineWidth)
{
    auto annotationIt = _annotations.find(annotationId);
    if (annotationIt == _annotations.end()) {
        return false;
    }
    
    AnnotationData &annotation = annotationIt.value();
    annotation.color = color;
    annotation.lineWidth = lineWidth;
    annotation.updatedTime = QDateTime::currentDateTime();
    
    // 清理渲染缓存
    _renderCache.remove(annotation.targetId);
    
    QJsonObject updateData;
    updateData["annotationId"] = annotationId;
    updateData["color"] = color.name();
    updateData["lineWidth"] = lineWidth;
    updateData["updatedTime"] = annotation.updatedTime.toString(Qt::ISODate);
    
    sendAnnotationMessage(UpdateAnnotationMsg, updateData);
    
    emit annotationUpdated(annotation);
    
    qDebug() << "Annotation style updated:" << annotationId;
    return true;
}

bool AnnotationCollaboration::deleteAnnotation(const QString &annotationId)
{
    auto annotationIt = _annotations.find(annotationId);
    if (annotationIt == _annotations.end()) {
        return false;
    }
    
    QString targetId = annotationIt->targetId;
    
    // 从索引中移除
    _targetAnnotations[targetId].removeAll(annotationId);
    
    // 删除标注
    _annotations.erase(annotationIt);
    
    // 清理渲染缓存
    _renderCache.remove(targetId);
    
    // 发送删除消息到服务器
    QJsonObject deleteData;
    deleteData["annotationId"] = annotationId;
    
    sendAnnotationMessage(DeleteAnnotationMsg, deleteData);
    
    emit annotationDeleted(annotationId);
    
    qDebug() << "Annotation deleted:" << annotationId;
    return true;
}

void AnnotationCollaboration::updateCursorPosition(const QPointF &position)
{
    // 获取当前用户信息（需要集成用户认证模块）
    QString userId = "current_user"; // 实际应该从认证模块获取
    
    CollaborationCursor cursor;
    cursor.userId = userId;
    cursor.userName = "Current User";
    cursor.position = position;
    cursor.color = Qt::blue;
    cursor.lastUpdate = QDateTime::currentDateTime();
    cursor.isActive = true;
    
    _activeCursors[userId] = cursor;
    
    // 广播光标位置
    QJsonObject cursorData;
    cursorData["userId"] = userId;
    cursorData["userName"] = cursor.userName;
    cursorData["position"] = QJsonObject{{"x", position.x()}, {"y", position.y()}};
    cursorData["color"] = cursor.color.name();
    cursorData["timestamp"] = cursor.lastUpdate.toString(Qt::ISODate);
    
    sendAnnotationMessage(CursorPositionMsg, cursorData);
    
    emit cursorPositionChanged(cursor);
}

void AnnotationCollaboration::broadcastCursorPosition(const QString &userId, const QPointF &position)
{
    auto cursorIt = _activeCursors.find(userId);
    if (cursorIt != _activeCursors.end()) {
        cursorIt->position = position;
        cursorIt->lastUpdate = QDateTime::currentDateTime();
        cursorIt->isActive = true;
        
        emit cursorPositionChanged(cursorIt.value());
    }
}

QList<AnnotationCollaboration::AnnotationData> AnnotationCollaboration::getAnnotations(const QString &targetId) const
{
    QList<AnnotationData> result;
    
    auto targetIt = _targetAnnotations.find(targetId);
    if (targetIt != _targetAnnotations.end()) {
        for (const QString &annotationId : targetIt.value()) {
            auto annotationIt = _annotations.find(annotationId);
            if (annotationIt != _annotations.end() && annotationIt->isVisible) {
                result.append(annotationIt.value());
            }
        }
    }
    
    // 按z顺序排序
    std::sort(result.begin(), result.end(), 
              [](const AnnotationData &a, const AnnotationData &b) {
                  return a.zOrder < b.zOrder;
              });
    
    return result;
}

QList<AnnotationCollaboration::AnnotationData> AnnotationCollaboration::getSessionAnnotations(const QString &sessionId) const
{
    QList<AnnotationData> result;
    
    auto sessionIt = _sessionAnnotations.find(sessionId);
    if (sessionIt != _sessionAnnotations.end()) {
        for (const QString &annotationId : sessionIt.value()) {
            auto annotationIt = _annotations.find(annotationId);
            if (annotationIt != _annotations.end()) {
                result.append(annotationIt.value());
            }
        }
    }
    
    return result;
}

QList<AnnotationCollaboration::CollaborationCursor> AnnotationCollaboration::getActiveCursors() const
{
    QList<CollaborationCursor> activeCursors;
    
    for (auto it = _activeCursors.begin(); it != _activeCursors.end(); ++it) {
        if (it->isActive) {
            activeCursors.append(it.value());
        }
    }
    
    return activeCursors;
}

AnnotationCollaboration::AnnotationData AnnotationCollaboration::getAnnotation(const QString &annotationId) const
{
    auto annotationIt = _annotations.find(annotationId);
    if (annotationIt != _annotations.end()) {
        return annotationIt.value();
    }
    return AnnotationData();
}

QPixmap AnnotationCollaboration::renderAnnotations(const QPixmap &baseImage, const QString &targetId) const
{
    // 检查缓存
    QString cacheKey = targetId + "_" + QString::number(baseImage.cacheKey());
    auto cacheIt = _renderCache.find(cacheKey);
    if (cacheIt != _renderCache.end()) {
        return cacheIt.value();
    }
    
    QPixmap result = baseImage.copy();
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    
    QList<AnnotationData> annotations = getAnnotations(targetId);
    
    for (const AnnotationData &annotation : annotations) {
        if (annotation.isVisible) {
            drawAnnotation(painter, annotation, result.size());
        }
    }
    
    painter.end();
    
    // 缓存结果
    _renderCache[cacheKey] = result;
    
    return result;
}

void AnnotationCollaboration::drawAnnotation(QPainter &painter, const AnnotationData &annotation, const QSize &canvasSize) const
{
    painter.setPen(QPen(annotation.color, annotation.lineWidth));
    painter.setBrush(Qt::NoBrush);
    
    if (annotation.points.isEmpty()) return;
    
    // 转换相对坐标为绝对坐标
    QList<QPointF> absolutePoints;
    for (const AnnotationPoint &point : annotation.points) {
        absolutePoints.append(relativeToAbsolute(point.position, canvasSize));
    }
    
    switch (annotation.type) {
        case Arrow:
            if (absolutePoints.size() >= 2) {
                drawArrow(painter, absolutePoints[0], absolutePoints[1], annotation.color, annotation.lineWidth);
            }
            break;
            
        case Circle:
            if (absolutePoints.size() >= 2) {
                QRectF rect(absolutePoints[0], absolutePoints[1]);
                painter.drawEllipse(rect);
            }
            break;
            
        case Rectangle:
            if (absolutePoints.size() >= 2) {
                QRectF rect(absolutePoints[0], absolutePoints[1]);
                painter.drawRect(rect);
            }
            break;
            
        case Line:
            if (absolutePoints.size() >= 2) {
                painter.drawLine(absolutePoints[0], absolutePoints[1]);
            }
            break;
            
        case FreeDrawing:
            if (absolutePoints.size() > 1) {
                QPainterPath path;
                path.moveTo(absolutePoints[0]);
                for (int i = 1; i < absolutePoints.size(); ++i) {
                    path.lineTo(absolutePoints[i]);
                }
                painter.drawPath(path);
            }
            break;
            
        case Text:
            if (!annotation.text.isEmpty() && !absolutePoints.isEmpty()) {
                QPointF textPos = absolutePoints[0];
                if (!annotation.textPosition.isNull()) {
                    textPos = relativeToAbsolute(annotation.textPosition, canvasSize);
                }
                
                // 绘制文本背景
                QFontMetrics fm(painter.font());
                QRect textRect = fm.boundingRect(annotation.text);
                textRect.moveTopLeft(textPos.toPoint());
                
                painter.fillRect(textRect.adjusted(-2, -2, 2, 2), QColor(255, 255, 255, 200));
                painter.drawText(textPos, annotation.text);
            }
            break;
            
        case Marker:
            if (!absolutePoints.isEmpty()) {
                QPointF center = absolutePoints[0];
                int radius = qMax(annotation.lineWidth * 3, 6);
                
                painter.setBrush(annotation.color);
                painter.drawEllipse(center, radius, radius);
            }
            break;
            
        case Dimension:
            if (absolutePoints.size() >= 2) {
                drawDimensionLine(painter, absolutePoints[0], absolutePoints[1], 
                                annotation.text, annotation.color, annotation.lineWidth);
            }
            break;
            
        case Warning:
            if (!absolutePoints.isEmpty()) {
                QPointF center = absolutePoints[0];
                int size = qMax(annotation.lineWidth * 8, 16);
                
                // 绘制三角形警告标志
                QPolygonF triangle;
                triangle << QPointF(center.x(), center.y() - size/2)
                        << QPointF(center.x() - size/2, center.y() + size/2)
                        << QPointF(center.x() + size/2, center.y() + size/2);
                
                painter.setBrush(QColor(255, 255, 0, 200));
                painter.drawPolygon(triangle);
                
                // 绘制感叹号
                painter.setBrush(annotation.color);
                painter.drawText(center.x() - 3, center.y() + 3, "!");
            }
            break;
            
        case CheckMark:
            if (!absolutePoints.isEmpty()) {
                QPointF center = absolutePoints[0];
                int size = qMax(annotation.lineWidth * 6, 12);
                
                // 绘制对勾
                QPainterPath checkPath;
                checkPath.moveTo(center.x() - size/3, center.y());
                checkPath.lineTo(center.x(), center.y() + size/3);
                checkPath.lineTo(center.x() + size/2, center.y() - size/3);
                
                painter.setPen(QPen(annotation.color, annotation.lineWidth * 2));
                painter.drawPath(checkPath);
            }
            break;
    }
}

void AnnotationCollaboration::drawArrow(QPainter &painter, const QPointF &start, const QPointF &end, const QColor &color, int width) const
{
    painter.setPen(QPen(color, width));
    
    // 绘制主线
    painter.drawLine(start, end);
    
    // 计算箭头
    QPointF direction = end - start;
    qreal length = qSqrt(direction.x() * direction.x() + direction.y() * direction.y());
    
    if (length > 0) {
        direction /= length;
        
        qreal arrowLength = qMin(length * 0.3, 20.0);
        qreal arrowAngle = M_PI / 6; // 30度
        
        QPointF arrowP1 = end - QPointF(
            arrowLength * (direction.x() * qCos(arrowAngle) - direction.y() * qSin(arrowAngle)),
            arrowLength * (direction.x() * qSin(arrowAngle) + direction.y() * qCos(arrowAngle))
        );
        
        QPointF arrowP2 = end - QPointF(
            arrowLength * (direction.x() * qCos(-arrowAngle) - direction.y() * qSin(-arrowAngle)),
            arrowLength * (direction.x() * qSin(-arrowAngle) + direction.y() * qCos(-arrowAngle))
        );
        
        painter.drawLine(end, arrowP1);
        painter.drawLine(end, arrowP2);
    }
}

void AnnotationCollaboration::drawDimensionLine(QPainter &painter, const QPointF &start, const QPointF &end, 
                                               const QString &text, const QColor &color, int width) const
{
    painter.setPen(QPen(color, width));
    
    // 绘制主线
    painter.drawLine(start, end);
    
    // 绘制端点标记
    int markSize = width * 3;
    painter.drawLine(start.x() - markSize/2, start.y() - markSize/2, 
                    start.x() + markSize/2, start.y() + markSize/2);
    painter.drawLine(start.x() - markSize/2, start.y() + markSize/2, 
                    start.x() + markSize/2, start.y() - markSize/2);
    
    painter.drawLine(end.x() - markSize/2, end.y() - markSize/2, 
                    end.x() + markSize/2, end.y() + markSize/2);
    painter.drawLine(end.x() - markSize/2, end.y() + markSize/2, 
                    end.x() + markSize/2, end.y() - markSize/2);
    
    // 绘制尺寸文本
    if (!text.isEmpty()) {
        QPointF midPoint = (start + end) / 2;
        QFontMetrics fm(painter.font());
        QRect textRect = fm.boundingRect(text);
        textRect.moveCenter(midPoint.toPoint());
        
        painter.fillRect(textRect.adjusted(-2, -2, 2, 2), QColor(255, 255, 255, 200));
        painter.drawText(textRect, Qt::AlignCenter, text);
    }
}

void AnnotationCollaboration::processAnnotationData(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    quint8 messageType = static_cast<quint8>(data.at(0));
    QByteArray payload = data.mid(1);
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(payload, &error);
    
    if (error.error != QJsonParseError::NoError) {
        emit annotationError("Invalid annotation data format");
        return;
    }
    
    QJsonObject obj = doc.object();
    
    switch (static_cast<AnnotationMessageType>(messageType)) {
        case CreateAnnotationMsg:
            processCreateAnnotation(obj);
            break;
        case UpdateAnnotationMsg:
            processUpdateAnnotation(obj);
            break;
        case DeleteAnnotationMsg:
            processDeleteAnnotation(obj);
            break;
        case CursorPositionMsg:
            processCursorPosition(obj);
            break;
        case SnapshotMsg:
            processSnapshot(obj);
            break;
        default:
            qDebug() << "Unknown annotation message type:" << messageType;
            break;
    }
}

void AnnotationCollaboration::sendAnnotationMessage(AnnotationMessageType type, const QJsonObject &data)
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

QString AnnotationCollaboration::generateAnnotationId()
{
    return "ANN_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QJsonObject AnnotationCollaboration::annotationToJson(const AnnotationData &annotation) const
{
    QJsonObject json;
    
    json["annotationId"] = annotation.annotationId;
    json["sessionId"] = annotation.sessionId;
    json["authorId"] = annotation.authorId;
    json["authorName"] = annotation.authorName;
    json["type"] = static_cast<int>(annotation.type);
    json["target"] = static_cast<int>(annotation.target);
    json["targetId"] = annotation.targetId;
    json["color"] = annotation.color.name();
    json["lineWidth"] = annotation.lineWidth;
    json["text"] = annotation.text;
    json["createdTime"] = annotation.createdTime.toString(Qt::ISODate);
    json["isVisible"] = annotation.isVisible;
    json["isPersistent"] = annotation.isPersistent;
    json["zOrder"] = annotation.zOrder;
    
    // 转换点数据
    QJsonArray pointsArray;
    for (const AnnotationPoint &point : annotation.points) {
        QJsonObject pointObj;
        pointObj["x"] = point.position.x();
        pointObj["y"] = point.position.y();
        pointObj["timestamp"] = point.timestamp;
        pointsArray.append(pointObj);
    }
    json["points"] = pointsArray;
    
    return json;
}

AnnotationCollaboration::AnnotationData AnnotationCollaboration::annotationFromJson(const QJsonObject &json) const
{
    AnnotationData annotation;
    
    annotation.annotationId = json["annotationId"].toString();
    annotation.sessionId = json["sessionId"].toString();
    annotation.authorId = json["authorId"].toString();
    annotation.authorName = json["authorName"].toString();
    annotation.type = static_cast<AnnotationType>(json["type"].toInt());
    annotation.target = static_cast<AnnotationTarget>(json["target"].toInt());
    annotation.targetId = json["targetId"].toString();
    annotation.color = QColor(json["color"].toString());
    annotation.lineWidth = json["lineWidth"].toInt();
    annotation.text = json["text"].toString();
    annotation.createdTime = QDateTime::fromString(json["createdTime"].toString(), Qt::ISODate);
    annotation.isVisible = json["isVisible"].toBool();
    annotation.isPersistent = json["isPersistent"].toBool();
    annotation.zOrder = json["zOrder"].toInt();
    
    // 解析点数据
    QJsonArray pointsArray = json["points"].toArray();
    for (const QJsonValue &pointValue : pointsArray) {
        QJsonObject pointObj = pointValue.toObject();
        AnnotationPoint point;
        point.position = QPointF(pointObj["x"].toDouble(), pointObj["y"].toDouble());
        point.timestamp = pointObj["timestamp"].toVariant().toLongLong();
        annotation.points.append(point);
    }
    
    return annotation;
}

QPointF AnnotationCollaboration::absoluteToRelative(const QPointF &absolute, const QSize &canvasSize) const
{
    if (canvasSize.isEmpty()) return absolute;
    
    return QPointF(absolute.x() / canvasSize.width(), absolute.y() / canvasSize.height());
}

QPointF AnnotationCollaboration::relativeToAbsolute(const QPointF &relative, const QSize &canvasSize) const
{
    return QPointF(relative.x() * canvasSize.width(), relative.y() * canvasSize.height());
}

void AnnotationCollaboration::processCreateAnnotation(const QJsonObject &data)
{
    AnnotationData annotation = annotationFromJson(data);
    
    _annotations[annotation.annotationId] = annotation;
    _targetAnnotations[annotation.targetId].append(annotation.annotationId);
    
    if (!annotation.sessionId.isEmpty()) {
        _sessionAnnotations[annotation.sessionId].append(annotation.annotationId);
    }
    
    _renderCache.remove(annotation.targetId);
    
    emit annotationCreated(annotation);
}

void AnnotationCollaboration::processUpdateAnnotation(const QJsonObject &data)
{
    QString annotationId = data["annotationId"].toString();
    auto annotationIt = _annotations.find(annotationId);
    
    if (annotationIt != _annotations.end()) {
        AnnotationData &annotation = annotationIt.value();
        
        if (data.contains("text")) {
            annotation.text = data["text"].toString();
        }
        if (data.contains("color")) {
            annotation.color = QColor(data["color"].toString());
        }
        if (data.contains("lineWidth")) {
            annotation.lineWidth = data["lineWidth"].toInt();
        }
        
        annotation.updatedTime = QDateTime::currentDateTime();
        _renderCache.remove(annotation.targetId);
        
        emit annotationUpdated(annotation);
    }
}

void AnnotationCollaboration::processDeleteAnnotation(const QJsonObject &data)
{
    QString annotationId = data["annotationId"].toString();
    auto annotationIt = _annotations.find(annotationId);
    
    if (annotationIt != _annotations.end()) {
        QString targetId = annotationIt->targetId;
        _targetAnnotations[targetId].removeAll(annotationId);
        _annotations.erase(annotationIt);
        _renderCache.remove(targetId);
        
        emit annotationDeleted(annotationId);
    }
}

void AnnotationCollaboration::processCursorPosition(const QJsonObject &data)
{
    QString userId = data["userId"].toString();
    
    CollaborationCursor cursor;
    cursor.userId = userId;
    cursor.userName = data["userName"].toString();
    cursor.position = QPointF(data["position"].toObject()["x"].toDouble(),
                             data["position"].toObject()["y"].toDouble());
    cursor.color = QColor(data["color"].toString());
    cursor.lastUpdate = QDateTime::fromString(data["timestamp"].toString(), Qt::ISODate);
    cursor.isActive = true;
    
    _activeCursors[userId] = cursor;
    
    emit cursorPositionChanged(cursor);
}

void AnnotationCollaboration::processSnapshot(const QJsonObject &data)
{
    // 处理快照相关消息
}

void AnnotationCollaboration::onCursorTimeout()
{
    cleanupExpiredCursors();
}

void AnnotationCollaboration::cleanupExpiredCursors()
{
    QDateTime now = QDateTime::currentDateTime();
    QStringList expiredUsers;
    
    for (auto it = _activeCursors.begin(); it != _activeCursors.end(); ++it) {
        if (it->lastUpdate.secsTo(now) > _cursorTimeoutSeconds) {
            expiredUsers.append(it.key());
        }
    }
    
    for (const QString &userId : expiredUsers) {
        _activeCursors.remove(userId);
        emit cursorRemoved(userId);
    }
}

void AnnotationCollaboration::saveAnnotationDatabase()
{
    QJsonObject rootObj;
    QJsonArray annotationsArray;
    
    for (auto it = _annotations.begin(); it != _annotations.end(); ++it) {
        if (it->isPersistent) {
            annotationsArray.append(annotationToJson(it.value()));
        }
    }
    
    rootObj["annotations"] = annotationsArray;
    rootObj["version"] = "1.0";
    rootObj["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    QJsonDocument doc(rootObj);
    
    QFile file(_databasePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson());
        qDebug() << "Annotation database saved";
    } else {
        qDebug() << "Failed to save annotation database";
    }
}

void AnnotationCollaboration::loadAnnotationDatabase()
{
    QFile file(_databasePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Annotation database file not found";
        return;
    }
    
    QByteArray data = file.readAll();
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "Failed to parse annotation database:" << error.errorString();
        return;
    }
    
    QJsonObject rootObj = doc.object();
    QJsonArray annotationsArray = rootObj["annotations"].toArray();
    
    for (const QJsonValue &value : annotationsArray) {
        AnnotationData annotation = annotationFromJson(value.toObject());
        _annotations[annotation.annotationId] = annotation;
        _targetAnnotations[annotation.targetId].append(annotation.annotationId);
        
        if (!annotation.sessionId.isEmpty()) {
            _sessionAnnotations[annotation.sessionId].append(annotation.annotationId);
        }
    }
    
    qDebug() << "Loaded" << _annotations.size() << "annotations from database";
}