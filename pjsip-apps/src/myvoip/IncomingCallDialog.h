#pragma once

#include <QDialog>

class IncomingCallDialog : public QDialog
{
    Q_OBJECT
public:
    explicit IncomingCallDialog(const QString &caller, QWidget *parent = nullptr);

    void markAnswered();

signals:
    void answered();
    void rejected();

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    bool m_answered = false;
    QString m_caller;
};
