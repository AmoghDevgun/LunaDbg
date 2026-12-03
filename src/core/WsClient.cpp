#include "WsClient.h"

#include <QRandomGenerator>
#include <QTcpSocket>

WsClient::WsClient(QObject *parent) : QObject(parent) {
    m_socket = new QTcpSocket(this);
    m_handshaking = false;
    m_connected = false;

    connect(m_socket, &QTcpSocket::connected, this, &WsClient::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &WsClient::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        if (m_connected) {
            m_connected = false;
            emit disconnected();
        }
    });
    connect(m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(m_socket->errorString());
    });
}

void WsClient::connectToUrl(const QUrl &url) {
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();

    m_buffer.clear();
    m_fragments.clear();
    m_handshaking = true;
    m_connected = false;
    m_host = url.host();
    m_path = url.path().toUtf8();
    if (m_path.isEmpty())
        m_path = "/";
    if (url.hasQuery())
        m_path += '?' + url.query().toUtf8();

    const int port = url.port(80);
    m_socket->connectToHost(m_host, quint16(port));
}

void WsClient::onConnected() {
    QByteArray nonce(16, 0);
    for (int i = 0; i < nonce.size(); ++i)
        nonce[i] = char(QRandomGenerator::global()->bounded(256));

    const int port = m_socket->peerPort();
    QByteArray hostHeader = m_host.toUtf8();
    if (port != 80)
        hostHeader += ':' + QByteArray::number(port);

    QByteArray request;
    request += "GET " + m_path + " HTTP/1.1\r\n";
    request += "Host: " + hostHeader + "\r\n";
    request += "Upgrade: websocket\r\n";
    request += "Connection: Upgrade\r\n";
    request += "Sec-WebSocket-Key: " + nonce.toBase64() + "\r\n";
    request += "Sec-WebSocket-Version: 13\r\n";
    request += "\r\n";

    m_socket->write(request);
}

void WsClient::onReadyRead() {
    m_buffer += m_socket->readAll();

    if (m_handshaking)
        processHandshake();
    if (!m_handshaking)
        processFrames();
}

void WsClient::processHandshake() {
    const int end = m_buffer.indexOf("\r\n\r\n");
    if (end < 0)
        return;

    const QByteArray header = m_buffer.left(end);
    m_buffer.remove(0, end + 4);

    if (!header.startsWith("HTTP/1.1 101")) {
        m_handshaking = false;
        emit errorOccurred(QStringLiteral("WebSocket handshake failed"));
        m_socket->disconnectFromHost();
        return;
    }

    m_handshaking = false;
    m_connected = true;
    emit connected();
}

void WsClient::processFrames() {
    while (true) {
        if (m_buffer.size() < 2)
            return;

        const uchar first = uchar(m_buffer.at(0));
        const uchar second = uchar(m_buffer.at(1));
        const bool fin = (first & 0x80) != 0;
        const char opcode = char(first & 0x0F);
        const bool masked = (second & 0x80) != 0;
        quint64 length = quint64(second & 0x7F);
        int pos = 2;

        if (length == 126) {
            if (m_buffer.size() < pos + 2)
                return;
            length = (quint64(uchar(m_buffer.at(pos))) << 8)
                     | quint64(uchar(m_buffer.at(pos + 1)));
            pos += 2;
        } else if (length == 127) {
            if (m_buffer.size() < pos + 8)
                return;
            length = 0;
            for (int i = 0; i < 8; ++i)
                length = (length << 8) | quint64(uchar(m_buffer.at(pos + i)));
            pos += 8;
        }

        QByteArray mask;
        if (masked) {
            if (m_buffer.size() < pos + 4)
                return;
            mask = m_buffer.mid(pos, 4);
            pos += 4;
        }

        if (quint64(m_buffer.size()) < quint64(pos) + length)
            return;

        QByteArray payload = m_buffer.mid(pos, int(length));
        m_buffer.remove(0, pos + int(length));

        if (masked) {
            for (int i = 0; i < payload.size(); ++i)
                payload[i] = char(payload.at(i) ^ mask.at(i % 4));
        }

        if (opcode == 0x0) {
            m_fragments += payload;
            if (fin) {
                emit textMessage(QString::fromUtf8(m_fragments));
                m_fragments.clear();
            }
        } else if (opcode == 0x1) {
            if (fin) {
                emit textMessage(QString::fromUtf8(payload));
            } else {
                m_fragments = payload;
            }
        } else if (opcode == 0x8) {
            m_socket->disconnectFromHost();
            return;
        } else if (opcode == 0x9) {
            sendFrame(0xA, payload);
        }
    }
}

void WsClient::sendText(const QString &text) {
    sendFrame(0x1, text.toUtf8());
}

void WsClient::sendFrame(char opcode, const QByteArray &payload) {
    QByteArray frame;
    frame.append(char(0x80 | uchar(opcode)));

    const int length = payload.size();
    if (length < 126) {
        frame.append(char(0x80 | length));
    } else if (length <= 0xFFFF) {
        frame.append(char(0x80 | 126));
        frame.append(char((length >> 8) & 0xFF));
        frame.append(char(length & 0xFF));
    } else {
        frame.append(char(0x80 | 127));
        for (int i = 7; i >= 0; --i)
            frame.append(char((quint64(length) >> (i * 8)) & 0xFF));
    }

    QByteArray mask(4, 0);
    const quint32 random = QRandomGenerator::global()->generate();
    for (int i = 0; i < 4; ++i)
        mask[i] = char((random >> (i * 8)) & 0xFF);
    frame.append(mask);

    for (int i = 0; i < payload.size(); ++i)
        frame.append(char(payload.at(i) ^ mask.at(i % 4)));

    m_socket->write(frame);
}

void WsClient::close() {
    if (m_socket->state() == QAbstractSocket::ConnectedState)
        sendFrame(0x8, QByteArray());
    m_socket->disconnectFromHost();
}

bool WsClient::isConnected() const {
    return m_connected;
}
