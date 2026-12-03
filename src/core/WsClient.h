#pragma once

#include <QByteArray>
#include <QObject>
#include <QUrl>

class QTcpSocket;

class WsClient : public QObject {
    Q_OBJECT

public:
    explicit WsClient(QObject *parent = nullptr);

    void connectToUrl(const QUrl &url);
    void sendText(const QString &text);
    void close();
    bool isConnected() const;

signals:
    void connected();
    void disconnected();
    void textMessage(const QString &message);
    void errorOccurred(const QString &error);

private:
    void onConnected();
    void onReadyRead();
    void processHandshake();
    void processFrames();
    void sendFrame(char opcode, const QByteArray &payload);

    QTcpSocket *m_socket;
    QByteArray m_buffer;
    QByteArray m_fragments;
    QByteArray m_path;
    QString m_host;
    bool m_handshaking;
    bool m_connected;
};
