#ifndef AUDIOCALL_H
#define AUDIOCALL_H

#include <QObject>
#include <QTcpSocket>
#include <QAudioInput>
#include <QAudioOutput>
#include <QAudioDeviceInfo>
#include <QIODevice>
#include <QBuffer>
#include <QTimer>

class AudioCall : public QObject
{
    Q_OBJECT

public:
    explicit AudioCall(QObject *parent = nullptr);
    ~AudioCall();
    
    void setSocket(QTcpSocket *socket);
    bool startCapture();
    void stopCapture();
    bool startPlayback();
    void stopPlayback();
    void processAudioData(const QByteArray &data);
    
    void setInputVolume(qreal volume);  // 0.0 to 1.0
    void setOutputVolume(qreal volume); // 0.0 to 1.0

signals:
    void audioError(const QString &error);
    void audioLevelChanged(qreal level);

private slots:
    void readAudioData();
    void sendAudioData();

private:
    void sendAudioFrame(const QByteArray &audioData);
    void playReceivedAudio(const QByteArray &audioData);
    QAudioFormat getAudioFormat();
    qreal calculateAudioLevel(const QByteArray &data);
    
    QAudioInput *_audioInput;
    QAudioOutput *_audioOutput;
    QTcpSocket *_socket;
    
    QIODevice *_inputDevice;
    QIODevice *_outputDevice;
    
    QByteArray _audioBuffer;
    QTimer *_audioTimer;
    
    bool _isCapturing;
    bool _isPlaying;
    
    qreal _inputVolume;
    qreal _outputVolume;
    
    static const int SAMPLE_RATE = 16000;     // 16 kHz
    static const int CHANNELS = 1;            // Mono
    static const int SAMPLE_SIZE = 16;        // 16-bit
    static const int BUFFER_SIZE = 1024;      // Buffer size in bytes
    static const int FRAME_INTERVAL = 50;    // 50ms frames
};

#endif // AUDIOCALL_H