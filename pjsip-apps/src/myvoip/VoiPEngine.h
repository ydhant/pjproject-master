#pragma once

#include <QObject>
#include <QString>

#include <pjsua-lib/pjsua.h>

/**
 * pjsua 的薄封装：
 *  - 初始化 / 注册 / 呼叫 / 接听 / 挂断 / 静音
 *  - 本地预览、远端视频句柄
 *  - 视频码率画面尺寸（分辨率）切换
 *
 * pjsua 的回调跑在它自己的线程里，所以这里只发信号，
 * UI 线程再通过队列连接处理，避免跨线程操作控件。
 */
class VoiPEngine : public QObject
{
    Q_OBJECT
public:
    explicit VoiPEngine(QObject *parent = nullptr);
    ~VoiPEngine() override;

    static VoiPEngine *engine() { return s_engine; }

    bool start(int port, QString *err);
    void stop();
    bool isStarted() const { return m_running; }

    bool registerAccount(const QString &server, const QString &user,
                         const QString &pass, QString *err);
    bool makeCall(const QString &uri, int *callId, QString *err);
    void hangup(int callId = -1);
    void answer(int callId);
    void reject(int callId);

    bool isRegistered() const { return m_registered; }
    bool isMuted() const { return m_muted; }
    void setMute(bool on);

    bool startPreview(int w, int h, int fps, quintptr *hwnd, QString *err);
    void stopPreview();
    bool remoteVideoHwnd(int callId, quintptr *hwnd, QString *err);
    quintptr previewHwnd();

    bool applyStreamSize(int w, int h, QString *err);
    bool hasVideoCodec();

signals:
    void logLine(const QString &line);
    void registered(bool ok, const QString &status);
    void incomingCall(int callId, const QString &remote);
    void callState(int callId, const QString &stateText, const QString &remote);
    void mediaActive(int callId);
    void callEnded(int callId, const QString &remote, int lastStatus);

private:
    static void onIncomingCall(pjsua_acc_id accId, pjsua_call_id callId,
                               pjsip_rx_data *rdata);
    static void onCallState(pjsua_call_id callId, pjsip_event *e);
    static void onCallMediaState(pjsua_call_id callId);
    static void onRegState(pjsua_acc_id accId);
    static void onLogCb(int level, const char *data, int len);

    static VoiPEngine *s_engine;

    bool  m_running    = false;
    bool  m_registered = false;
    bool  m_muted      = false;
    int   m_accId      = PJSUA_INVALID_ID;
    int   m_activeCall = PJSUA_INVALID_ID;
    int   m_audioSlot  = PJSUA_INVALID_ID;

    int      m_previewWid = PJSUA_INVALID_ID;
    quintptr m_previewHwnd = 0;
};
