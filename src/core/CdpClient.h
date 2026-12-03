#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QUrl>

#include <functional>

class WsClient;

class CdpClient : public QObject {
    Q_OBJECT

public:
    explicit CdpClient(QObject *parent = nullptr);

    void connectTo(const QUrl &url);
    void disconnectFromHost();
    void send(const QString &method, const QJsonObject &params = QJsonObject(),
              std::function<void(const QJsonObject &)> callback = nullptr);
    bool isConnected() const;

signals:
    void connected();
    void disconnected();
    void event(const QString &method, const QJsonObject &params);
    void errorOccurred(const QString &error);

private:
    void onTextMessage(const QString &message);

    WsClient *m_ws;
    QHash<int, std::function<void(const QJsonObject &)>> m_pending;
    int m_nextId;
};
