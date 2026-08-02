#include "filetransfer.h"
#include <QDebug>
#include <QDataStream>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>

FileTransfer::FileTransfer(QObject *parent)
    : QObject(parent)
    , _socket(nullptr)
    , _currentFile(nullptr)
    , _state(Idle)
    , _bytesTransferred(0)
    , _totalBytes(0)
    , _expectedHeaderSize(0)
    , _transferTimer(new QTimer(this))
{
    _downloadDirectory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (_downloadDirectory.isEmpty()) {
        _downloadDirectory = QDir::homePath() + "/Downloads";
    }
    
    // Ensure download directory exists
    QDir().mkpath(_downloadDirectory);
    
    _transferTimer->setSingleShot(true);
    connect(_transferTimer, &QTimer::timeout, this, &FileTransfer::sendNextChunk);
    
    qDebug() << "FileTransfer created, download directory:" << _downloadDirectory;
}

FileTransfer::~FileTransfer()
{
    cancelTransfer();
    qDebug() << "FileTransfer destroyed";
}

void FileTransfer::setSocket(QTcpSocket *socket)
{
    _socket = socket;
}

void FileTransfer::setDownloadDirectory(const QString &dir)
{
    _downloadDirectory = dir;
    QDir().mkpath(_downloadDirectory);
}

bool FileTransfer::sendFile(const QString &filePath)
{
    if (!_socket || _socket->state() != QTcpSocket::ConnectedState) {
        emit fileTransferError("Socket not connected");
        return false;
    }
    
    if (_state != Idle) {
        emit fileTransferError("Transfer already in progress");
        return false;
    }
    
    QFileInfo fileInfo(filePath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        emit fileTransferError("File does not exist or is not a regular file");
        return false;
    }
    
    _currentFile = new QFile(filePath, this);
    if (!_currentFile->open(QIODevice::ReadOnly)) {
        emit fileTransferError("Cannot open file for reading: " + _currentFile->errorString());
        delete _currentFile;
        _currentFile = nullptr;
        return false;
    }
    
    // Prepare file header
    _currentHeader.fileName = fileInfo.fileName();
    _currentHeader.fileSize = fileInfo.size();
    
    // Determine MIME type
    QMimeDatabase mimeDb;
    QMimeType mimeType = mimeDb.mimeTypeForFile(filePath);
    _currentHeader.mimeType = mimeType.name();
    
    // Calculate checksum
    _currentFile->seek(0);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(_currentFile);
    _currentHeader.checksum = hash.result();
    _currentFile->seek(0);
    
    _totalBytes = _currentHeader.fileSize;
    _bytesTransferred = 0;
    _state = SendingHeader;
    
    sendFileHeader(_currentHeader);
    emit fileTransferStarted(_currentHeader.fileName, _currentHeader.fileSize);
    
    qDebug() << "Started sending file:" << _currentHeader.fileName << "Size:" << _currentHeader.fileSize;
    return true;
}

void FileTransfer::sendFileHeader(const FileHeader &header)
{
    QJsonObject headerObj;
    headerObj["fileName"] = header.fileName;
    headerObj["fileSize"] = header.fileSize;
    headerObj["mimeType"] = header.mimeType;
    headerObj["checksum"] = QString::fromLatin1(header.checksum.toBase64());
    
    QJsonDocument doc(headerObj);
    QByteArray headerData = doc.toJson(QJsonDocument::Compact);
    
    QByteArray packet;
    QDataStream stream(&packet, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << quint32(0); // Placeholder for size
    stream << quint8(4);  // File transfer header message type
    stream << headerData;
    
    // Update size
    stream.device()->seek(0);
    stream << quint32(packet.size() - sizeof(quint32));
    
    _socket->write(packet);
    
    _state = SendingData;
    _transferTimer->start(10); // Start sending data after small delay
}

void FileTransfer::sendNextChunk()
{
    if (!_currentFile || _state != SendingData) return;
    
    QByteArray chunk = _currentFile->read(CHUNK_SIZE);
    if (chunk.isEmpty()) {
        // Transfer completed
        _currentFile->close();
        delete _currentFile;
        _currentFile = nullptr;
        
        emit fileTransferCompleted(_currentHeader.fileName);
        resetTransfer();
        qDebug() << "File transfer completed:" << _currentHeader.fileName;
        return;
    }
    
    // Send data chunk
    QByteArray packet;
    QDataStream stream(&packet, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_5_12);
    stream << quint32(0); // Placeholder for size
    stream << quint8(5);  // File data message type
    stream << chunk;
    
    // Update size
    stream.device()->seek(0);
    stream << quint32(packet.size() - sizeof(quint32));
    
    _socket->write(packet);
    
    _bytesTransferred += chunk.size();
    emit fileTransferProgress(_bytesTransferred, _totalBytes);
    
    // Schedule next chunk
    _transferTimer->start(10);
}

void FileTransfer::processFileData(const QByteArray &data)
{
    if (data.size() < 1) return;
    
    quint8 messageType = static_cast<quint8>(data.at(0));
    QByteArray payload = data.mid(1);
    
    if (messageType == 4) { // File header
        FileHeader header;
        if (parseFileHeader(payload, header)) {
            _currentHeader = header;
            _totalBytes = header.fileSize;
            _bytesTransferred = 0;
            _state = ReceivingData;
            
            QString filePath = _downloadDirectory + "/" + generateSafeFileName(header.fileName);
            _currentFile = new QFile(filePath, this);
            
            if (_currentFile->open(QIODevice::WriteOnly)) {
                emit fileTransferStarted(header.fileName, header.fileSize);
                qDebug() << "Started receiving file:" << header.fileName << "Size:" << header.fileSize;
            } else {
                emit fileTransferError("Cannot create file: " + _currentFile->errorString());
                delete _currentFile;
                _currentFile = nullptr;
                resetTransfer();
            }
        }
    } else if (messageType == 5 && _state == ReceivingData) { // File data
        if (_currentFile) {
            _currentFile->write(payload);
            _bytesTransferred += payload.size();
            emit fileTransferProgress(_bytesTransferred, _totalBytes);
            
            if (_bytesTransferred >= _totalBytes) {
                // Transfer completed
                _currentFile->close();
                QString filePath = _currentFile->fileName();
                delete _currentFile;
                _currentFile = nullptr;
                
                emit fileTransferCompleted(_currentHeader.fileName);
                emit fileReceived(filePath);
                resetTransfer();
                qDebug() << "File received:" << filePath;
            }
        }
    }
}

bool FileTransfer::parseFileHeader(const QByteArray &data, FileHeader &header)
{
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        qDebug() << "JSON parse error:" << error.errorString();
        return false;
    }
    
    QJsonObject obj = doc.object();
    header.fileName = obj["fileName"].toString();
    header.fileSize = obj["fileSize"].toVariant().toLongLong();
    header.mimeType = obj["mimeType"].toString();
    header.checksum = QByteArray::fromBase64(obj["checksum"].toString().toLatin1());
    
    return !header.fileName.isEmpty() && header.fileSize > 0;
}

void FileTransfer::cancelTransfer()
{
    _transferTimer->stop();
    
    if (_currentFile) {
        _currentFile->close();
        delete _currentFile;
        _currentFile = nullptr;
    }
    
    resetTransfer();
}

void FileTransfer::resetTransfer()
{
    _state = Idle;
    _bytesTransferred = 0;
    _totalBytes = 0;
    _headerBuffer.clear();
    _receiveBuffer.clear();
}

QString FileTransfer::generateSafeFileName(const QString &originalName)
{
    QString safeName = originalName;
    safeName.replace(QRegExp("[<>:\"/\\|?*]"), "_");
    
    // Check for existing file and add number suffix if needed
    QFileInfo fileInfo(_downloadDirectory + "/" + safeName);
    if (fileInfo.exists()) {
        QString baseName = fileInfo.baseName();
        QString extension = fileInfo.suffix();
        int counter = 1;
        
        while (fileInfo.exists()) {
            safeName = QString("%1_%2.%3").arg(baseName).arg(counter).arg(extension);
            fileInfo.setFile(_downloadDirectory + "/" + safeName);
            counter++;
        }
    }
    
    return safeName;
}