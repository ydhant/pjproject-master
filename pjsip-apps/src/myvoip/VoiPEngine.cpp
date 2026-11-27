#include "VoiPEngine.h"

#include <QByteArray>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStringList>

#include <pjmedia.h>
#include <pjmedia-videodev/videodev.h>

VoiPEngine *VoiPEngine::s_engine = nullptr;

static QString pjStrToQ(const pj_str_t &s)
{
    if (!s.ptr || s.slen <= 0)
        return QString();
    return QString::fromUtf8(s.ptr, int(s.slen));
}

/** 取本机第一个非回环 IPv4，用于点对点模式下的 SIP URI。 */
static QString localIPv4()
{
    const QList<QHostAddress> addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress &a : addrs) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            return a.toString();
    }
    return QString::fromUtf8(u8"127.0.0.1");
}

VoiPEngine::VoiPEngine(QObject *parent)
    : QObject(parent)
{
    s_engine = this;
}

VoiPEngine::~VoiPEngine()
{
    stop();
    if (s_engine == this)
        s_engine = nullptr;
}

bool VoiPEngine::start(int port, QString *err)
{
    if (m_running)
        return true;

    pj_status_t st = pjsua_create();
    if (st != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"pjsua_create \u5931\u8D25 (%1)").arg(int(st));
        return false;
    }
    m_running = true;

    pjsua_config cfg;
    pjsua_config_default(&cfg);
    cfg.max_calls = 4;
    cfg.cb.on_incoming_call    = &VoiPEngine::onIncomingCall;
    cfg.cb.on_call_state       = &VoiPEngine::onCallState;
    cfg.cb.on_call_media_state = &VoiPEngine::onCallMediaState;
    cfg.cb.on_reg_state        = &VoiPEngine::onRegState;

    pjsua_logging_config lg;
    pjsua_logging_config_default(&lg);
    lg.console_level = 4;
    lg.cb = &VoiPEngine::onLogCb;
    lg.log_filename = pj_str(const_cast<char *>("myvoip_pjsua.log"));

    pjsua_media_config mc;
    pjsua_media_config_default(&mc);

    st = pjsua_init(&cfg, &lg, &mc);
    if (st == PJ_SUCCESS) {
        pjsua_transport_config tc;
        pjsua_transport_config_default(&tc);
        tc.port = (unsigned)port;
        st = pjsua_transport_create(PJSIP_TRANSPORT_UDP, &tc, nullptr);
    }
    if (st == PJ_SUCCESS)
        st = pjsua_start();

    if (st != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"pjsua \u521D\u59CB\u5316\u5931\u8D25 (%1)\uFF0C\u7AEF\u53E3 %2 \u53EF\u80FD\u88AB\u5360\u7528")
                            .arg(int(st)).arg(port);
        m_running = false;
        pjsua_destroy();
        return false;
    }

    return true;
}

void VoiPEngine::stop()
{
    if (!m_running)
        return;

    m_running = false;
    pjsua_call_hangup_all();
    pjsua_destroy();

    m_accId      = PJSUA_INVALID_ID;
    m_activeCall = PJSUA_INVALID_ID;
    m_audioSlot  = PJSUA_INVALID_ID;
    m_previewWid = PJSUA_INVALID_ID;
    m_previewHwnd = 0;
    m_registered = false;
    m_muted      = false;
}

bool VoiPEngine::registerAccount(const QString &server, const QString &user,
                                 const QString &pass, QString *err)
{
    if (!m_running) {
        if (err) *err = QString::fromUtf8(u8"pjsua \u5C1A\u672A\u542F\u52A8");
        return false;
    }
    if (user.trimmed().isEmpty()) {
        if (err) *err = QString::fromUtf8(u8"\u8D26\u53F7\u4E0D\u80FD\u4E3A\u7A7A");
        return false;
    }

    QString host = server.trimmed();
    if (host.startsWith(QString::fromUtf8(u8"sip:"), Qt::CaseInsensitive))
        host = host.mid(4);
    if (host.endsWith(QLatin1Char('/')))
        host.chop(1);

    QString sipUser = user.trimmed();
    if (sipUser.startsWith(QString::fromUtf8(u8"sip:"), Qt::CaseInsensitive))
        sipUser = sipUser.mid(4);
    if (sipUser.contains(QLatin1Char('@')))
        sipUser = sipUser.section(QLatin1Char('@'), 0, 0);

    const bool p2p = host.isEmpty();
    if (p2p)
        host = localIPv4();

    const QString idStr  = QString::fromUtf8(u8"sip:%1@%2").arg(sipUser, host);
    const QString regStr = p2p ? QString() : QString::fromUtf8(u8"sip:%1").arg(host);

    QByteArray bId   = idStr.toUtf8();
    QByteArray bReg  = regStr.toUtf8();
    QByteArray bUser = sipUser.toUtf8();
    QByteArray bPass = pass.toUtf8();

    if (m_accId != PJSUA_INVALID_ID) {
        pjsua_acc_del(m_accId);
        m_accId = PJSUA_INVALID_ID;
    }

    pjsua_acc_config acfg;
    pjsua_acc_config_default(&acfg);
    acfg.id      = pj_str(bId.data());

    if (!regStr.isEmpty())
        acfg.reg_uri = pj_str(bReg.data());
    else {
        acfg.reg_uri.ptr  = nullptr;
        acfg.reg_uri.slen = 0;
    }

    if (!pass.isEmpty() && !p2p) {
        acfg.cred_count = 1;
        acfg.cred_info[0].realm     = pj_str(const_cast<char *>("*"));
        acfg.cred_info[0].scheme    = pj_str(const_cast<char *>("digest"));
        acfg.cred_info[0].username  = pj_str(bUser.data());
        acfg.cred_info[0].data_type = PJSIP_CRED_DATA_PLAIN_PASSWD;
        acfg.cred_info[0].data      = pj_str(bPass.data());
    }

    pjsua_acc_id accId = PJSUA_INVALID_ID;
    pj_status_t st = pjsua_acc_add(&acfg, PJ_TRUE, &accId);
    if (st != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"\u6DFB\u52A0\u8D26\u53F7\u5931\u8D25 (%1)").arg(int(st));
        return false;
    }

    m_accId = accId;
    m_registered = p2p;   // 点对点模式没有注册服务器，直接算"\u5C31\u7EEA"

    if (p2p)
        emit registered(true, QString::fromUtf8(u8"\u70B9\u5BF9\u70B9\u6A21\u5F0F %1").arg(idStr));

    return true;
}

bool VoiPEngine::makeCall(const QString &uri, int *callId, QString *err)
{
    if (!m_running) {
        if (err) *err = QString::fromUtf8(u8"pjsua \u5C1A\u672A\u542F\u52A8");
        return false;
    }
    if (m_accId == PJSUA_INVALID_ID) {
        if (err) *err = QString::fromUtf8(u8"\u8FD8\u6CA1\u6709\u8D26\u53F7\uFF0C\u8BF7\u5148\u70B9\u201C\u6CE8\u518C\u201D");
        return false;
    }

    QByteArray b = uri.toUtf8();
    pj_str_t dst = pj_str(b.data());

    pjsua_call_setting cs;
    pjsua_call_setting_default(&cs);
    cs.vid_cnt = 1;

    pjsua_call_id cid = PJSUA_INVALID_ID;
    pj_status_t st = pjsua_call_make_call(m_accId, &dst, &cs, nullptr, nullptr, &cid);
    if (st != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"\u53D1\u8D77\u547C\u53EB\u5931\u8D25 (%1)").arg(int(st));
        return false;
    }

    m_activeCall = int(cid);
    if (callId) *callId = int(cid);
    return true;
}

void VoiPEngine::hangup(int callId)
{
    if (callId < 0)
        pjsua_call_hangup_all();
    else
        pjsua_call_hangup((pjsua_call_id)callId, 0, nullptr, nullptr);
}

void VoiPEngine::answer(int callId)
{
    pjsua_call_setting cs;
    pjsua_call_setting_default(&cs);
    cs.vid_cnt = 1;
    pjsua_call_answer2((pjsua_call_id)callId, &cs, 200, nullptr, nullptr);
    m_activeCall = callId;
}

void VoiPEngine::reject(int callId)
{
    pjsua_call_answer((pjsua_call_id)callId, 486, nullptr, nullptr);
}

void VoiPEngine::setMute(bool on)
{
    m_muted = on;
    if (m_audioSlot == PJSUA_INVALID_ID)
        return;

    if (on)
        pjsua_conf_disconnect(0, (pjsua_conf_port_id)m_audioSlot);
    else
        pjsua_conf_connect(0, (pjsua_conf_port_id)m_audioSlot);
}

bool VoiPEngine::startPreview(int w, int h, int fps, quintptr *hwnd, QString *err)
{
    if (!m_running) {
        if (err) *err = QString::fromUtf8(u8"pjsua \u5C1A\u672A\u542F\u52A8");
        return false;
    }

    if (m_previewWid != PJSUA_INVALID_ID)
        stopPreview();

    pjsua_vid_preview_param prm;
    pjsua_vid_preview_param_default(&prm);
    prm.show = PJ_TRUE;
    if (w > 0 && h > 0)
        pjmedia_format_init_video(&prm.format, PJMEDIA_FORMAT_I420,
                                  (unsigned)w, (unsigned)h,
                                  (unsigned)(fps > 0 ? fps : 15), 1);

    pj_status_t st = pjsua_vid_preview_start(0, &prm);
    if (st != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"\u6253\u5F00\u6444\u50CF\u5934\u5931\u8D25 (%1)").arg(int(st));
        return false;
    }

    m_previewWid = (int)pjsua_vid_preview_get_win(0);

    pjsua_vid_win_info wi;
    pj_bzero(&wi, sizeof(wi));
    if (pjsua_vid_win_get_info((pjsua_vid_win_id)m_previewWid, &wi) == PJ_SUCCESS) {
        m_previewHwnd = (quintptr)wi.hwnd.info.win.hwnd;
        pjsua_vid_win_set_show((pjsua_vid_win_id)m_previewWid, PJ_TRUE);
    }

    if (hwnd) *hwnd = m_previewHwnd;
    return true;
}

quintptr VoiPEngine::previewHwnd()
{
    if (m_previewWid == PJSUA_INVALID_ID)
        return 0;

    pjsua_vid_win_info wi;
    pj_bzero(&wi, sizeof(wi));
    if (pjsua_vid_win_get_info((pjsua_vid_win_id)m_previewWid, &wi) == PJ_SUCCESS)
        m_previewHwnd = (quintptr)wi.hwnd.info.win.hwnd;
    return m_previewHwnd;
}

void VoiPEngine::stopPreview()
{
    if (m_previewWid != PJSUA_INVALID_ID) {
        pjsua_vid_preview_stop(0);
        m_previewWid = PJSUA_INVALID_ID;
        m_previewHwnd = 0;
    }
}

bool VoiPEngine::remoteVideoHwnd(int callId, quintptr *hwnd, QString *err)
{
    if (hwnd) *hwnd = 0;

    pjsua_call_info ci;
    if (pjsua_call_get_info((pjsua_call_id)callId, &ci) != PJ_SUCCESS) {
        if (err) *err = QString::fromUtf8(u8"\u53D6\u547C\u53EB\u4FE1\u606F\u5931\u8D25");
        return false;
    }

    for (unsigned i = 0; i < ci.media_cnt; ++i) {
        const pjsua_call_media_info &m = ci.media[i];
        if (m.type != PJMEDIA_TYPE_VIDEO)
            continue;
        if ((m.dir & PJMEDIA_DIR_DECODING) == 0)
            continue;
        if (m.status != PJSUA_CALL_MEDIA_ACTIVE)
            continue;

        pjsua_vid_win_id wid = m.stream.vid.win_in;
        if (wid == PJSUA_INVALID_ID)
            continue;

        pjsua_vid_win_info wi;
        pj_bzero(&wi, sizeof(wi));
        if (pjsua_vid_win_get_info(wid, &wi) != PJ_SUCCESS)
            continue;
        if (!wi.hwnd.info.win.hwnd)
            continue;

        pjsua_vid_win_set_show(wid, PJ_TRUE);
        if (hwnd) *hwnd = (quintptr)wi.hwnd.info.win.hwnd;
        return true;
    }

    if (err) *err = QString::fromUtf8(u8"\u6CA1\u6709\u6D3B\u52A8\u7684\u8FDC\u7AEF\u89C6\u9891\u6D41");
    return false;
}

bool VoiPEngine::applyStreamSize(int w, int h, QString *err)
{
    static const char *kIds[] = {
        "H264/90000", "H264", "VP8/90000", "VP8", "VP9/90000", "VP9"
    };

    int applied = 0;
    for (const char *id : kIds) {
        pj_str_t cid = pj_str(const_cast<char *>(id));
        pjmedia_vid_codec_param p;
        pj_bzero(&p, sizeof(p));
        if (pjsua_vid_codec_get_param(&cid, &p) != PJ_SUCCESS)
            continue;

        p.enc_fmt.det.vid.size.w = (pj_uint32_t)w;
        p.enc_fmt.det.vid.size.h = (pj_uint32_t)h;
        p.dec_fmt.det.vid.size.w = (pj_uint32_t)w;
        p.dec_fmt.det.vid.size.h = (pj_uint32_t)h;
        p.ignore_fmtp = PJ_TRUE;

        if (pjsua_vid_codec_set_param(&cid, &p) == PJ_SUCCESS)
            ++applied;
    }

    if (applied == 0) {
        if (err) *err = QString::fromUtf8(u8"\u5F53\u524D\u6784\u5EFA\u91CC\u6CA1\u6709\u53EF\u7528\u7684\u89C6\u9891\u7F16\u7801\u5668\uFF08\u9700\u8981 openh264 / libvpx\uFF09\uFF0C"
            "\u6240\u4EE5\u65E0\u6CD5\u5207\u6362\u89C6\u9891\u5206\u8FA8\u7387\u3002\u97F3\u9891\u548C\u672C\u5730\u9884\u89C8\u4E0D\u53D7\u5F71\u54CD\u3002");
        return false;
    }

    if (m_activeCall != PJSUA_INVALID_ID) {
        pjsua_call_setting cs;
        pjsua_call_setting_default(&cs);
        cs.vid_cnt = 1;
        pjsua_call_reinvite2((pjsua_call_id)m_activeCall, &cs, nullptr);
    }
    return true;
}

bool VoiPEngine::hasVideoCodec()
{
    static const char *kIds[] = {
        "H264/90000", "H264", "VP8/90000", "VP8", "VP9/90000", "VP9"
    };
    for (const char *id : kIds) {
        pj_str_t cid = pj_str(const_cast<char *>(id));
        pjmedia_vid_codec_param p;
        pj_bzero(&p, sizeof(p));
        if (pjsua_vid_codec_get_param(&cid, &p) == PJ_SUCCESS)
            return true;
    }
    return false;
}

/* ---------------- pjsua 回调（pjsua 线程） ---------------- */

void VoiPEngine::onIncomingCall(pjsua_acc_id, pjsua_call_id callId,
                                pjsip_rx_data *)
{
    if (!s_engine || !s_engine->m_running)
        return;

    pjsua_call_info ci;
    if (pjsua_call_get_info(callId, &ci) != PJ_SUCCESS)
        return;

    emit s_engine->incomingCall((int)callId, pjStrToQ(ci.remote_info));
}

void VoiPEngine::onCallState(pjsua_call_id callId, pjsip_event *)
{
    if (!s_engine || !s_engine->m_running)
        return;

    pjsua_call_info ci;
    if (pjsua_call_get_info(callId, &ci) != PJ_SUCCESS)
        return;

    const QString remote = pjStrToQ(ci.remote_info);
    const QString state  = pjStrToQ(ci.state_text);

    emit s_engine->callState((int)callId, state, remote);

    if (ci.state == PJSIP_INV_STATE_DISCONNECTED) {
        emit s_engine->callEnded((int)callId, remote, (int)ci.last_status);
    } else if (ci.state == PJSIP_INV_STATE_CONFIRMED) {
        s_engine->m_activeCall = (int)callId;
    }
}

void VoiPEngine::onCallMediaState(pjsua_call_id callId)
{
    if (!s_engine || !s_engine->m_running)
        return;

    pjsua_call_info ci;
    if (pjsua_call_get_info(callId, &ci) != PJ_SUCCESS)
        return;

    for (unsigned i = 0; i < ci.media_cnt; ++i) {
        const pjsua_call_media_info &m = ci.media[i];
        if (m.type == PJMEDIA_TYPE_AUDIO && m.status == PJSUA_CALL_MEDIA_ACTIVE) {
            pjsua_conf_connect(m.stream.aud.conf_slot, 0);
            if (!s_engine->m_muted)
                pjsua_conf_connect(0, m.stream.aud.conf_slot);
            s_engine->m_audioSlot = (int)m.stream.aud.conf_slot;
        }
    }

    s_engine->m_activeCall = (int)callId;
    emit s_engine->mediaActive((int)callId);
}

void VoiPEngine::onRegState(pjsua_acc_id accId)
{
    if (!s_engine || !s_engine->m_running)
        return;

    pjsua_acc_info ai;
    if (pjsua_acc_get_info(accId, &ai) != PJ_SUCCESS)
        return;

    const bool ok = ai.has_registration && ai.status >= 200 && ai.status < 300;
    s_engine->m_registered = ok;

    QString text = QString::fromUtf8(u8"%1 %2").arg(int(ai.status)).arg(pjStrToQ(ai.status_text));
    if (!ai.has_registration)
        text = QString::fromUtf8(u8"\u672A\u6CE8\u518C");

    emit s_engine->registered(ok, text);
}

void VoiPEngine::onLogCb(int level, const char *data, int len)
{
    if (!s_engine || !s_engine->m_running || !data || len <= 0)
        return;

    QString line = QString::fromUtf8(data, len);
    line = line.trimmed();
    if (line.isEmpty())
        return;

    emit s_engine->logLine(QString::fromUtf8(u8"[%1] %2").arg(level).arg(line));
}
