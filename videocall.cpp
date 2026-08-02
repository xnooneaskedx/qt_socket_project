#include "videocall.h"
#include <QDebug>
#include <QDataStream>
#include <QBuffer>
#include <QCameraInfo>
#include <QImage>
#include <QThread>
#include <QPainter>
#include <QFont>
#include <QPen>
#include <QBrush>
#include <cmath>

const QSize VideoCall::FRAME_SIZE(640, 480);

VideoCall::VideoCall(QObject *parent)
    : QObject(parent)
    , _camera(nullptr)
    , _imageCapture(nullptr)
    , _socket(nullptr)
    , _frameTimer(new QTimer(this))
    , _displayWidget(nullptr)
    , _isCapturing(false)
{
    _frameTimer->setSingleShot(false);
    connect(_frameTimer, &QTimer::timeout, this, &VideoCall::sendVideoFrame);
    
    qDebug() << "VideoCall created";
}

VideoCall::~VideoCall()
{
    stopCapture();
    qDebug() << "VideoCall destroyed";
}

void VideoCall::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

void VideoCall::setDisplayWidget(void *displayWidget)
{
    _displayWidget = displayWidget;
}

bool VideoCall::startCapture()
{
    if (_isCapturing) {
        qDebug() << "Video capture already started";
        return true;
    }
    
    // Get available cameras
    QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    qDebug() << "Available cameras:" << cameras.size();
    
    if (cameras.isEmpty()) {
        // VMware/Testing mode - simulate camera with fake frames
        qDebug() << "No physical camera found. Starting DEMO mode with simulated video...";
        _isCapturing = true;
        _frameTimer->start(1000 / FRAME_RATE);
        qDebug() << "✅ DEMO Video mode started (simulated frames)";
        return true;
    }
    
    // Normal camera code continues here...
    // List all available cameras for debugging
    for (int i = 0; i < cameras.size(); ++i) {
        const QCameraInfo &info = cameras.at(i);
        qDebug() << QString("Camera %1: %2 - %3").arg(i).arg(info.deviceName()).arg(info.description());
    }
    
    // Try each camera until one works
    QCameraInfo selectedCamera;
    bool cameraFound = false;
    
    // First try default camera
    QCameraInfo defaultCamera = QCameraInfo::defaultCamera();
    if (!defaultCamera.isNull()) {
        selectedCamera = defaultCamera;
        qDebug() << "Trying default camera:" << selectedCamera.deviceName();
    } else if (cameras.size() > 1) {
        // Try video2 first (often the actual camera on integrated systems)
        for (const QCameraInfo &camera : cameras) {
            if (camera.deviceName().contains("video2")) {
                selectedCamera = camera;
                qDebug() << "Trying video2 camera:" << selectedCamera.deviceName();
                cameraFound = true;
                break;
            }
        }
        if (!cameraFound) {
            selectedCamera = cameras.first();
            qDebug() << "No video2, trying first available:" << selectedCamera.deviceName();
        }
    } else {
        selectedCamera = cameras.first();
        qDebug() << "Using first available camera:" << selectedCamera.deviceName();
    }
    
    try {
        // Create camera
        _camera = new QCamera(selectedCamera, this);
        
        // Set camera to capture mode
        _camera->setCaptureMode(QCamera::CaptureStillImage);
        
        // Create image capture
        _imageCapture = new QCameraImageCapture(_camera, this);
        
        // Set capture settings for better compatibility
        _imageCapture->setBufferFormat(QVideoFrame::Format_RGB32);
        _imageCapture->setCaptureDestination(QCameraImageCapture::CaptureToBuffer);
        
        // Connect capture signals  
        connect(_imageCapture, SIGNAL(imageCaptured(int,QImage)),
                this, SLOT(onImageCaptured(int,QImage)));
        
        // Connect error signals for image capture
        connect(_imageCapture, SIGNAL(error(int,QCameraImageCapture::Error,QString)),
                this, SLOT(onImageCaptureError(int,QCameraImageCapture::Error,QString)));
        
        // Connect error signals
        connect(_camera, SIGNAL(error(QCamera::Error)),
                this, SLOT(onCameraError(QCamera::Error)));
        
        // Connect status change signals
        connect(_camera, SIGNAL(statusChanged(QCamera::Status)),
                this, SLOT(onCameraStatusChanged(QCamera::Status)));
        
        // Start camera
        qDebug() << "Starting camera:" << selectedCamera.deviceName();
        _camera->start();
        
        // Wait longer for camera to initialize (Linux needs more time)
        qDebug() << "Waiting for camera to fully initialize...";
        QThread::msleep(2000);  // Increased wait time
        
        QCamera::Status status = _camera->status();
        QCamera::State state = _camera->state();
        
        qDebug() << "Camera status:" << status << "state:" << state;
        
        // Don't start capturing immediately, wait for Active status
        if (status == QCamera::ActiveStatus && state == QCamera::ActiveState) {
            qDebug() << "✅ Camera is active, starting capture...";
            _isCapturing = true;
            _frameTimer->start(1000 / FRAME_RATE);
            qDebug() << "✅ Video capture started successfully at" << FRAME_RATE << "FPS";
            return true;
        } else {
            // Camera is loading/starting, don't mark as failure yet
            qDebug() << "Camera is initializing, will start capture when ready...";
            // The status change handler will start capture when camera becomes active
            return true;  // Return success, capture will start via status change
        }
        
        QString error = QString("Camera failed to start. Status: %1, State: %2\n"
                               "Switching to DEMO mode...")
                        .arg(status).arg(state);
        qDebug() << error;
        
        // Fallback to demo mode
        _isCapturing = true;
        _frameTimer->start(1000 / FRAME_RATE);
        qDebug() << "✅ Fallback to DEMO video mode";
        return true;
        
    } catch (const std::exception &e) {
        QString error = QString("Exception while starting camera: %1. Using DEMO mode.").arg(e.what());
        qDebug() << error;
        
        // Fallback to demo mode
        _isCapturing = true;
        _frameTimer->start(1000 / FRAME_RATE);
        return true;
    }
}

void VideoCall::stopCapture()
{
    if (!_isCapturing) {
        return;
    }
    
    _frameTimer->stop();
    _isCapturing = false;
    
    if (_camera) {
        _camera->stop();
        _camera->deleteLater();
        _camera = nullptr;
    }
    
    if (_imageCapture) {
        _imageCapture->deleteLater();
        _imageCapture = nullptr;
    }
    
    qDebug() << "📹 Video capture stopped";
}

void VideoCall::onImageCaptured(int id, const QImage &image)
{
    Q_UNUSED(id)
    if (!image.isNull()) {
        _lastFrame = image.scaled(FRAME_SIZE, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        
        // Emit the frame for local display immediately
        QByteArray frameData = compressFrame(_lastFrame);
        if (!frameData.isEmpty()) {
            emit videoFrameReady(frameData);  // This displays the image locally!
            qDebug() << "📹 Frame captured and displayed, size:" << frameData.size();
        }
    } else {
        qDebug() << "⚠️ Captured image is null";
    }
}

void VideoCall::onVideoFrameChanged(const QVideoFrame &frame)
{
    Q_UNUSED(frame)
    // This slot is not used in Qt5 version
}

void VideoCall::sendVideoFrame()
{
    if (!_isCapturing) {
        return;
    }
    
    // Check if we have a real camera
    if (_imageCapture && _socket) {
        // Real camera mode - capture current frame
        _imageCapture->capture();
        
        // Send the last captured frame
        if (!_lastFrame.isNull()) {
            QByteArray frameData = compressFrame(_lastFrame);
            if (!frameData.isEmpty()) {
                sendFrame(frameData);
            }
        }
    } else {
        // DEMO mode - generate simulated video frames
        generateDemoFrame();
    }
}

void VideoCall::generateDemoFrame()
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState) {
        return;
    }
    
    // Create a demo frame with changing colors and text
    static int frameCount = 0;
    frameCount++;
    
    QImage demoFrame(FRAME_SIZE, QImage::Format_RGB888);
    
    // Fill with changing background color
    int r = (frameCount * 3) % 255;
    int g = (frameCount * 5) % 255; 
    int b = (frameCount * 7) % 255;
    demoFrame.fill(QColor(r/3, g/3, b/3));
    
    // Draw text and graphics
    QPainter painter(&demoFrame);
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 20, QFont::Bold));
    
    QString text = QString("DEMO VIDEO\nFrame: %1\nVMware Test Mode").arg(frameCount);
    QRect textRect = demoFrame.rect();
    textRect.adjust(50, 50, -50, -50);
    painter.drawText(textRect, Qt::AlignCenter, text);
    
    // Draw moving circle
    int centerX = FRAME_SIZE.width() / 2;
    int centerY = FRAME_SIZE.height() / 2;
    int radius = 30;
    int offsetX = (int)(radius * cos(frameCount * 0.1));
    int offsetY = (int)(radius * sin(frameCount * 0.1));
    
    painter.setPen(QPen(Qt::yellow, 3));
    painter.setBrush(QBrush(Qt::red, Qt::SolidPattern));
    painter.drawEllipse(centerX + offsetX - 15, centerY + offsetY - 15, 30, 30);
    
    painter.end();
    
    // Compress and send the demo frame
    QByteArray frameData = compressFrame(demoFrame);
    if (!frameData.isEmpty()) {
        sendFrame(frameData);
        // Also emit for local display
        emit videoFrameReady(frameData);
    }
}

void VideoCall::sendFrame(const QByteArray &frameData)
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState) {
        return;
    }
    
    QByteArray packet;
    QDataStream stream(&packet, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    
    // Video message format: [MessageType][FrameSize][FrameData]
    stream << quint32(15); // Video message type
    stream << quint32(frameData.size());
    stream.writeRawData(frameData.constData(), frameData.size());
    
    _socket->write(packet);
}

QByteArray VideoCall::compressFrame(const QImage &image)
{
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    
    // Compress as JPEG
    if (image.save(&buffer, "JPEG", JPEG_QUALITY)) {
        return data;
    }
    
    return QByteArray();
}

void VideoCall::processVideoData(const QByteArray &data)
{
    displayReceivedFrame(data);
}

void VideoCall::displayReceivedFrame(const QByteArray &frameData)
{
    // Emit signal with raw frame data for external handling
    emit videoFrameReady(frameData);
}

void VideoCall::onCameraError(QCamera::Error error)
{
    QString errorString;
    switch (error) {
        case QCamera::NoError:
            return; // No error, nothing to do
        case QCamera::CameraError:
            errorString = "General camera error";
            break;
        case QCamera::InvalidRequestError:
            errorString = "Camera request invalid";
            break;
        case QCamera::ServiceMissingError:
            errorString = "Camera service missing";
            break;
        case QCamera::NotSupportedFeatureError:
            errorString = "Camera feature not supported";
            break;
        default:
            errorString = QString("Unknown camera error: %1").arg(error);
            break;
    }
    
    qDebug() << "❌ Camera Error:" << errorString;
    emit videoError(errorString);
    
    // Stop capturing on error
    if (_isCapturing) {
        stopCapture();
    }
}

void VideoCall::onCameraStatusChanged(QCamera::Status status)
{
    QString statusString;
    switch (status) {
        case QCamera::UnavailableStatus:
            statusString = "Unavailable";
            break;
        case QCamera::UnloadedStatus:
            statusString = "Unloaded";
            break;
        case QCamera::LoadingStatus:
            statusString = "Loading";
            break;
        case QCamera::LoadedStatus:
            statusString = "Loaded";
            break;
        case QCamera::StandbyStatus:
            statusString = "Standby";
            break;
        case QCamera::StartingStatus:
            statusString = "Starting";
            break;
        case QCamera::ActiveStatus:
            statusString = "Active";
            // Only start capturing if we haven't already started
            if (!_isCapturing && _frameTimer && _camera) {
                qDebug() << "✅ Camera became active, starting frame capture...";
                _isCapturing = true;
                _frameTimer->start(1000 / FRAME_RATE);
                
                // Start capturing frames immediately
                QThread::msleep(500);  // Give camera a moment
                if (_imageCapture) {
                    _imageCapture->capture();  // Take first frame
                }
            }
            break;
        default:
            statusString = QString("Unknown (%1)").arg(status);
            break;
    }
    
    qDebug() << "📹 Camera status changed to:" << statusString;
}

void VideoCall::onImageCaptureError(int id, QCameraImageCapture::Error error, const QString &errorString)
{
    Q_UNUSED(id)
    qDebug() << "❌ Image Capture Error:" << error << errorString;
    emit videoError(QString("Image capture failed: %1").arg(errorString));
}