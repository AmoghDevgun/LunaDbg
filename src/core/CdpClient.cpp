#include "CdpClient.h"

#include "WsClient.h"

#include <QJsonDocument>

CdpClient::CdpClient(QObject *parent) : QObject(parent) {
    m_ws = new WsClient(this);
    m_nextId = 1;

    connect(m_ws, &WsClient::connected, this, &CdpClient::connected);
    connect(m_ws, &WsClient::disconnected, this, [this] {
        m_pending.clear();
        emit disconnected();
    });
    connect(m_ws, &WsClient::errorOccurred, this, &CdpClient::errorOccurred);
    connect(m_ws, &WsClient::textMessage, this, &CdpClient::onTextMessage);
}

void CdpClient::connectTo(const QUrl &url) {
    m_ws->connectToUrl(url);
}

void CdpClient::disconnectFromHost() {
    m_ws->close();
}

void CdpClient::send(const QString &method, const QJsonObject &params,
                     std::function<void(const QJsonObject &)> callback) {
    const int id = m_nextId++;

    QJsonObject request;
    request.insert(QStringLiteral("id"), id);
    request.insert(QStringLiteral("method"), method);
    request.insert(QStringLiteral("params"), params);

    if (callback)
        m_pending.insert(id, callback);

    m_ws->sendText(QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact)));
}

void CdpClient::onTextMessage(const QString &message) {
    const QJsonObject object = QJsonDocument::fromJson(message.toUtf8()).object();

    if (object.contains(QStringLiteral("id"))) {
        const int id = object.value(QStringLiteral("id")).toInt();
        const auto callback = m_pending.take(id);
        if (callback)
            callback(object);
        return;
    }

    const QString method = object.value(QStringLiteral("method")).toString();
    const QJsonObject params = object.value(QStringLiteral("params")).toObject();
    emit event(method, params);
}

bool CdpClient::isConnected() const {
    return m_ws->isConnected();
}
