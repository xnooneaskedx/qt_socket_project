#include "audiocall.h"
#include <QDebug>
#include <QDataStream>
#include <QtMath>
#include <QAudioDeviceInfo>

AudioCall::AudioCall(QObject *parent)
    : QObject(parent)
    , _audioInput(nullptr)
    , _audioOutput(nullptr)
    , _socket(nullptr)
    , _inputDevice(nullptr)
    , _outputDevice(nullptr)
    , _audioTimer(new QTimer(this))
    , _isCapturing(false)
    , _isPlaying(false)
    , _inputVolume(1.0)
    , _outputVolume(1.0)
{
    connect(_audioTimer, &QTimer::timeout, this, &AudioCall::sendAudioData);
    _audioTimer->setSingleShot(false);
    
    qDebug() << "AudioCall created";
}

AudioCall::~AudioCall()
{
    stopCapture();
    stopPlayback();
    qDebug() << "AudioCall destroyed";
}

void AudioCall::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

QAudioFormat AudioCall::getAudioFormat()
{
    QAudioFormat format;
    format.setSampleRate(SAMPLE_RATE);
    format.setChannelCount(CHANNELS);
    format.setSampleSize(SAMPLE_SIZE);
    format.setCodec("audio/pcm");
    format.setByteOrder(QAudioFormat::LittleEndian);
    format.setSampleType(QAudioFormat::SignedInt);
    return format;
}

bool AudioCall::startCapture()
{
    if (_isCapturing) {
        qDebug() << "Audio capture already started";
        return true;
    }
    
    QAudioFormat format = getAudioFormat();
    QAudioDeviceInfo inputDeviceInfo = QAudioDeviceInfo::defaultInputDevice();
    
    if (!inputDeviceInfo.isFormatSupported(format)) {
        qDebug() << "Audio format not supported, trying nearest format";
        format = inputDeviceInfo.nearestFormat(format);
    }
    
    _audioInput = new QAudioInput(inputDeviceInfo, format, this);
    _audioInput->setVolume(_inputVolume);
    
    _inputDevice = _audioInput->start();
    
    if (_inputDevice) {
        connect(_inputDevice, &QIODevice::readyRead, this, &AudioCall::readAudioData);
        _isCapturing = true;
        _audioTimer->start(FRAME_INTERVAL);
        qDebug() << "✅ Audio capture started";
        return true;
    }
    
    emit audioError("Failed to start audio capture");
    return false;
}

void AudioCall::stopCapture()
{
    if (!_isCapturing) {
        return;
    }
    
    _audioTimer->stop();
    _isCapturing = false;
    
    if (_audioInput) {
        _audioInput->stop();
        _audioInput->deleteLater();
        _audioInput = nullptr;
    }
    
    _inputDevice = nullptr;
    qDebug() << "🎤 Audio capture stopped";
}

bool AudioCall::startPlayback()
{
    if (_isPlaying) {
        qDebug() << "Audio playback already started";
        return true;
    }
    
    QAudioFormat format = getAudioFormat();
    QAudioDeviceInfo outputDeviceInfo = QAudioDeviceInfo::defaultOutputDevice();
    
    if (!outputDeviceInfo.isFormatSupported(format)) {
        qDebug() << "Audio format not supported, trying nearest format";
        format = outputDeviceInfo.nearestFormat(format);
    }
    
    _audioOutput = new QAudioOutput(outputDeviceInfo, format, this);
    _audioOutput->setVolume(_outputVolume);
    
    _outputDevice = _audioOutput->start();
    
    if (_outputDevice) {
        _isPlaying = true;
        qDebug() << "✅ Audio playback started";
        return true;
    }
    
    emit audioError("Failed to start audio playback");
    return false;
}

void AudioCall::stopPlayback()
{
    if (!_isPlaying) {
        return;
    }
    
    _isPlaying = false;
    
    if (_audioOutput) {
        _audioOutput->stop();
        _audioOutput->deleteLater();
        _audioOutput = nullptr;
    }
    
    _outputDevice = nullptr;
    qDebug() << "🔊 Audio playback stopped";
}

void AudioCall::readAudioData()
{
    if (!_inputDevice || !_isCapturing) {
        return;
    }
    
    QByteArray data = _inputDevice->readAll();
    if (!data.isEmpty()) {
        _audioBuffer.append(data);
        
        // Calculate and emit audio level
        qreal level = calculateAudioLevel(data);
        emit audioLevelChanged(level);
    }
}

void AudioCall::sendAudioData()
{
    if (_audioBuffer.isEmpty() || !_socket) {
        return;
    }
    
    // Send audio data in chunks
    int chunkSize = BUFFER_SIZE;
    if (_audioBuffer.size() >= chunkSize) {
        QByteArray audioChunk = _audioBuffer.left(chunkSize);
        _audioBuffer.remove(0, chunkSize);
        
        sendAudioFrame(audioChunk);
    }
}

void AudioCall::sendAudioFrame(const QByteArray &audioData)
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState) {
        return;
    }
    
    QByteArray packet;
    QDataStream stream(&packet, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    
    // Audio message format: [MessageType][AudioSize][AudioData]
    stream << quint32(16); // Audio message type
    stream << quint32(audioData.size());
    stream.writeRawData(audioData.constData(), audioData.size());
    
    _socket->write(packet);
}

void AudioCall::processAudioData(const QByteArray &data)
{
    playReceivedAudio(data);
}

void AudioCall::playReceivedAudio(const QByteArray &audioData)
{
    if (!_outputDevice || !_isPlaying || audioData.isEmpty()) {
        return;
    }
    
    _outputDevice->write(audioData);
}

void AudioCall::setInputVolume(qreal volume)
{
    _inputVolume = qBound(0.0, volume, 1.0);
    if (_audioInput) {
        _audioInput->setVolume(_inputVolume);
    }
}

void AudioCall::setOutputVolume(qreal volume)
{
    _outputVolume = qBound(0.0, volume, 1.0);
    if (_audioOutput) {
        _audioOutput->setVolume(_outputVolume);
    }
}

qreal AudioCall::calculateAudioLevel(const QByteArray &data)
{
    if (data.isEmpty()) {
        return 0.0;
    }
    
    const qint16 *samples = reinterpret_cast<const qint16*>(data.constData());
    int sampleCount = data.size() / sizeof(qint16);
    
    qreal sum = 0.0;
    for (int i = 0; i < sampleCount; ++i) {
        sum += qAbs(samples[i]);
    }
    
    qreal average = sum / sampleCount;
    return qMin(average / 32768.0, 1.0); // Normalize to 0.0-1.0
}