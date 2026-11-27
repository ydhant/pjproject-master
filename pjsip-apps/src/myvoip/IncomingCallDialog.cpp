#include "IncomingCallDialog.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

IncomingCallDialog::IncomingCallDialog(const QString &caller, QWidget *parent)
    : QDialog(parent), m_caller(caller)
{
    setWindowTitle(QString::fromUtf8(u8"\u6765\u7535"));
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
    setModal(false);
    setFixedWidth(380);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(14);

    auto *title = new QLabel(QString::fromUtf8(u8"\u260E  \u6765\u7535"), this);
    title->setStyleSheet(QString::fromUtf8(u8"font-size:16px; font-weight:600; color:#1f2328;"));
    root->addWidget(title);

    auto *name = new QLabel(m_caller, this);
    name->setStyleSheet(QString::fromUtf8(u8"font-size:20px; font-weight:600; color:#0969da;"));
    name->setWordWrap(true);
    root->addWidget(name);

    auto *hint = new QLabel(QString::fromUtf8(u8"\u5BF9\u65B9\u6B63\u5728\u547C\u53EB\u4F60\u2026"), this);
    hint->setStyleSheet(QString::fromUtf8(u8"color:#656d76;"));
    root->addWidget(hint);

    auto *row = new QHBoxLayout;
    row->setSpacing(12);

    auto *rejectBtn = new QPushButton(QString::fromUtf8(u8"\u62D2\u63A5"), this);
    rejectBtn->setObjectName(QString::fromUtf8(u8"Danger"));
    rejectBtn->setMinimumHeight(36);
    auto *answerBtn = new QPushButton(QString::fromUtf8(u8"\u63A5\u542C"), this);
    answerBtn->setObjectName(QString::fromUtf8(u8"Primary"));
    answerBtn->setMinimumHeight(36);

    row->addWidget(rejectBtn, 1);
    row->addWidget(answerBtn, 2);
    root->addLayout(row);

    connect(answerBtn, &QPushButton::clicked, this, [this]() {
        m_answered = true;
        emit answered();
        accept();
    });
    connect(rejectBtn, &QPushButton::clicked, this, [this]() {
        emit rejected();
        reject();
    });
}

void IncomingCallDialog::markAnswered()
{
    m_answered = true;
}

void IncomingCallDialog::closeEvent(QCloseEvent *e)
{
    if (!m_answered)
        emit rejected();
    QDialog::closeEvent(e);
}
