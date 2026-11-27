#pragma once

#include <QDateTime>
#include <QHash>
#include <QMainWindow>
#include <QPointer>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;

class IncomingCallDialog;
class VoiPEngine;
class VideoHost;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void bootEngine();
    void onRegisterClicked();
    void onCallClicked();
    void onHangupClicked();
    void onMuteToggled(bool on);
    void onResolutionChanged(int index);
    void onToggleFullscreen();

    void onRegistered(bool ok, const QString &status);
    void onIncoming(int callId, const QString &remote);
    void onCallState(int callId, const QString &stateText, const QString &remote);
    void onMediaActive(int callId);
    void onCallEnded(int callId, const QString &remote, int lastStatus);
    void onTick();

    void onAddContact();
    void onRemoveContact();
    void onContactActivated(QListWidgetItem *item);
    void onClearHistory();

private:
    QWidget *buildHeader();
    QWidget *buildSidebar();
    QWidget *buildVideoArea();
    QWidget *buildCallBar();
    void refreshHistoryTable();
    void appendLog(const QString &line);
    void setRegPill(const QString &text, const QString &kind);
    void finalizeCall(int callId, int lastStatus);
    void attachRemoteVideo(int callId, int retry = 0);
    void attachPreviewWithRetry(int retry = 0);
    static QString humanState(const QString &state);

    struct CallCtx {
        QString   peer;
        QDateTime start;
        QDateTime answeredAt;
        bool      incoming = false;
        bool      answered = false;
    };

    VoiPEngine *m_engine = nullptr;

    QLineEdit   *m_server  = nullptr;
    QLineEdit   *m_user    = nullptr;
    QLineEdit   *m_pass    = nullptr;
    QSpinBox    *m_port    = nullptr;
    QPushButton *m_regBtn  = nullptr;
    QLabel      *m_regPill = nullptr;

    QListWidget  *m_contacts     = nullptr;
    QTableWidget *m_historyTable = nullptr;

    VideoHost *m_remote = nullptr;
    VideoHost *m_local  = nullptr;

    QWidget *m_headerBar = nullptr;
    QWidget *m_sideBar   = nullptr;
    QWidget *m_callBar   = nullptr;
    QPlainTextEdit *m_logView = nullptr;

    QLineEdit   *m_uri      = nullptr;
    QPushButton *m_callBtn  = nullptr;
    QPushButton *m_hangBtn  = nullptr;
    QPushButton *m_muteBtn  = nullptr;
    QPushButton *m_fullBtn  = nullptr;
    QComboBox   *m_resCombo = nullptr;
    QLabel      *m_durLabel = nullptr;
    QLabel      *m_state    = nullptr;

    QTimer *m_timer = nullptr;

    QHash<int, CallCtx> m_calls;
    QPointer<IncomingCallDialog> m_incomingDlg;
    int  m_incomingCallId = -1;
    bool m_fullscreen = false;
};
