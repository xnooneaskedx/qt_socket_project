#include "clientwindow.h"
#include <QDebug>
#include <QDateTime>
#include <QFileInfo>
#include <QHeaderView>
#include <QApplication>

ClientWindow::ClientWindow(const QString &clientName, QWidget *parent)
    : QMainWindow(parent)
    , _clientName(clientName)
    , _isConnected(false)
    , _isAuthenticated(false)
    , _currentRole(UserAuthentication::FieldWorker)
{
    // Initialize core components
    _tcpClient = new TcpClient(this);
    _userAuth = new UserAuthentication(this);
    _sessionManager = new SessionManager(this);
    _ticketSystem = new TicketSystem(this);
    _fileTransfer = new FileTransfer(this);
    _videoCall = new VideoCall(this);
    _audioCall = new AudioCall(this);
    _annotation = new AnnotationCollaboration(this);
    
    setupUI();
    
    // Connect core signals
    connect(_tcpClient, SIGNAL(connected()), this, SLOT(onConnected()));
    connect(_tcpClient, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
    connect(_tcpClient, SIGNAL(newMessage(QString)), this, SLOT(onMessageReceived(QString)));
    
    connect(_userAuth, SIGNAL(authenticationSuccessful()), 
            this, SLOT(onAuthenticationSuccess()));
    connect(_userAuth, SIGNAL(authenticationFailed()),
            this, SLOT(onAuthenticationFailed()));
    
    connect(_sessionManager, SIGNAL(supportRequestCreated(QString)),
            this, SLOT(onSupportRequestCreated(QString)));
    connect(_ticketSystem, SIGNAL(ticketCreated(QString)),
            this, SLOT(onTicketCreated(QString)));
    
    connect(_fileTransfer, SIGNAL(fileTransferProgress(qint64,qint64)),
            this, SLOT(onFileTransferProgress(qint64,qint64)));
    connect(_fileTransfer, SIGNAL(fileTransferCompleted(QString)),
            this, SLOT(onFileTransferCompleted(QString)));
    
    connect(_videoCall, SIGNAL(videoFrameReady(QByteArray)),
            this, SLOT(onVideoFrameReady(QByteArray)));
    connect(_videoCall, SIGNAL(videoError(QString)),
            this, SLOT(onVideoError(QString)));
    
    setWindowTitle(_clientName + " - Industrial Remote Expert Support System");
    resize(1000, 700);
    
    // Prevent application from quitting when window closes
    setAttribute(Qt::WA_QuitOnClose, true);
    setAttribute(Qt::WA_DeleteOnClose, false);
    
    showStatusMessage("Ready to connect to server", 3000);
    qDebug() << "ClientWindow created for:" << _clientName;
}

ClientWindow::~ClientWindow()
{
    if (_isConnected) {
        _tcpClient->disconnectFromServer();
    }
}

void ClientWindow::setupUI()
{
    // 创建层叠窗口部件作为中心部件
    _stackedWidget = new QStackedWidget(this);
    setCentralWidget(_stackedWidget);
    
    // 创建登录页面
    createLoginPage();
    
    // 创建主功能页面
    createMainPage();
    
    // 添加页面到层叠窗口
    _stackedWidget->addWidget(_loginPage);      // 页面 0: 登录页面
    _stackedWidget->addWidget(_mainPage);       // 页面 1: 主功能页面
    
    // 默认显示登录页面
    _stackedWidget->setCurrentIndex(0);
    
    // Status bar
    _statusBar = statusBar();
    _statusLabel = new QLabel("Disconnected");
    _authStatusLabel = new QLabel("Not authenticated");
    _statusBar->addWidget(new QLabel("Connection:"));
    _statusBar->addWidget(_statusLabel);
    _statusBar->addPermanentWidget(new QLabel("Auth:"));
    _statusBar->addPermanentWidget(_authStatusLabel);
}

void ClientWindow::createLoginPage()
{
    _loginPage = new QWidget();
    QVBoxLayout *loginLayout = new QVBoxLayout(_loginPage);
    loginLayout->setContentsMargins(20, 20, 20, 20);
    loginLayout->setSpacing(20);
    
    // 添加顶部弹性空间
    loginLayout->addStretch(1);
    
    // 标题
    QLabel *titleLabel = new QLabel("🏭 Industrial Remote Expert Support System");
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-size: 28px; font-weight: bold; color: #2E86AB; margin: 20px; padding: 10px;");
    titleLabel->setWordWrap(true);
    loginLayout->addWidget(titleLabel);
    
    // 创建水平居中容器
    QHBoxLayout *centerLayout = new QHBoxLayout();
    centerLayout->addStretch(1); // 左侧弹性空间
    
    // 登录表单容器 - 使用更灵活的响应式设计
    _loginFormWidget = new QWidget();
    _loginFormWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    // 设置相对于父窗口的百分比宽度，同时保持最小和最大宽度限制
    _loginFormWidget->setMinimumWidth(350);
    _loginFormWidget->setMaximumWidth(600);
    _loginFormWidget->setStyleSheet(
        "QWidget { "
        "background-color: #ffffff; "
        "border: 2px solid #dee2e6; "
        "border-radius: 12px; "
        "padding: 25px; "
        "margin: 10px; "
        "} "
        "QGroupBox { "
        "font-weight: bold; "
        "padding-top: 10px; "
        "} "
        "QLineEdit { "
        "padding: 8px; "
        "border: 1px solid #ced4da; "
        "border-radius: 4px; "
        "font-size: 14px; "
        "} "
        "QLineEdit:focus { "
        "border-color: #2E86AB; "
        "outline: none; "
        "} "
    );
    QVBoxLayout *formLayout = new QVBoxLayout(_loginFormWidget);
    formLayout->setSpacing(15);
    
    // 服务器连接组
    QGroupBox *serverGroup = new QGroupBox("🔌 Server Connection");
    QVBoxLayout *serverLayout = new QVBoxLayout(serverGroup);
    serverLayout->setSpacing(10);
    
    QHBoxLayout *hostLayout = new QHBoxLayout();
    QLabel *hostLabel = new QLabel("Host:");
    hostLabel->setMinimumWidth(80);
    hostLayout->addWidget(hostLabel);
    _hostEdit = new QLineEdit("localhost");
    hostLayout->addWidget(_hostEdit);
    
    QHBoxLayout *portLayout = new QHBoxLayout();
    QLabel *portLabel = new QLabel("Port:");
    portLabel->setMinimumWidth(80);
    portLayout->addWidget(portLabel);
    _portEdit = new QLineEdit("9000");
    _portEdit->setMaximumWidth(100);
    portLayout->addWidget(_portEdit);
    portLayout->addStretch();
    
    serverLayout->addLayout(hostLayout);
    serverLayout->addLayout(portLayout);
    
    QHBoxLayout *connectLayout = new QHBoxLayout();
    _connectButton = new QPushButton("🔌 Connect to Server");
    _connectButton->setStyleSheet("QPushButton { background-color: #007bff; color: white; padding: 8px 16px; border-radius: 4px; font-weight: bold; } QPushButton:hover { background-color: #0056b3; }");
    _disconnectButton = new QPushButton("❌ Disconnect");
    _disconnectButton->setEnabled(false);
    _disconnectButton->setStyleSheet("QPushButton { background-color: #dc3545; color: white; padding: 8px 16px; border-radius: 4px; } QPushButton:disabled { background-color: #6c757d; }");
    connectLayout->addWidget(_connectButton);
    connectLayout->addWidget(_disconnectButton);
    serverLayout->addLayout(connectLayout);
    
    // 用户认证组
    QGroupBox *authGroup = new QGroupBox("👤 User Authentication");
    QVBoxLayout *authLayout = new QVBoxLayout(authGroup);
    authLayout->setSpacing(10);
    
    QHBoxLayout *usernameLayout = new QHBoxLayout();
    QLabel *userLabel = new QLabel("Username:");
    userLabel->setMinimumWidth(80);
    usernameLayout->addWidget(userLabel);
    _usernameEdit = new QLineEdit();
    _usernameEdit->setPlaceholderText("Enter username (e.g., worker)");
    usernameLayout->addWidget(_usernameEdit);
    authLayout->addLayout(usernameLayout);
    
    QHBoxLayout *passwordLayout = new QHBoxLayout();
    QLabel *passLabel = new QLabel("Password:");
    passLabel->setMinimumWidth(80);
    passwordLayout->addWidget(passLabel);
    _passwordEdit = new QLineEdit();
    _passwordEdit->setEchoMode(QLineEdit::Password);
    _passwordEdit->setPlaceholderText("Enter password (e.g., 1234)");
    passwordLayout->addWidget(_passwordEdit);
    authLayout->addLayout(passwordLayout);
    
    QHBoxLayout *roleLayout = new QHBoxLayout();
    QLabel *roleLabel = new QLabel("Role:");
    roleLabel->setMinimumWidth(80);
    roleLayout->addWidget(roleLabel);
    _roleComboBox = new QComboBox();
    _roleComboBox->addItems({"Field Worker", "Remote Expert", "Administrator"});
    _roleComboBox->setStyleSheet("QComboBox { padding: 6px; border: 1px solid #ced4da; border-radius: 4px; }");
    roleLayout->addWidget(_roleComboBox);
    authLayout->addLayout(roleLayout);
    
    _loginButton = new QPushButton("🔐 Login");
    _loginButton->setEnabled(false);
    _loginButton->setMinimumHeight(40);
    _loginButton->setStyleSheet(
        "QPushButton { "
        "background-color: #28a745; "
        "color: white; "
        "font-weight: bold; "
        "font-size: 16px; "
        "padding: 10px; "
        "border-radius: 6px; "
        "border: none; "
        "} "
        "QPushButton:hover { "
        "background-color: #218838; "
        "} "
        "QPushButton:disabled { "
        "background-color: #6c757d; "
        "} "
    );
    authLayout->addWidget(_loginButton);
    
    // 提示信息
    QLabel *hintLabel = new QLabel("💡 Test credentials: worker/1234, expert/1234, admin/1234");
    hintLabel->setStyleSheet("color: #6c757d; font-style: italic; margin-top: 15px; padding: 10px; background-color: #f8f9fa; border-radius: 4px;");
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setWordWrap(true);
    
    // 组装表单
    formLayout->addWidget(serverGroup);
    formLayout->addWidget(authGroup);
    formLayout->addWidget(hintLabel);
    
    // 添加表单到居中布局
    centerLayout->addWidget(_loginFormWidget);
    centerLayout->addStretch(1); // 右侧弹性空间
    
    // 添加到主布局
    loginLayout->addLayout(centerLayout);
    loginLayout->addStretch(2); // 底部弹性空间，比顶部大一点
    
    // 连接信号
    connect(_connectButton, SIGNAL(clicked()), this, SLOT(connectToServer()));
    connect(_disconnectButton, SIGNAL(clicked()), this, SLOT(disconnectFromServer()));
    connect(_loginButton, SIGNAL(clicked()), this, SLOT(loginUser()));
}

void ClientWindow::createMainPage()
{
    _mainPage = new QWidget();
    QVBoxLayout *mainLayout = new QVBoxLayout(_mainPage);
    
    // 主标签页
    _mainTabWidget = new QTabWidget();
    mainLayout->addWidget(_mainTabWidget);
    
    // 设置所有功能标签页
    setupChatTab();
    setupSupportTab();
    setupTicketTab();
    setupFileTransferTab();
    setupMultimediaTab();
    setupAnnotationTab();
    
    // 添加所有标签页到主标签控件
    _mainTabWidget->addTab(_chatTab, "💬 Chat");
    _mainTabWidget->addTab(_supportTab, "🎫 Support");
    _mainTabWidget->addTab(_ticketTab, "📋 Tickets");
    _mainTabWidget->addTab(_fileTab, "📁 Files");
    _mainTabWidget->addTab(_multimediaTab, "📹 Media");
    _mainTabWidget->addTab(_annotationTab, "✏️ Annotations");
}

// 原有的标签页设置方法保持不变，但移除 setupConnectionTab
void ClientWindow::setupChatTab()
{
    _chatTab = new QWidget();
    QHBoxLayout *layout = new QHBoxLayout(_chatTab);
    
    // Chat area
    QWidget *chatWidget = new QWidget();
    QVBoxLayout *chatLayout = new QVBoxLayout(chatWidget);
    
    _chatDisplay = new QTextEdit();
    _chatDisplay->setReadOnly(true);
    _chatDisplay->setHtml("<p><b>💬 Industrial Support Chat</b></p><p>Welcome to the chat system!</p>");
    chatLayout->addWidget(_chatDisplay);
    
    QHBoxLayout *messageLayout = new QHBoxLayout();
    _messageEdit = new QLineEdit();
    _messageEdit->setPlaceholderText("Type your message here...");
    _messageEdit->setEnabled(true);
    _sendMessageButton = new QPushButton("📤 Send");
    messageLayout->addWidget(_messageEdit);
    messageLayout->addWidget(_sendMessageButton);
    chatLayout->addLayout(messageLayout);
    
    // Online users list
    QWidget *usersWidget = new QWidget();
    usersWidget->setMaximumWidth(200);
    QVBoxLayout *usersLayout = new QVBoxLayout(usersWidget);
    usersLayout->addWidget(new QLabel("👥 Online Users"));
    _onlineUsersList = new QListWidget();
    usersLayout->addWidget(_onlineUsersList);
    
    layout->addWidget(chatWidget, 3);
    layout->addWidget(usersWidget, 1);
    
    connect(_sendMessageButton, SIGNAL(clicked()), this, SLOT(sendMessage()));
    connect(_messageEdit, SIGNAL(returnPressed()), this, SLOT(sendMessage()));
}

void ClientWindow::setupSupportTab()
{
    _supportTab = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(_supportTab);
    
    // Create request group
    QGroupBox *createGroup = new QGroupBox("🎫 Create Support Request");
    QVBoxLayout *createLayout = new QVBoxLayout(createGroup);
    
    QHBoxLayout *titleLayout = new QHBoxLayout();
    titleLayout->addWidget(new QLabel("Title:"));
    _supportTitleEdit = new QLineEdit("Hydraulic Press Malfunction");
    titleLayout->addWidget(_supportTitleEdit);
    createLayout->addLayout(titleLayout);
    
    createLayout->addWidget(new QLabel("Description:"));
    _supportDescEdit = new QTextEdit("Production line 2 hydraulic press shows error code E401. Machine stopped working suddenly during operation. Urgent assistance needed.");
    _supportDescEdit->setMaximumHeight(100);
    createLayout->addWidget(_supportDescEdit);
    
    QHBoxLayout *detailsLayout = new QHBoxLayout();
    detailsLayout->addWidget(new QLabel("Type:"));
    _supportTypeCombo = new QComboBox();
    _supportTypeCombo->addItems({"Technical Issue", "Training Request", "Maintenance", "Emergency"});
    detailsLayout->addWidget(_supportTypeCombo);
    
    detailsLayout->addWidget(new QLabel("Urgency:"));
    _urgencyCombo = new QComboBox();
    _urgencyCombo->addItems({"Low", "Normal", "High", "Critical"});
    _urgencyCombo->setCurrentText("High");
    detailsLayout->addWidget(_urgencyCombo);
    createLayout->addLayout(detailsLayout);
    
    QHBoxLayout *locationLayout = new QHBoxLayout();
    locationLayout->addWidget(new QLabel("Equipment ID:"));
    _equipmentIdEdit = new QLineEdit("PRESS_002");
    locationLayout->addWidget(_equipmentIdEdit);
    
    locationLayout->addWidget(new QLabel("Location:"));
    _locationEdit = new QLineEdit("Production Area B");
    locationLayout->addWidget(_locationEdit);
    createLayout->addLayout(locationLayout);
    
    _createRequestButton = new QPushButton("🎫 Create Support Request");
    _createRequestButton->setEnabled(false);
    createLayout->addWidget(_createRequestButton);
    
    // Requests table
    QGroupBox *listGroup = new QGroupBox("📋 My Support Requests");
    QVBoxLayout *listLayout = new QVBoxLayout(listGroup);
    
    _requestsTable = new QTableWidget(0, 6);
    _requestsTable->setHorizontalHeaderLabels({"ID", "Title", "Type", "Urgency", "Status", "Created"});
    _requestsTable->horizontalHeader()->setStretchLastSection(true);
    listLayout->addWidget(_requestsTable);
    
    _refreshRequestsButton = new QPushButton("🔄 Refresh");
    listLayout->addWidget(_refreshRequestsButton);
    
    layout->addWidget(createGroup);
    layout->addWidget(listGroup);
    
    connect(_createRequestButton, SIGNAL(clicked()), this, SLOT(createSupportRequest()));
    connect(_refreshRequestsButton, SIGNAL(clicked()), this, SLOT(refreshRequests()));
}

void ClientWindow::setupTicketTab()
{
    _ticketTab = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(_ticketTab);
    
    // Create ticket group
    QGroupBox *createGroup = new QGroupBox("📋 Create Work Order");
    QVBoxLayout *createLayout = new QVBoxLayout(createGroup);
    
    QHBoxLayout *titleLayout = new QHBoxLayout();
    titleLayout->addWidget(new QLabel("Title:"));
    _ticketTitleEdit = new QLineEdit("Monthly Safety System Inspection");
    titleLayout->addWidget(_ticketTitleEdit);
    createLayout->addLayout(titleLayout);
    
    createLayout->addWidget(new QLabel("Description:"));
    _ticketDescEdit = new QTextEdit("Routine monthly inspection of all safety systems in production area. Check emergency stops, safety barriers, and alarm systems.");
    _ticketDescEdit->setMaximumHeight(100);
    createLayout->addWidget(_ticketDescEdit);
    
    QHBoxLayout *detailsLayout = new QHBoxLayout();
    detailsLayout->addWidget(new QLabel("Category:"));
    _categoryCombo = new QComboBox();
    _categoryCombo->addItems({"Maintenance", "Safety", "Quality", "Production", "Training", "Documentation", "Emergency", "Other"});
    _categoryCombo->setCurrentText("Safety");
    detailsLayout->addWidget(_categoryCombo);
    
    detailsLayout->addWidget(new QLabel("Priority:"));
    _priorityCombo = new QComboBox();
    _priorityCombo->addItems({"Low", "Normal", "High", "Critical", "Urgent"});
    _priorityCombo->setCurrentText("Normal");
    detailsLayout->addWidget(_priorityCombo);
    
    detailsLayout->addWidget(new QLabel("Assignee:"));
    _assigneeEdit = new QLineEdit("expert");
    detailsLayout->addWidget(_assigneeEdit);
    createLayout->addLayout(detailsLayout);
    
    _createTicketButton = new QPushButton("📋 Create Work Order");
    _createTicketButton->setEnabled(false);
    createLayout->addWidget(_createTicketButton);
    
    // Tickets table
    QGroupBox *listGroup = new QGroupBox("📋 Work Orders");
    QVBoxLayout *listLayout = new QVBoxLayout(listGroup);
    
    _ticketsTable = new QTableWidget(0, 7);
    _ticketsTable->setHorizontalHeaderLabels({"ID", "Title", "Category", "Priority", "Status", "Assignee", "Created"});
    _ticketsTable->horizontalHeader()->setStretchLastSection(true);
    listLayout->addWidget(_ticketsTable);
    
    _refreshTicketsButton = new QPushButton("🔄 Refresh");
    listLayout->addWidget(_refreshTicketsButton);
    
    layout->addWidget(createGroup);
    layout->addWidget(listGroup);
    
    connect(_createTicketButton, SIGNAL(clicked()), this, SLOT(createTicket()));
    connect(_refreshTicketsButton, SIGNAL(clicked()), this, SLOT(refreshTickets()));
}

void ClientWindow::setupFileTransferTab()
{
    _fileTab = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(_fileTab);
    
    // Send file group
    QGroupBox *sendGroup = new QGroupBox("📤 Send File");
    QVBoxLayout *sendLayout = new QVBoxLayout(sendGroup);
    
    QHBoxLayout *fileLayout = new QHBoxLayout();
    fileLayout->addWidget(new QLabel("File:"));
    _filePathEdit = new QLineEdit();
    _filePathEdit->setPlaceholderText("Select a file to send...");
    _browseFileButton = new QPushButton("📁 Browse");
    _sendFileButton = new QPushButton("📤 Send File");
    _sendFileButton->setEnabled(false);
    fileLayout->addWidget(_filePathEdit);
    fileLayout->addWidget(_browseFileButton);
    fileLayout->addWidget(_sendFileButton);
    sendLayout->addLayout(fileLayout);
    
    _fileProgressBar = new QProgressBar();
    _fileProgressBar->setVisible(false);
    sendLayout->addWidget(_fileProgressBar);
    
    _fileStatusLabel = new QLabel("Ready to send files");
    sendLayout->addWidget(_fileStatusLabel);
    
    // File history
    QGroupBox *historyGroup = new QGroupBox("📁 Transfer History");
    QVBoxLayout *historyLayout = new QVBoxLayout(historyGroup);
    _fileHistoryList = new QListWidget();
    historyLayout->addWidget(_fileHistoryList);
    
    layout->addWidget(sendGroup);
    layout->addWidget(historyGroup);
    
    connect(_browseFileButton, SIGNAL(clicked()), this, SLOT(selectFile()));
    connect(_sendFileButton, SIGNAL(clicked()), this, SLOT(sendFile()));
}

void ClientWindow::setupMultimediaTab()
{
    _multimediaTab = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(_multimediaTab);
    
    // Video section
    QGroupBox *videoGroup = new QGroupBox("📹 Video Communication");
    QVBoxLayout *videoLayout = new QVBoxLayout(videoGroup);
    
    _videoDisplayLabel = new QLabel("Video display area");
    _videoDisplayLabel->setMinimumSize(320, 240);
    _videoDisplayLabel->setStyleSheet("border: 1px solid gray; background-color: black; color: white;");
    _videoDisplayLabel->setAlignment(Qt::AlignCenter);
    videoLayout->addWidget(_videoDisplayLabel);
    
    QHBoxLayout *videoButtonLayout = new QHBoxLayout();
    _startVideoButton = new QPushButton("📹 Start Video");
    _stopVideoButton = new QPushButton("⏹️ Stop Video");
    _stopVideoButton->setEnabled(false);
    videoButtonLayout->addWidget(_startVideoButton);
    videoButtonLayout->addWidget(_stopVideoButton);
    videoLayout->addLayout(videoButtonLayout);
    
    // Audio section
    QGroupBox *audioGroup = new QGroupBox("🎤 Audio Communication");
    QVBoxLayout *audioLayout = new QVBoxLayout(audioGroup);
    
    _audioLevelBar = new QProgressBar();
    _audioLevelBar->setRange(0, 100);
    _audioLevelBar->setValue(0);
    audioLayout->addWidget(new QLabel("Audio Level:"));
    audioLayout->addWidget(_audioLevelBar);
    
    QHBoxLayout *audioButtonLayout = new QHBoxLayout();
    _startAudioButton = new QPushButton("🎤 Start Audio");
    _stopAudioButton = new QPushButton("⏹️ Stop Audio");
    _stopAudioButton->setEnabled(false);
    audioButtonLayout->addWidget(_startAudioButton);
    audioButtonLayout->addWidget(_stopAudioButton);
    audioLayout->addLayout(audioButtonLayout);
    
    _multimediaStatusLabel = new QLabel("Multimedia ready");
    
    layout->addWidget(videoGroup);
    layout->addWidget(audioGroup);
    layout->addWidget(_multimediaStatusLabel);
    layout->addStretch();
    
    connect(_startVideoButton, SIGNAL(clicked()), this, SLOT(startVideoCall()));
    connect(_stopVideoButton, SIGNAL(clicked()), this, SLOT(stopVideoCall()));
    connect(_startAudioButton, SIGNAL(clicked()), this, SLOT(startAudioCall()));
    connect(_stopAudioButton, SIGNAL(clicked()), this, SLOT(stopAudioCall()));
}

void ClientWindow::setupAnnotationTab()
{
    _annotationTab = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(_annotationTab);
    
    // Annotation tools
    QGroupBox *toolsGroup = new QGroupBox("✏️ Annotation Tools");
    QVBoxLayout *toolsLayout = new QVBoxLayout(toolsGroup);
    
    QHBoxLayout *typeLayout = new QHBoxLayout();
    typeLayout->addWidget(new QLabel("Type:"));
    _annotationTypeCombo = new QComboBox();
    _annotationTypeCombo->addItems({"Arrow", "Circle", "Rectangle", "Text", "Line", "Freehand", "Highlight", "Pointer"});
    typeLayout->addWidget(_annotationTypeCombo);
    
    typeLayout->addWidget(new QLabel("Color:"));
    _annotationColorCombo = new QComboBox();
    _annotationColorCombo->addItems({"Red", "Green", "Blue", "Yellow", "Orange", "Purple", "Black", "White"});
    typeLayout->addWidget(_annotationColorCombo);
    
    typeLayout->addWidget(new QLabel("Thickness:"));
    _annotationThicknessSpin = new QSpinBox();
    _annotationThicknessSpin->setRange(1, 10);
    _annotationThicknessSpin->setValue(3);
    typeLayout->addWidget(_annotationThicknessSpin);
    toolsLayout->addLayout(typeLayout);
    
    QHBoxLayout *actionLayout = new QHBoxLayout();
    _createAnnotationButton = new QPushButton("✏️ Create Annotation");
    _createAnnotationButton->setEnabled(false);
    _clearAnnotationsButton = new QPushButton("🗑️ Clear All");
    _clearAnnotationsButton->setEnabled(false);
    actionLayout->addWidget(_createAnnotationButton);
    actionLayout->addWidget(_clearAnnotationsButton);
    toolsLayout->addLayout(actionLayout);
    
    // Annotations list
    QGroupBox *listGroup = new QGroupBox("📝 Active Annotations");
    QVBoxLayout *listLayout = new QVBoxLayout(listGroup);
    _annotationsList = new QListWidget();
    listLayout->addWidget(_annotationsList);
    
    layout->addWidget(toolsGroup);
    layout->addWidget(listGroup);
    
    connect(_createAnnotationButton, SIGNAL(clicked()), this, SLOT(createAnnotation()));
    connect(_clearAnnotationsButton, SIGNAL(clicked()), this, SLOT(clearAnnotations()));
}

// Connection methods
void ClientWindow::connectToServer()
{
    QString host = _hostEdit->text().trimmed();
    quint16 port = _portEdit->text().toUInt();
    
    if (host.isEmpty() || port == 0) {
        QMessageBox::warning(this, "Error", "Please enter valid host and port!");
        return;
    }
    
    showStatusMessage(QString("Connecting to %1:%2...").arg(host).arg(port));
    _tcpClient->connectToServer(host, port);
}

void ClientWindow::disconnectFromServer()
{
    _tcpClient->disconnectFromServer();
    updateConnectionStatus(false);
    updateAuthenticationStatus(false);
}

void ClientWindow::onConnected()
{
    _isConnected = true;
    updateConnectionStatus(true);
    
    // Set up all components with socket
    _userAuth->setSocket(_tcpClient->getSocket());
    _sessionManager->setSocket(_tcpClient->getSocket());
    _sessionManager->setUserAuthentication(_userAuth);
    _ticketSystem->setSocket(_tcpClient->getSocket());
    _fileTransfer->setSocket(_tcpClient->getSocket());
    _videoCall->setSocket(_tcpClient->getSocket());
    _audioCall->setSocket(_tcpClient->getSocket());
    _annotation->setSocket(_tcpClient->getSocket());
    
    // Skip auth data connection for demo mode - we're using local authentication
    // connect(_tcpClient, SIGNAL(authDataReceived(QByteArray)), 
    //         _userAuth, SLOT(processAuthData(QByteArray)));
    
    showStatusMessage("✅ Connected to server successfully!", 3000);
    _chatDisplay->append("<p><span style='color: green;'>🔗 Connected to server!</span></p>");
}

void ClientWindow::onDisconnected()
{
    _isConnected = false;
    _isAuthenticated = false;
    updateConnectionStatus(false);
    updateAuthenticationStatus(false);
    showStatusMessage("Disconnected from server", 0);
    _chatDisplay->append("<p><span style='color: red;'>📴 Disconnected from server</span></p>");
}

// Authentication methods
void ClientWindow::loginUser()
{
    qDebug() << "🔐 Login button clicked!";
    
    try {
        QString username = _usernameEdit->text().trimmed();
        QString password = _passwordEdit->text().trimmed();
        
        qDebug() << "Username:" << username << "Password length:" << password.length();
        
        if (username.isEmpty()) {
            QMessageBox::warning(this, "Error", "Please enter username!");
            qDebug() << "Login failed: Empty username";
            return;
        }
        
        if (password.isEmpty()) {
            QMessageBox::warning(this, "Error", "Please enter password!");
            qDebug() << "Login failed: Empty password";
            return;
        }
        
        qDebug() << "🔐 Attempting to authenticate user:" << username;
        
        // Get selected role from combo box
        UserAuthentication::UserRole selectedRole = UserAuthentication::FieldWorker; // Default
        QString roleText = _roleComboBox->currentText();
        if (roleText == "Remote Expert") {
            selectedRole = UserAuthentication::RemoteExpert;
        } else if (roleText == "Administrator") {
            selectedRole = UserAuthentication::Administrator;
        }
        
        qDebug() << "Selected role:" << roleText << "(" << selectedRole << ")";
        
        // Use local authentication (demo mode) - no server connection required
        showStatusMessage("Authenticating...", 2000);
        
        // Validate user with raw password (validateUser will hash it internally)
        if (!_userAuth) {
            qDebug() << "❌ UserAuth is null!";
            QMessageBox::critical(this, "Error", "Authentication system not initialized!");
            return;
        }
        
        bool isValidUser = _userAuth->validateUserWithPassword(username, password);
        qDebug() << "Authentication result for" << username << ":" << isValidUser;
        
        if (isValidUser) {
            qDebug() << "✅ Authentication successful, setting up user...";
            
            // Set up authenticated user
            UserAuthentication::UserInfo user;
            user.userId = username + "_" + QString::number(static_cast<int>(selectedRole));
            user.username = username;
            user.role = selectedRole;
            user.department = "Engineering";
            user.sessionToken = _userAuth->generateSessionToken(user.userId);
            user.isOnline = true;
            user.loginTime = QDateTime::currentDateTime();
            
            _userAuth->setDemoUser(user);
            
            _isAuthenticated = true;
            _currentRole = selectedRole;
            
            qDebug() << "✅ User data set, updating UI...";
            
            // Check if stacked widget exists
            if (!_stackedWidget) {
                qDebug() << "❌ Stacked widget is null!";
                QMessageBox::critical(this, "Error", "UI not properly initialized!");
                return;
            }
            
            qDebug() << "Stacked widget count:" << _stackedWidget->count();
            qDebug() << "Current index:" << _stackedWidget->currentIndex();
            
            // Switch to main page FIRST
            _stackedWidget->setCurrentIndex(1);
            qDebug() << "✅ Switched to page 1, new index:" << _stackedWidget->currentIndex();
            
            // Force the widget to show and update
            _stackedWidget->show();
            _stackedWidget->update();
            
            // Update authentication status
            updateAuthenticationStatus(true);
            
            // Show success message
            showStatusMessage(QString("Welcome %1!").arg(username), 3000);
            
            // Force window to stay visible and focused
            this->show();
            this->raise();
            this->activateWindow();
            
            qDebug() << "✅ Login completed successfully!";
            
        } else {
            qDebug() << "❌ Authentication failed for user:" << username;
            showStatusMessage("❌ Invalid username or password", 5000);
            QMessageBox::warning(this, "Login Failed", 
                QString("Invalid credentials!\n\nTry:\nworker/1234\nexpert/1234\nadmin/1234"));
        }
        
    } catch (const std::exception& e) {
        qDebug() << "❌ Exception in loginUser:" << e.what();
        QMessageBox::critical(this, "Error", QString("Login error: %1").arg(e.what()));
    } catch (...) {
        qDebug() << "❌ Unknown exception in loginUser";
        QMessageBox::critical(this, "Error", "Unknown error during login");
    }
}

void ClientWindow::onAuthenticationSuccess()
{
    _isAuthenticated = true;
    _currentRole = _userAuth->getCurrentUser().role;
    updateAuthenticationStatus(true);
    
    UserAuthentication::UserInfo user = _userAuth->getCurrentUser();
    QString roleName = (user.role == UserAuthentication::FieldWorker) ? "Field Worker" :
                      (user.role == UserAuthentication::RemoteExpert) ? "Remote Expert" : "Administrator";
    
    showStatusMessage(QString("✅ Logged in as %1 (%2)").arg(user.username, roleName), 5000);
    _chatDisplay->append(QString("<p><span style='color: blue;'>🔐 Logged in as <b>%1</b> (%2)</span></p>").arg(user.username, roleName));
    
    _onlineUsersList->addItem(user.username + " (You)");
    
    // Enable tabs based on role
    for (int i = 1; i < _mainTabWidget->count(); ++i) {
        _mainTabWidget->setTabEnabled(i, true);
    }
}

void ClientWindow::onAuthenticationFailed()
{
    updateAuthenticationStatus(false);
    showStatusMessage("❌ Authentication failed", 5000);
    QMessageBox::warning(this, "Authentication Failed", "Invalid username or password!");
}

// Chat methods
void ClientWindow::sendMessage()
{
    if (!_isConnected || !_isAuthenticated) return;
    
    QString message = _messageEdit->text().trimmed();
    if (message.isEmpty()) return;
    
    _tcpClient->sendTextMessage(message);
    _chatDisplay->append(QString("💬 <span style='color: blue;'><b>You:</b> %1</span>").arg(message));
    _messageEdit->clear();
}

void ClientWindow::onMessageReceived(const QString &message)
{
    if (message.contains("Client-")) {
        _chatDisplay->append(QString("📢 <span style='color: green;'>%1</span>").arg(message));
    } else {
        _chatDisplay->append(QString("🔔 <span style='color: gray;'>[Server]: %1</span>").arg(message));
    }
}

// Support request methods
void ClientWindow::createSupportRequest()
{
    if (!_isAuthenticated) return;
    
    QString title = _supportTitleEdit->text().trimmed();
    QString description = _supportDescEdit->toPlainText().trimmed();
    
    if (title.isEmpty() || description.isEmpty()) {
        QMessageBox::warning(this, "Error", "Please enter title and description!");
        return;
    }
    
    SessionManager::SupportType type = static_cast<SessionManager::SupportType>(_supportTypeCombo->currentIndex());
    QString urgency = _urgencyCombo->currentText();
    
    showStatusMessage("Creating support request...");
    QString requestId = _sessionManager->requestSupport(title, description, type, urgency);
    
    if (!requestId.isEmpty()) {
        showStatusMessage(QString("✅ Support request created: %1").arg(requestId), 5000);
        _chatDisplay->append(QString("<p><span style='color: green;'>🎫 Support request created: %1</span></p>").arg(requestId));
        
        // Add to table
        int row = _requestsTable->rowCount();
        _requestsTable->insertRow(row);
        _requestsTable->setItem(row, 0, new QTableWidgetItem(requestId));
        _requestsTable->setItem(row, 1, new QTableWidgetItem(title));
        _requestsTable->setItem(row, 2, new QTableWidgetItem(_supportTypeCombo->currentText()));
        _requestsTable->setItem(row, 3, new QTableWidgetItem(urgency));
        _requestsTable->setItem(row, 4, new QTableWidgetItem("Open"));
        _requestsTable->setItem(row, 5, new QTableWidgetItem(QDateTime::currentDateTime().toString()));
    }
}

void ClientWindow::onSupportRequestCreated(const QString &requestId)
{
    showStatusMessage(QString("Support request %1 created successfully").arg(requestId), 3000);
}

// Ticket methods
void ClientWindow::createTicket()
{
    if (!_isAuthenticated) return;
    
    QString title = _ticketTitleEdit->text().trimmed();
    QString description = _ticketDescEdit->toPlainText().trimmed();
    
    if (title.isEmpty() || description.isEmpty()) {
        QMessageBox::warning(this, "Error", "Please enter title and description!");
        return;
    }
    
    TicketSystem::TicketCategory category = static_cast<TicketSystem::TicketCategory>(_categoryCombo->currentIndex());
    TicketSystem::TicketPriority priority = static_cast<TicketSystem::TicketPriority>(_priorityCombo->currentIndex());
    
    showStatusMessage("Creating work order...");
    QString ticketId = _ticketSystem->createTicket(title, description, category, priority, 
                                                  _equipmentIdEdit->text(), _locationEdit->text());
    
    if (!ticketId.isEmpty()) {
        showStatusMessage(QString("✅ Work order created: %1").arg(ticketId), 5000);
        _chatDisplay->append(QString("<p><span style='color: green;'>📋 Work order created: %1</span></p>").arg(ticketId));
        
        // Add to table
        int row = _ticketsTable->rowCount();
        _ticketsTable->insertRow(row);
        _ticketsTable->setItem(row, 0, new QTableWidgetItem(ticketId));
        _ticketsTable->setItem(row, 1, new QTableWidgetItem(title));
        _ticketsTable->setItem(row, 2, new QTableWidgetItem(_categoryCombo->currentText()));
        _ticketsTable->setItem(row, 3, new QTableWidgetItem(_priorityCombo->currentText()));
        _ticketsTable->setItem(row, 4, new QTableWidgetItem("Open"));
        _ticketsTable->setItem(row, 5, new QTableWidgetItem(_assigneeEdit->text()));
        _ticketsTable->setItem(row, 6, new QTableWidgetItem(QDateTime::currentDateTime().toString()));
    }
}

void ClientWindow::refreshRequests()
{
    showStatusMessage("Refreshing support requests...", 2000);
    // In a real implementation, this would query the server for updated request data
}

void ClientWindow::refreshTickets()
{
    showStatusMessage("Refreshing tickets...", 2000);
    // In a real implementation, this would query the server for updated ticket data
}

void ClientWindow::onTicketCreated(const QString &ticketId)
{
    showStatusMessage(QString("Work order %1 created successfully").arg(ticketId), 3000);
}

// File transfer methods
void ClientWindow::selectFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Select File to Send");
    if (!fileName.isEmpty()) {
        _filePathEdit->setText(fileName);
        _sendFileButton->setEnabled(_isAuthenticated);
    }
}

void ClientWindow::sendFile()
{
    if (!_isAuthenticated) return;
    
    QString filePath = _filePathEdit->text().trimmed();
    if (filePath.isEmpty()) return;
    
    QFileInfo fileInfo(filePath);
    if (!fileInfo.exists()) {
        QMessageBox::warning(this, "Error", "File does not exist!");
        return;
    }
    
    _fileStatusLabel->setText(QString("Sending: %1").arg(fileInfo.fileName()));
    _fileProgressBar->setVisible(true);
    _fileProgressBar->setValue(0);
    
    showStatusMessage(QString("📁 Sending file: %1").arg(fileInfo.fileName()));
    _fileTransfer->sendFile(filePath);
}

void ClientWindow::onFileTransferProgress(qint64 bytes, qint64 total)
{
    int progress = (bytes * 100) / total;
    _fileProgressBar->setValue(progress);
}

void ClientWindow::onFileTransferCompleted(const QString &fileName)
{
    _fileProgressBar->setVisible(false);
    
    // Since we don't have success parameter, assume success for now
    _fileStatusLabel->setText("Ready to send files");
    _fileHistoryList->addItem(QString("✅ Sent: %1 - %2").arg(fileName, QDateTime::currentDateTime().toString()));
    showStatusMessage(QString("✅ File sent successfully: %1").arg(fileName), 5000);
    _chatDisplay->append(QString("<p><span style='color: green;'>📁 File sent: %1</span></p>").arg(fileName));
}

// Multimedia methods
void ClientWindow::startVideoCall()
{
    _multimediaStatusLabel->setText("Starting video...");
    if (_videoCall->startCapture()) {
        _startVideoButton->setEnabled(false);
        _stopVideoButton->setEnabled(true);
        _multimediaStatusLabel->setText("📹 Video call active");
        showStatusMessage("Video call started", 3000);
    } else {
        _multimediaStatusLabel->setText("Video unavailable");
        showStatusMessage("Failed to start video", 3000);
    }
}

void ClientWindow::stopVideoCall()
{
    _videoCall->stopCapture();
    _startVideoButton->setEnabled(true);
    _stopVideoButton->setEnabled(false);
    _multimediaStatusLabel->setText("Video call stopped");
    
    // Clear video display
    _videoDisplayLabel->clear();
    _videoDisplayLabel->setText("Video display area");
    
    showStatusMessage("Video call stopped", 3000);
}

void ClientWindow::startAudioCall()
{
    _multimediaStatusLabel->setText("Starting audio...");
    if (_audioCall->startCapture() && _audioCall->startPlayback()) {
        _startAudioButton->setEnabled(false);
        _stopAudioButton->setEnabled(true);
        _multimediaStatusLabel->setText("🎤 Audio call active");
        showStatusMessage("Audio call started", 3000);
    } else {
        _multimediaStatusLabel->setText("Audio unavailable");
        showStatusMessage("Failed to start audio", 3000);
    }
}

void ClientWindow::stopAudioCall()
{
    _audioCall->stopCapture();
    _audioCall->stopPlayback();
    _startAudioButton->setEnabled(true);
    _stopAudioButton->setEnabled(false);
    _multimediaStatusLabel->setText("Audio call stopped");
    _audioLevelBar->setValue(0);
    showStatusMessage("Audio call stopped", 3000);
}

void ClientWindow::onVideoFrameReady(const QByteArray &frameData)
{
    // Convert byte data to image and display
    QImage image;
    if (image.loadFromData(frameData, "JPEG")) {
        // Scale image to fit the display label
        QSize labelSize = _videoDisplayLabel->size();
        QImage scaledImage = image.scaled(labelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        
        // Convert to pixmap and display
        QPixmap pixmap = QPixmap::fromImage(scaledImage);
        _videoDisplayLabel->setPixmap(pixmap);
        _videoDisplayLabel->setText("");  // Clear text when showing video
    } else {
        _videoDisplayLabel->setText("📹 Video Active (No Frame)");
    }
}

void ClientWindow::onVideoError(const QString &error)
{
    qDebug() << "Video error received:" << error;
    _multimediaStatusLabel->setText(QString("❌ Video Error: %1").arg(error));
    _videoDisplayLabel->setText("Video unavailable");
    _startVideoButton->setEnabled(true);
    _stopVideoButton->setEnabled(false);
    showStatusMessage(QString("Video Error: %1").arg(error), 5000);
}

// Annotation methods
void ClientWindow::createAnnotation()
{
    if (!_isAuthenticated) return;
    
    QString type = _annotationTypeCombo->currentText();
    QString color = _annotationColorCombo->currentText();
    int thickness = _annotationThicknessSpin->value();
    
    // Create a simple test annotation
    QList<QPointF> points = {QPointF(0.3, 0.4), QPointF(0.7, 0.6)};
    
    AnnotationCollaboration::AnnotationType annotType = static_cast<AnnotationCollaboration::AnnotationType>(_annotationTypeCombo->currentIndex());
    Qt::GlobalColor qtColor = Qt::red; // Simplified color mapping
    
    QString annotationId = _annotation->createAnnotation(annotType, AnnotationCollaboration::ImageFile, 
                                                        "current_view", points, qtColor, thickness);
    
    if (!annotationId.isEmpty()) {
        _annotationsList->addItem(QString("%1 - %2 (%3px, %4)").arg(annotationId, type, QString::number(thickness), color));
        showStatusMessage(QString("✏️ Annotation created: %1").arg(type), 3000);
    }
}

void ClientWindow::clearAnnotations()
{
    _annotationsList->clear();
    showStatusMessage("All annotations cleared", 2000);
}

// Helper methods
void ClientWindow::updateConnectionStatus(bool connected)
{
    _connectButton->setEnabled(!connected);
    _disconnectButton->setEnabled(connected);
    // Allow login regardless of connection status for demo mode
    _loginButton->setEnabled(!_isAuthenticated);
    
    if (connected) {
        _statusLabel->setText("Connected");
        _statusLabel->setStyleSheet("color: green;");
    } else {
        _statusLabel->setText("Disconnected");
        _statusLabel->setStyleSheet("color: red;");
        
        // Don't disable tabs when disconnected in demo mode
        // Users can still work offline
    }
}

void ClientWindow::updateAuthenticationStatus(bool authenticated)
{
    qDebug() << "Updating authentication status to:" << authenticated;
    
    if (authenticated) {
        if (_authStatusLabel) {
            _authStatusLabel->setText("Authenticated");
            _authStatusLabel->setStyleSheet("color: green;");
        }
        
        // Enable UI elements safely
        if (_messageEdit) _messageEdit->setEnabled(true);
        if (_sendButton) _sendButton->setEnabled(true);
        if (_sendMessageButton) _sendMessageButton->setEnabled(true);
        if (_createRequestButton) _createRequestButton->setEnabled(true);
        if (_createTicketButton) _createTicketButton->setEnabled(true);
        if (_sendFileButton && !_filePathEdit->text().isEmpty()) _sendFileButton->setEnabled(true);
        if (_createAnnotationButton) _createAnnotationButton->setEnabled(true);
        if (_clearAnnotationsButton) _clearAnnotationsButton->setEnabled(true);
        if (_loginButton) _loginButton->setEnabled(false);
        
        qDebug() << "✅ UI elements enabled for authenticated user";
        
    } else {
        if (_authStatusLabel) {
            _authStatusLabel->setText("Not authenticated");
            _authStatusLabel->setStyleSheet("color: red;");
        }
        
        // Disable UI elements safely
        if (_messageEdit) _messageEdit->setEnabled(false);
        if (_sendButton) _sendButton->setEnabled(false);
        if (_sendMessageButton) _sendMessageButton->setEnabled(false);
        if (_createRequestButton) _createRequestButton->setEnabled(false);
        if (_createTicketButton) _createTicketButton->setEnabled(false);
        if (_sendFileButton) _sendFileButton->setEnabled(false);
        if (_createAnnotationButton) _createAnnotationButton->setEnabled(false);
        if (_clearAnnotationsButton) _clearAnnotationsButton->setEnabled(false);
        if (_loginButton) _loginButton->setEnabled(_isConnected);
        
        if (_onlineUsersList) _onlineUsersList->clear();
        
        qDebug() << "✅ UI elements disabled for unauthenticated user";
    }
}

void ClientWindow::showStatusMessage(const QString &message, int timeout)
{
    statusBar()->showMessage(message, timeout);
}

void ClientWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    
    // 响应式调整登录表单宽度
    if (_loginFormWidget && _stackedWidget->currentIndex() == 0) {
        int windowWidth = event->size().width();
        
        // 根据窗口宽度动态调整表单宽度
        // 小窗口：固定宽度350px
        // 中等窗口：窗口宽度的60%
        // 大窗口：最大600px
        int formWidth;
        if (windowWidth < 600) {
            formWidth = 350;
        } else if (windowWidth < 1000) {
            formWidth = qMin(600, static_cast<int>(windowWidth * 0.6));
        } else {
            formWidth = 600;
        }
        
        _loginFormWidget->setMaximumWidth(formWidth);
        _loginFormWidget->setMinimumWidth(qMin(350, formWidth));
    }
}