#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QGroupBox>
#include <QMessageBox>
#include <QTabWidget>
#include <QComboBox>
#include <QSpinBox>
#include <QListWidget>
#include <QProgressBar>
#include <QFileDialog>
#include <QTableWidget>
#include <QSplitter>
#include <QScrollArea>
#include <QStatusBar>
#include <QHeaderView>
#include <QStackedWidget>
#include <QResizeEvent>

#include "tcpclient.h"
#include "userauthentication.h"
#include "sessionmanager.h"
#include "ticketsystem.h"
#include "filetransfer.h"
#include "videocall.h"
#include "audiocall.h"
#include "annotationcollaboration.h"

class ClientWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientWindow(const QString &clientName = "Client", QWidget *parent = nullptr);
    ~ClientWindow();

private slots:
    // Connection
    void connectToServer();
    void disconnectFromServer();
    void onConnected();
    void onDisconnected();
    
    // Authentication
    void loginUser();
    void onAuthenticationSuccess();
    void onAuthenticationFailed();
    
    // Chat
    void sendMessage();
    void onMessageReceived(const QString &message);
    
    // Support Requests
    void createSupportRequest();
    void refreshRequests();
    void onSupportRequestCreated(const QString &requestId);
    
    // Tickets
    void createTicket();
    void refreshTickets();
    void onTicketCreated(const QString &ticketId);
    
    // File Transfer
    void selectFile();
    void sendFile();
    void onFileTransferProgress(qint64 bytes, qint64 total);
    void onFileTransferCompleted(const QString &fileName);
    
    // Multimedia
    void startVideoCall();
    void stopVideoCall();
    void startAudioCall();
    void stopAudioCall();
    void onVideoFrameReady(const QByteArray &frameData);
    void onVideoError(const QString &error);
    
    // Annotations
    void createAnnotation();
    void clearAnnotations();

private:
    void setupUI();
    void createLoginPage();     // 创建登录页面
    void createMainPage();      // 创建主功能页面
    void setupChatTab();
    void setupSupportTab();
    void setupTicketTab();
    void setupFileTransferTab();
    void setupMultimediaTab();
    void setupAnnotationTab();
    
    void updateConnectionStatus(bool connected);
    void updateAuthenticationStatus(bool authenticated);
    void showStatusMessage(const QString &message, int timeout = 5000);
    
protected:
    void resizeEvent(QResizeEvent *event) override;
    
    // Main UI Components
    QStackedWidget *_stackedWidget;  // 管理登录页面和主页面
    QWidget *_loginPage;             // 登录页面
    QWidget *_mainPage;              // 主功能页面
    QWidget *_centralWidget;
    QTabWidget *_mainTabWidget;
    QStatusBar *_statusBar;
    QLabel *_statusLabel;
    QLabel *_authStatusLabel;
    
    // Login Page Components (在登录页面中使用)
    QLineEdit *_hostEdit;
    QLineEdit *_portEdit;
    QPushButton *_connectButton;
    QPushButton *_disconnectButton;
    QLineEdit *_usernameEdit;
    QLineEdit *_passwordEdit;
    QComboBox *_roleComboBox;
    QPushButton *_loginButton;
    QWidget *_loginFormWidget;  // 添加登录表单引用以便响应式调整
    
    // Chat Tab
    QWidget *_chatTab;
    QTextEdit *_chatDisplay;
    QLineEdit *_messageEdit;
    QPushButton *_sendButton;         // 旧的按钮名
    QPushButton *_sendMessageButton;  // 新的按钮名
    QListWidget *_onlineUsersList;
    
    // Support Request Tab
    QWidget *_supportTab;
    QLineEdit *_supportTitleEdit;
    QTextEdit *_supportDescEdit;
    QComboBox *_supportTypeCombo;
    QComboBox *_urgencyCombo;
    QLineEdit *_equipmentIdEdit;
    QLineEdit *_locationEdit;
    QPushButton *_createRequestButton;
    QTableWidget *_requestsTable;
    QPushButton *_refreshRequestsButton;
    
    // Ticket Tab  
    QWidget *_ticketTab;
    QLineEdit *_ticketTitleEdit;
    QTextEdit *_ticketDescEdit;
    QComboBox *_categoryCombo;
    QComboBox *_priorityCombo;
    QLineEdit *_assigneeEdit;
    QPushButton *_createTicketButton;
    QTableWidget *_ticketsTable;
    QPushButton *_refreshTicketsButton;
    
    // File Transfer Tab
    QWidget *_fileTab;
    QLineEdit *_filePathEdit;
    QPushButton *_browseFileButton;
    QPushButton *_sendFileButton;
    QProgressBar *_fileProgressBar;
    QListWidget *_fileHistoryList;
    QLabel *_fileStatusLabel;
    
    // Multimedia Tab
    QWidget *_multimediaTab;
    QPushButton *_startVideoButton;
    QPushButton *_stopVideoButton;
    QPushButton *_startAudioButton;
    QPushButton *_stopAudioButton;
    QLabel *_videoDisplayLabel;
    QProgressBar *_audioLevelBar;
    QLabel *_multimediaStatusLabel;
    
    // Annotation Tab
    QWidget *_annotationTab;
    QComboBox *_annotationTypeCombo;
    QComboBox *_annotationColorCombo;
    QSpinBox *_annotationThicknessSpin;
    QPushButton *_createAnnotationButton;
    QPushButton *_clearAnnotationsButton;
    QListWidget *_annotationsList;
    
    // Core components
    TcpClient *_tcpClient;
    UserAuthentication *_userAuth;
    SessionManager *_sessionManager;
    TicketSystem *_ticketSystem;
    FileTransfer *_fileTransfer;
    VideoCall *_videoCall;
    AudioCall *_audioCall;
    AnnotationCollaboration *_annotation;
    
    // State
    QString _clientName;
    bool _isConnected;
    bool _isAuthenticated;
    UserAuthentication::UserRole _currentRole;
};

#endif // CLIENTWINDOW_H