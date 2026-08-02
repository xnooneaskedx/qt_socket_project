#ifndef FILETRANSFER_H
#define FILETRANSFER_H

#include <QObject>
#include <QTcpSocket>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QCryptographicHash>
#include <QDir>
#include <QMimeDatabase>

class FileTransfer : public QObject
{
    Q_OBJECT

public:
    explicit FileTransfer(QObject *parent = nullptr);
    ~FileTransfer();
    
    // Sender functions
    void setSocket(QTcpSocket *socket);
    bool sendFile(const QString &filePath);
    void cancelTransfer();
    
    // Receiver functions
    void processFileData(const QByteArray &data);
    void setDownloadDirectory(const QString &dir);

signals:
    void fileTransferStarted(const QString &fileName, qint64 fileSize);
    void fileTransferProgress(qint64 bytesTransferred, qint64 totalBytes);
    void fileTransferCompleted(const QString &filePath);
    void fileTransferError(const QString &error);
    void fileReceived(const QString &filePath);

private slots:
    void sendNextChunk();

private:
    enum TransferState {
        Idle,
        SendingHeader,
        SendingData,
        ReceivingHeader,
        ReceivingData
    };
    
    struct FileHeader {
        QString fileName;
        qint64 fileSize;
        QString mimeType;
        QByteArray checksum;
    };
    
    void sendFileHeader(const FileHeader &header);
    void sendFileData();
    bool parseFileHeader(const QByteArray &data, FileHeader &header);
    void resetTransfer();
    QString generateSafeFileName(const QString &originalName);
    
    QTcpSocket *_socket;
    QFile *_currentFile;
    FileHeader _currentHeader;
    
    TransferState _state;
    qint64 _bytesTransferred;
    qint64 _totalBytes;
    qint64 _expectedHeaderSize;
    QByteArray _headerBuffer;
    QByteArray _receiveBuffer;
    
    QString _downloadDirectory;
    QTimer *_transferTimer;
    
    static const int CHUNK_SIZE = 8192; // 8KB chunks
    static const int TRANSFER_TIMEOUT = 30000; // 30 seconds
};

#endif // FILETRANSFER_H