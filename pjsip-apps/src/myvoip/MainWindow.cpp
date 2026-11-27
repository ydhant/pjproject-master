#include "MainWindow.h"

#include "CallHistory.h"
#include "IncomingCallDialog.h"
#include "RingTone.h"
#include "VideoHost.h"
#include "VoiPEngine.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QTextStream>
#include <QFile>
#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QString::fromUtf8(u8"MyVoip \u00B7 SIP \u89C6\u9891\u7535\u8BDD"));
    resize(1180, 760);
    setMinimumSize(980, 600);
    move(40, 30);

    m_engine = new VoiPEngine(this);

    auto *central = new QWidget(this);
    central->setObjectName(QString::fromUtf8(u8"Central"));
    setCentralWidget(central);

    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_headerBar = buildHeader();
    root->addWidget(m_headerBar);

    auto *body = new QHBoxLayout;
    body->setContentsMargins(12, 12, 12, 12);
    body->setSpacing(12);
    m_sideBar = buildSidebar();
    body->addWidget(m_sideBar, 0);
    body->addWidget(buildVideoArea(), 1);
    root->addLayout(body, 1);

    m_callBar = buildCallBar();
    root->addWidget(m_callBar);


    m_state = new QLabel(QString::fromUtf8(u8"\u5C31\u7EEA"), this);
    statusBar()->addWidget(m_state);

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::onTick);

    connect(m_engine, &VoiPEngine::logLine,     this, &MainWindow::appendLog);
    connect(m_engine, &VoiPEngine::registered,  this, &MainWindow::onRegistered);
    connect(m_engine, &VoiPEngine::incomingCall, this, &MainWindow::onIncoming);
    connect(m_engine, &VoiPEngine::callState,   this, &MainWindow::onCallState);
    connect(m_engine, &VoiPEngine::mediaActive, this, &MainWindow::onMediaActive);
    connect(m_engine, &VoiPEngine::callEnded,   this, &MainWindow::onCallEnded);

    CallHistory::instance().load();
    refreshHistoryTable();

    QTimer::singleShot(150, this, &MainWindow::bootEngine);

}

MainWindow::~MainWindow()
{
    RingTone::stop();
}

/* ---------------- 界面搭建 ---------------- */

QWidget *MainWindow::buildHeader()
{
    auto *w = new QWidget(this);
    w->setObjectName(QString::fromUtf8(u8"Header"));

    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(16, 10, 16, 10);
    h->setSpacing(8);

    auto *logoBox = new QVBoxLayout;
    logoBox->setSpacing(0);
    auto *logo = new QLabel(QString::fromUtf8(u8"MyVoip"), w);
    logo->setObjectName(QString::fromUtf8(u8"Logo"));
    auto *sub = new QLabel(QString::fromUtf8(u8"PJSIP \u00B7 SIP \u89C6\u9891\u7535\u8BDD"), w);
    sub->setObjectName(QString::fromUtf8(u8"SubLogo"));
    logoBox->addWidget(logo);
    logoBox->addWidget(sub);
    h->addLayout(logoBox);
    h->addSpacing(20);

    auto addField = [&](const QString &label, QWidget *edit) {
        auto *l = new QLabel(label, w);
        l->setObjectName(QString::fromUtf8(u8"FieldLabel"));
        h->addWidget(l);
        h->addWidget(edit);
    };

    m_server = new QLineEdit(w);
    m_server->setPlaceholderText(QString::fromUtf8(u8"192.168.1.100\uFF08\u7559\u7A7A = \u70B9\u5BF9\u70B9\uFF09"));
    m_server->setMinimumWidth(120);

    m_user = new QLineEdit(w);
    m_user->setPlaceholderText(QString::fromUtf8(u8"alice"));
    m_user->setMinimumWidth(90);

    m_pass = new QLineEdit(w);
    m_pass->setPlaceholderText(QString::fromUtf8(u8"\u5BC6\u7801"));
    m_pass->setEchoMode(QLineEdit::Password);
    m_pass->setMinimumWidth(90);

    m_port = new QSpinBox(w);
    m_port->setRange(1024, 65535);
    m_port->setFixedWidth(80);
    m_port->setToolTip(QString::fromUtf8(u8"\u672C\u673A SIP \u76D1\u542C\u7AEF\u53E3\uFF1B\u540C\u673A\u8DD1\u4E24\u4E2A\u5B9E\u4F8B\u65F6\u7B2C\u4E8C\u4E2A\u6539\u6210 5081"));
    m_port->setValue(5060);
    m_port->hide();
    m_port->setValue(5060);

    addField(QString::fromUtf8(u8"\u670D\u52A1\u5668"), m_server);
    addField(QString::fromUtf8(u8"\u8D26\u53F7"), m_user);
    addField(QString::fromUtf8(u8"\u5BC6\u7801"), m_pass);

    m_regBtn = new QPushButton(QString::fromUtf8(u8"\u6CE8\u518C"), w);
    m_regBtn->setObjectName(QString::fromUtf8(u8"Primary"));
    m_regPill = new QLabel(QString::fromUtf8(u8"\u672A\u6CE8\u518C"), w);
    m_regPill->setObjectName(QString::fromUtf8(u8"Pill"));

    h->addWidget(m_regBtn);
    h->addWidget(m_regPill);
    h->addStretch(1);

    connect(m_regBtn, &QPushButton::clicked, this, &MainWindow::onRegisterClicked);
    return w;
}

QWidget *MainWindow::buildSidebar()
{
    auto *w = new QWidget(this);
    w->setFixedWidth(250);

    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    auto *tabs = new QTabWidget(w);

    /* 联系人 */
    auto *contactsPage = new QWidget(tabs);
    auto *cv = new QVBoxLayout(contactsPage);
    cv->setContentsMargins(8, 8, 8, 8);
    cv->setSpacing(8);

    m_contacts = new QListWidget(contactsPage);
    m_contacts->addItem(QString::fromUtf8(u8"sip:bob@127.0.0.1:5081"));
    m_contacts->addItem(QString::fromUtf8(u8"sip:alice@127.0.0.1:5080"));
    m_contacts->addItem(QString::fromUtf8(u8"sip:1001@192.168.1.100"));
    m_contacts->setToolTip(QString::fromUtf8(u8"\u53CC\u51FB\u5373\u53EF\u547C\u53EB"));
    cv->addWidget(m_contacts, 1);

    auto *crow = new QHBoxLayout;
    auto *addBtn = new QPushButton(QString::fromUtf8(u8"\u6DFB\u52A0"), contactsPage);
    auto *delBtn = new QPushButton(QString::fromUtf8(u8"\u5220\u9664"), contactsPage);
    crow->addWidget(addBtn);
    crow->addWidget(delBtn);
    cv->addLayout(crow);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddContact);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::onRemoveContact);
    connect(m_contacts, &QListWidget::itemDoubleClicked,
            this, &MainWindow::onContactActivated);

    /* 通话记录 */
    auto *historyPage = new QWidget(tabs);
    auto *hv = new QVBoxLayout(historyPage);
    hv->setContentsMargins(8, 8, 8, 8);
    hv->setSpacing(8);

    m_historyTable = new QTableWidget(0, 4, historyPage);
    m_historyTable->setHorizontalHeaderLabels(
        QStringList() << QString::fromUtf8(u8"\u65F6\u95F4") << QString::fromUtf8(u8"\u65B9\u5411")
                      << QString::fromUtf8(u8"\u5BF9\u7AEF") << QString::fromUtf8(u8"\u65F6\u957F"));
    m_historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_historyTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_historyTable->verticalHeader()->setVisible(false);
    m_historyTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_historyTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_historyTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_historyTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    hv->addWidget(m_historyTable, 1);

    auto *hrow = new QHBoxLayout;
    hrow->addStretch(1);
    auto *clearBtn = new QPushButton(QString::fromUtf8(u8"\u6E05\u7A7A\u8BB0\u5F55"), historyPage);
    hrow->addWidget(clearBtn);
    hv->addLayout(hrow);

    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onClearHistory);


    /* 日志 */
    auto *logPage = new QWidget(tabs);
    auto *lv = new QVBoxLayout(logPage);
    lv->setContentsMargins(8, 8, 8, 8);
    m_logView = new QPlainTextEdit(logPage);
    m_logView->setObjectName(QString::fromUtf8(u8"Log"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(2000);
    lv->addWidget(m_logView);
    tabs->addTab(logPage, QString::fromUtf8(u8"日志"));

    tabs->addTab(contactsPage, QString::fromUtf8(u8"\u8054\u7CFB\u4EBA"));
    tabs->addTab(historyPage, QString::fromUtf8(u8"\u901A\u8BDD\u8BB0\u5F55"));

    v->addWidget(tabs, 1);
    return w;
}

QWidget *MainWindow::buildVideoArea()
{
    auto *w = new QWidget(this);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    m_remote = new VideoHost(w);
    m_remote->setStyleSheet(QString::fromUtf8(u8"border:1px solid #d0d7de; border-radius:8px;"));
    v->addWidget(m_remote, 1);

    auto *row = new QHBoxLayout;
    row->setSpacing(0);
    row->addStretch(1);
    m_local = new VideoHost(w);
    m_local->setFixedSize(180, 135);
    m_local->setStyleSheet(QString::fromUtf8(u8"border:1px solid #d0d7de; border-radius:8px;"));
    m_local->setToolTip(QString::fromUtf8(u8"\u672C\u5730\u9884\u89C8"));
    row->addWidget(m_local, 0, Qt::AlignBottom);
    v->addLayout(row);

    return w;
}

QWidget *MainWindow::buildCallBar()
{
    auto *w = new QWidget(this);
    w->setObjectName(QString::fromUtf8(u8"CallBar"));

    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(14, 10, 16, 10);
    h->setSpacing(8);

    auto *l = new QLabel(QString::fromUtf8(u8"\u547C\u53EB"), w);
    l->setObjectName(QString::fromUtf8(u8"FieldLabel"));
    h->addWidget(l);

    m_uri = new QLineEdit(w);
    m_uri->setPlaceholderText(QString::fromUtf8(u8"sip:bob@192.168.1.101"));
    m_uri->setMinimumWidth(170);
    h->addWidget(m_uri, 1);

    m_callBtn = new QPushButton(QString::fromUtf8(u8"\u547C\u53EB"), w);
    m_callBtn->setObjectName(QString::fromUtf8(u8"Primary"));
    m_hangBtn = new QPushButton(QString::fromUtf8(u8"\u6302\u65AD"), w);
    m_hangBtn->setObjectName(QString::fromUtf8(u8"Danger"));
    m_muteBtn = new QPushButton(QString::fromUtf8(u8"\u9759\u97F3"), w);
    m_muteBtn->setCheckable(true);

    h->addWidget(m_callBtn);
    h->addWidget(m_hangBtn);
    h->addWidget(m_muteBtn);

    auto *rl = new QLabel(QString::fromUtf8(u8"\u5206\u8FA8\u7387"), w);
    rl->setObjectName(QString::fromUtf8(u8"FieldLabel"));
    h->addWidget(rl);

    m_resCombo = new QComboBox(w);
    m_resCombo->addItem(QString::fromUtf8(u8"\u81EA\u52A8"));
    m_resCombo->addItem(QString::fromUtf8(u8"320\u00D7240"));
    m_resCombo->addItem(QString::fromUtf8(u8"640\u00D7480"));
    m_resCombo->addItem(QString::fromUtf8(u8"1280\u00D7720"));
    h->addWidget(m_resCombo);

    m_fullBtn = new QPushButton(QString::fromUtf8(u8"\u5168\u5C4F"), w);
    h->addWidget(m_fullBtn);

    m_durLabel = new QLabel(QString::fromUtf8(u8"00:00"), w);
    m_durLabel->setObjectName(QString::fromUtf8(u8"Duration"));
    h->addWidget(m_durLabel);

    connect(m_callBtn, &QPushButton::clicked, this, &MainWindow::onCallClicked);
    connect(m_hangBtn, &QPushButton::clicked, this, &MainWindow::onHangupClicked);
    connect(m_muteBtn, &QPushButton::toggled, this, &MainWindow::onMuteToggled);
    connect(m_resCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onResolutionChanged);
    connect(m_fullBtn, &QPushButton::clicked, this, &MainWindow::onToggleFullscreen);
    connect(m_uri, &QLineEdit::returnPressed, this, &MainWindow::onCallClicked);

    return w;
}

/* ---------------- 启动 ---------------- */

void MainWindow::bootEngine()
{
    QString err;

    // 端口可能被其它 SIP 程序占用（例如 vidgui），自动向后找一个空闲端口
    int port = m_port->value();
    bool started = m_engine->start(port, &err);
    while (!started && port < 5099) {
        port += 2;
        started = m_engine->start(port, &err);
    }

    if (!started) {
        appendLog(QString::fromUtf8(u8"\u542F\u52A8\u5931\u8D25\uFF1A%1").arg(err));
        setRegPill(QString::fromUtf8(u8"\u672A\u542F\u52A8"), QString::fromUtf8(u8"err"));
        m_state->setText(QString::fromUtf8(u8"pjsua \u542F\u52A8\u5931\u8D25"));
        return;
    }

    m_port->setValue(port);
    appendLog(QString::fromUtf8(u8"pjsua \u5DF2\u542F\u52A8\uFF0CUDP \u7AEF\u53E3 %1").arg(port));
    m_state->setText(QString::fromUtf8(u8"pjsua \u5DF2\u542F\u52A8"));

    if (m_engine->hasVideoCodec())
        appendLog(QString::fromUtf8(u8"\u68C0\u6D4B\u5230\u89C6\u9891\u7F16\u7801\u5668\uFF0C\u53EF\u8FDB\u884C\u89C6\u9891\u901A\u8BDD"));
    else
        appendLog(QString::fromUtf8(u8"\u63D0\u793A\uFF1A\u5F53\u524D pjsua \u672A\u7F16\u8BD1\u89C6\u9891\u7F16\u7801\u5668\uFF08H264/VP8\uFF09\uFF0C\u89C6\u9891\u4EC5\u672C\u5730\u9884\u89C8\u53EF\u7528"));

    err.clear();
    quintptr hwnd = 0;
    if (m_engine->startPreview(320, 240, 15, &hwnd, &err)) {
        attachPreviewWithRetry(0);
        appendLog(QString::fromUtf8(u8"\u672C\u5730\u9884\u89C8\u5DF2\u542F\u52A8\uFF08320\u00D7240@15fps\uFF09"));
    } else {
        appendLog(QString::fromUtf8(u8"\u672C\u5730\u9884\u89C8\u4E0D\u53EF\u7528\uFF1A%1").arg(err));
    }
}

/* ---------------- 注册 / 呼叫 ---------------- */

void MainWindow::attachPreviewWithRetry(int retry)
{
    const quintptr hwnd = m_engine->previewHwnd();
    if (hwnd) {
        m_local->attach(hwnd);
        return;
    }
    if (retry < 10) {
        QTimer::singleShot(400, this, [this, retry]() {
            attachPreviewWithRetry(retry + 1);
        });
    }
}

void MainWindow::onRegisterClicked()
{
    if (!m_engine->isStarted())
        bootEngine();

    setRegPill(QString::fromUtf8(u8"\u6CE8\u518C\u4E2D\u2026"), QString::fromUtf8(u8""));

    QString err;
    if (!m_engine->registerAccount(m_server->text(), m_user->text(),
                                   m_pass->text(), &err)) {
        appendLog(QString::fromUtf8(u8"\u6CE8\u518C\u5931\u8D25\uFF1A%1").arg(err));
        setRegPill(QString::fromUtf8(u8"\u6CE8\u518C\u5931\u8D25"), QString::fromUtf8(u8"err"));
        return;
    }

    appendLog(QString::fromUtf8(u8"\u5DF2\u63D0\u4EA4\u8D26\u53F7\uFF1A%1").arg(m_user->text()));
}

void MainWindow::onCallClicked()
{
    QString uri = m_uri->text().trimmed();
    if (uri.isEmpty()) {
        appendLog(QString::fromUtf8(u8"\u8BF7\u5148\u586B\u5199\u88AB\u53EB SIP \u5730\u5740"));
        return;
    }
    if (!uri.startsWith(QString::fromUtf8(u8"sip:"), Qt::CaseInsensitive))
        uri.prepend(QString::fromUtf8(u8"sip:"));

    int callId = -1;
    QString err;
    if (!m_engine->makeCall(uri, &callId, &err)) {
        appendLog(QString::fromUtf8(u8"\u547C\u53EB\u5931\u8D25\uFF1A%1").arg(err));
        return;
    }

    CallCtx c;
    c.peer     = uri;
    c.start    = QDateTime::currentDateTime();
    c.incoming = false;
    m_calls.insert(callId, c);

    m_remote->detach();
    m_durLabel->setText(QString::fromUtf8(u8"00:00"));
    m_timer->start();

    appendLog(QString::fromUtf8(u8"\u6B63\u5728\u547C\u53EB %1").arg(uri));
    m_state->setText(QString::fromUtf8(u8"\u547C\u53EB\u4E2D\uFF1A%1").arg(uri));
}

void MainWindow::onHangupClicked()
{
    m_engine->hangup(-1);
    RingTone::stop();
    m_state->setText(QString::fromUtf8(u8"\u5DF2\u6302\u65AD"));
}

void MainWindow::onMuteToggled(bool on)
{
    m_engine->setMute(on);
    m_muteBtn->setText(on ? QString::fromUtf8(u8"\u53D6\u6D88\u9759\u97F3") : QString::fromUtf8(u8"\u9759\u97F3"));
}

void MainWindow::onResolutionChanged(int index)
{
    if (index <= 0)
        return;

    int w = 0, h = 0;
    switch (index) {
    case 1: w = 320;  h = 240;  break;
    case 2: w = 640;  h = 480;  break;
    case 3: w = 1280; h = 720;  break;
    default: return;
    }

    QString err;
    const bool streamOk = m_engine->applyStreamSize(w, h, &err);
    if (streamOk)
        appendLog(QString::fromUtf8(u8"\u89C6\u9891\u5206\u8FA8\u7387\u5DF2\u5207\u6362\u4E3A %1\u00D7%2").arg(w).arg(h));
    else
        appendLog(QString::fromUtf8(u8"\u89C6\u9891\u6D41\u5206\u8FA8\u7387\u672A\u80FD\u5207\u6362\uFF1A%1").arg(err));

    // 不在通话中时，把本地预览也换成新尺寸
    if (m_calls.isEmpty()) {
        err.clear();
        quintptr hwnd = 0;
        if (m_engine->startPreview(w, h, 15, &hwnd, &err)) {
            attachPreviewWithRetry(0);
            appendLog(QString::fromUtf8(u8"\u672C\u5730\u9884\u89C8\u5206\u8FA8\u7387\u5DF2\u5207\u6362\u4E3A %1\u00D7%2").arg(w).arg(h));
        }
    }
}

/* ---------------- pjsua 事件 ---------------- */

void MainWindow::onRegistered(bool ok, const QString &status)
{
    setRegPill(ok ? QString::fromUtf8(u8"\u5DF2\u6CE8\u518C") : QString::fromUtf8(u8"\u672A\u6CE8\u518C"),
               ok ? QString::fromUtf8(u8"on") : QString::fromUtf8(u8"err"));
    appendLog(QString::fromUtf8(u8"\u6CE8\u518C\u72B6\u6001\uFF1A%1").arg(status));
}

void MainWindow::onIncoming(int callId, const QString &remote)
{
    CallCtx c;
    c.peer     = remote;
    c.start    = QDateTime::currentDateTime();
    c.incoming = true;
    m_calls.insert(callId, c);

    m_incomingCallId = callId;
    RingTone::start();

    m_incomingDlg = new IncomingCallDialog(remote, this);
    connect(m_incomingDlg, &IncomingCallDialog::answered, this, [this]() {
        RingTone::stop();
        if (m_incomingCallId >= 0) {
            auto it = m_calls.find(m_incomingCallId);
            if (it != m_calls.end()) {
                it->answered   = true;
                it->answeredAt = QDateTime::currentDateTime();
            }
            m_engine->answer(m_incomingCallId);
            m_incomingCallId = -1;
        }
        m_timer->start();
        m_state->setText(QString::fromUtf8(u8"\u901A\u8BDD\u4E2D"));
    });
    connect(m_incomingDlg, &IncomingCallDialog::rejected, this, [this]() {
        RingTone::stop();
        if (m_incomingCallId >= 0) {
            m_engine->reject(m_incomingCallId);
            m_incomingCallId = -1;
        }
        m_state->setText(QString::fromUtf8(u8"\u5DF2\u62D2\u63A5"));
    });

    m_incomingDlg->show();
    m_incomingDlg->raise();
    m_incomingDlg->activateWindow();

    appendLog(QString::fromUtf8(u8"\u6765\u7535\uFF1A%1").arg(remote));
    m_state->setText(QString::fromUtf8(u8"\u6765\u7535\uFF1A%1").arg(remote));
}

void MainWindow::onCallState(int callId, const QString &stateText,
                             const QString &remote)
{
    Q_UNUSED(remote)

    m_state->setText(QString::fromUtf8(u8"\u72B6\u6001\uFF1A%1")
                         .arg(humanState(QString::fromLatin1(stateText.toLatin1()))));

    if (stateText.compare(QString::fromUtf8(u8"CONFIRMED"), Qt::CaseInsensitive) == 0) {
        auto it = m_calls.find(callId);
        if (it != m_calls.end() && !it->answered) {
            it->answered   = true;
            it->answeredAt = QDateTime::currentDateTime();
        }
        m_timer->start();
    }
}

void MainWindow::onMediaActive(int callId)
{
    attachRemoteVideo(callId);
}

void MainWindow::attachRemoteVideo(int callId, int retry)
{
    quintptr hwnd = 0;
    QString err;

    if (m_engine->remoteVideoHwnd(callId, &hwnd, &err) && hwnd) {
        m_remote->attach(hwnd);
        appendLog(QString::fromUtf8(u8"\u8FDC\u7AEF\u89C6\u9891\u5DF2\u63A5\u5165\u7A97\u53E3"));
        return;
    }

    if (retry < 3) {
        QTimer::singleShot(700, this, [this, callId, retry]() {
            attachRemoteVideo(callId, retry + 1);
        });
    } else {
        appendLog(QString::fromUtf8(u8"\u8FDC\u7AEF\u89C6\u9891\u4E0D\u53EF\u7528\uFF1A%1").arg(err));
    }
}

void MainWindow::onCallEnded(int callId, const QString &remote, int lastStatus)
{
    Q_UNUSED(remote)

    RingTone::stop();
    if (m_incomingDlg) {
        m_incomingDlg->markAnswered();
        m_incomingDlg->close();
        m_incomingDlg = nullptr;
    }
    if (m_incomingCallId == callId)
        m_incomingCallId = -1;

    finalizeCall(callId, lastStatus);

    m_remote->detach();
    m_timer->stop();
    m_durLabel->setText(QString::fromUtf8(u8"00:00"));
    m_state->setText(QString::fromUtf8(u8"\u901A\u8BDD\u7ED3\u675F"));
    appendLog(QString::fromUtf8(u8"\u901A\u8BDD\u7ED3\u675F"));
}

void MainWindow::finalizeCall(int callId, int lastStatus)
{
    auto it = m_calls.find(callId);
    if (it == m_calls.end())
        return;

    const CallCtx c = it.value();
    m_calls.erase(it);

    const QDateTime now = QDateTime::currentDateTime();

    CallRecord r;
    r.time      = c.start;
    r.peer      = c.peer;
    r.direction = c.incoming ? QString::fromUtf8(u8"\u547C\u5165") : QString::fromUtf8(u8"\u547C\u51FA");

    if (c.answered) {
        r.result      = QString::fromUtf8(u8"\u5DF2\u63A5\u542C");
        r.durationSec = int(c.answeredAt.secsTo(now));
        if (r.durationSec < 0)
            r.durationSec = 0;
    } else if (c.incoming) {
        r.result = (lastStatus == 486) ? QString::fromUtf8(u8"\u62D2\u63A5")
                                       : QString::fromUtf8(u8"\u672A\u63A5");
        r.missed = (r.result == QString::fromUtf8(u8"\u672A\u63A5"));
    } else {
        r.result = QString::fromUtf8(u8"\u672A\u63A5\u901A");
    }

    CallHistory::instance().add(r);
    refreshHistoryTable();
}

/* ---------------- 界面辅助 ---------------- */

void MainWindow::onTick()
{
    for (auto it = m_calls.constBegin(); it != m_calls.constEnd(); ++it) {
        if (it->answered) {
            int secs = int(it->answeredAt.secsTo(QDateTime::currentDateTime()));
            if (secs < 0) secs = 0;
            m_durLabel->setText(QString::fromUtf8(u8"%1:%2")
                                    .arg(secs / 60, 2, 10, QLatin1Char('0'))
                                    .arg(secs % 60, 2, 10, QLatin1Char('0')));
            break;
        }
    }
}

void MainWindow::refreshHistoryTable()
{
    const QList<CallRecord> &recs = CallHistory::instance().records();
    m_historyTable->setRowCount(recs.size());

    for (int i = 0; i < recs.size(); ++i) {
        const CallRecord &r = recs.at(i);

        auto *t = new QTableWidgetItem(r.time.toString(QString::fromUtf8(u8"MM-dd HH:mm")));
        t->setToolTip(r.time.toString(QString::fromUtf8(u8"yyyy-MM-dd HH:mm:ss")));
        m_historyTable->setItem(i, 0, t);

        auto *d = new QTableWidgetItem(r.direction + QLatin1Char('/') + r.result);
        m_historyTable->setItem(i, 1, d);

        auto *p = new QTableWidgetItem(r.peer);
        p->setToolTip(r.peer);
        m_historyTable->setItem(i, 2, p);

        auto *len = new QTableWidgetItem(QString::fromUtf8(u8"%1:%2")
                                             .arg(r.durationSec / 60, 2, 10, QLatin1Char('0'))
                                             .arg(r.durationSec % 60, 2, 10, QLatin1Char('0')));
        m_historyTable->setItem(i, 3, len);

        if (r.missed) {
            const QBrush red(QColor("#cf222e"));
            d->setForeground(red);
            p->setForeground(red);
        } else if (r.result == QString::fromUtf8(u8"\u5DF2\u63A5\u542C")) {
            d->setForeground(QBrush(QColor("#1a7f37")));
        }

        d->setToolTip(QString::fromUtf8(u8"\u7ED3\u679C\uFF1A%1  \u65F6\u957F\uFF1A%2 \u79D2").arg(r.result).arg(r.durationSec));
    }
}

void MainWindow::appendLog(const QString &line)
{
    if (!m_logView)
        return;
    m_logView->appendPlainText(line);
}

void MainWindow::setRegPill(const QString &text, const QString &kind)
{
    QString name = QString::fromUtf8(u8"Pill");
    if (kind == QString::fromUtf8(u8"on"))
        name = QString::fromUtf8(u8"PillOn");
    else if (kind == QString::fromUtf8(u8"err"))
        name = QString::fromUtf8(u8"PillErr");

    m_regPill->setObjectName(name);
    m_regPill->setText(text);
    m_regPill->style()->unpolish(m_regPill);
    m_regPill->style()->polish(m_regPill);
}

QString MainWindow::humanState(const QString &state)
{
    const QString s = state.trimmed().toUpper();
    if (s == QString::fromUtf8(u8"NULL"))         return QString::fromUtf8(u8"\u7A7A\u95F2");
    if (s == QString::fromUtf8(u8"CALLING"))      return QString::fromUtf8(u8"\u547C\u53EB\u4E2D");
    if (s == QString::fromUtf8(u8"INCOMING"))     return QString::fromUtf8(u8"\u6765\u7535");
    if (s == QString::fromUtf8(u8"EARLY"))        return QString::fromUtf8(u8"\u54CD\u94C3\u4E2D");
    if (s == QString::fromUtf8(u8"CONNECTING"))   return QString::fromUtf8(u8"\u63A5\u901A\u4E2D");
    if (s == QString::fromUtf8(u8"CONFIRMED"))    return QString::fromUtf8(u8"\u901A\u8BDD\u4E2D");
    if (s == QString::fromUtf8(u8"DISCONNECTED")) return QString::fromUtf8(u8"\u5DF2\u7ED3\u675F");
    return state;
}

/* ---------------- 联系人 / 记录 ---------------- */

void MainWindow::onAddContact()
{
    bool ok = false;
    QString text = QInputDialog::getText(
        this, QString::fromUtf8(u8"\u6DFB\u52A0\u8054\u7CFB\u4EBA"),
        QString::fromUtf8(u8"SIP \u5730\u5740\uFF1A"), QLineEdit::Normal,
        QString::fromUtf8(u8"sip:"), &ok);
    if (!ok)
        return;

    text = text.trimmed();
    if (text.isEmpty())
        return;
    if (!text.startsWith(QString::fromUtf8(u8"sip:"), Qt::CaseInsensitive))
        text.prepend(QString::fromUtf8(u8"sip:"));

    m_contacts->addItem(text);
}

void MainWindow::onRemoveContact()
{
    QListWidgetItem *item = m_contacts->currentItem();
    if (!item)
        return;
    delete m_contacts->takeItem(m_contacts->row(item));
}

void MainWindow::onContactActivated(QListWidgetItem *item)
{
    if (!item)
        return;
    m_uri->setText(item->text());
    onCallClicked();
}

void MainWindow::onClearHistory()
{
    CallHistory::instance().clear();
    refreshHistoryTable();
    appendLog(QString::fromUtf8(u8"\u901A\u8BDD\u8BB0\u5F55\u5DF2\u6E05\u7A7A"));
}

/* ---------------- 窗口 ---------------- */

void MainWindow::onToggleFullscreen()
{
    if (!m_fullscreen) {
        m_headerBar->hide();
        m_sideBar->hide();
        m_callBar->hide();
        showFullScreen();
        m_fullBtn->setText(QString::fromUtf8(u8"\u9000\u51FA\u5168\u5C4F"));
        m_fullscreen = true;
    } else {
        m_headerBar->show();
        m_sideBar->show();
        m_callBar->show();
        showNormal();
        m_fullBtn->setText(QString::fromUtf8(u8"\u5168\u5C4F"));
        m_fullscreen = false;
    }
}

void MainWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && m_fullscreen) {
        onToggleFullscreen();
        return;
    }
    QMainWindow::keyPressEvent(e);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    RingTone::stop();
    m_engine->stop();
    e->accept();
}
