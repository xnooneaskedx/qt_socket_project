#ifndef VIDEOCALL_H
#define VIDEOCALL_H

#include <QObject>
#include <QTcpSocket>
#include <QCamera>
#include <QVideoFrame>
#include <QCameraImageCapture>
#include <QCameraInfo>
#include <QTimer>
#include <QBuffer>

class VideoCall : public QObject
{
    Q_OBJECT

public:
    explicit VideoCall(QObject *parent = nullptr);
    ~VideoCall();
    
    void setSocket(QTcpSocket *socket);
    bool startCapture();
    void stopCapture();
    void setDisplayWidget(void *displayWidget);
    void processVideoData(const QByteArray &data);

signals:
    void videoFrameReady(const QByteArray &frameData);
    void videoError(const QString &error);

private slots:
    void onVideoFrameChanged(const QVideoFrame &frame);
    void sendVideoFrame();
    void onImageCaptured(int id, const QImage &image);
    void onCameraError(QCamera::Error error);
    void onCameraStatusChanged(QCamera::Status status);
    void onImageCaptureError(int id, QCameraImageCapture::Error error, const QString &errorString);

private:
    void sendFrame(const QByteArray &frameData);
    QByteArray compressFrame(const QImage &image);
    void displayReceivedFrame(const QByteArray &frameData);
    void generateDemoFrame();  // New method for demo frames
    
    QCamera *_camera;
    QCameraImageCapture *_imageCapture;
    QTcpSocket *_socket;
    QTimer *_frameTimer;
    void *_displayWidget;
    
    QImage _lastFrame;
    bool _isCapturing;
    
    static const int FRAME_RATE = 15; // 15 FPS
    static const int JPEG_QUALITY = 60; // Compression quality
    static const QSize FRAME_SIZE; // 640x480
};

#endif // VIDEOCALL_H