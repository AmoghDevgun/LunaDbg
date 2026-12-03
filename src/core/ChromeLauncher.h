#pragma once

#include <QJsonArray>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QProcess;
class QTimer;

class ChromeLauncher : public QObject {
    Q_OBJECT

public:
    explicit ChromeLauncher(QObject *parent = nullptr);

    static QString detectChrome();

    void start(const QString &binary, int port, bool headless);
    void stop();
    void fetchTargets();
    bool isRunning() const;

signals:
    void started();
    void stopped();
    void targetsReady(const QJsonArray &targets);
    void errorOccurred(const QString &error);

private:
    void poll();

    QProcess *m_process;
    QNetworkAccessManager *m_network;
    QTimer *m_pollTimer;
    int m_port;
    int m_attempts;
    bool m_ready;
    bool m_stopping;
};
