#include "Recorder.h"

#include "CdpClient.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>

Recorder::Recorder(QObject *parent) : QObject(parent) {
    m_client = nullptr;
    m_line = 0;
    m_column = 0;
    m_seq = 0;
    m_pending = 0;
    m_recording = false;
}

void Recorder::setClient(CdpClient *client) {
    if (m_client)
        disconnect(m_client, nullptr, this, nullptr);

    m_client = client;
    if (m_client) {
        connect(m_client, &CdpClient::event, this, &Recorder::onEvent);
        connect(m_client, &CdpClient::disconnected, this, [this] {
            if (m_recording)
                stop();
        });
    }
}

bool Recorder::start(const QString &outputPath, const QVector<Field> &fields,
                     const QString &urlRegex, int line, int column,
                     const QString &searchNeedle) {
    if (!m_client || !m_client->isConnected()) {
        emit log(QStringLiteral("not attached to a target"));
        return false;
    }

    stop();

    QDir().mkpath(QFileInfo(outputPath).absolutePath());
    m_file.setFileName(outputPath);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit log(QStringLiteral("cannot write %1").arg(outputPath));
        return false;
    }

    m_fields = fields;
    m_urlRegex = urlRegex;
    m_line = line;
    m_column = column;
    m_searchNeedle = searchNeedle;
    m_seq = 0;
    m_pending = 0;
    m_recording = true;

    m_client->send(QStringLiteral("Runtime.enable"));
    m_client->send(QStringLiteral("Page.enable"));

    m_client->send(QStringLiteral("Debugger.enable"), QJsonObject(),
                   [this](const QJsonObject &response) {
                       if (response.contains(QStringLiteral("error"))) {
                           emit log(QStringLiteral("Debugger.enable failed: %1")
                                        .arg(response.value(QStringLiteral("error"))
                                                 .toObject()
                                                 .value(QStringLiteral("message"))
                                                 .toString()));
                           return;
                       }

                       if (m_searchNeedle.isEmpty()) {
                           setBreakpointByUrl(m_urlRegex, m_line, m_column);
                           emit log(QStringLiteral("breakpoint on /%1/ line %2")
                                        .arg(m_urlRegex)
                                        .arg(m_line));
                       } else {
                           emit log(QStringLiteral("searching scripts for \"%1\"")
                                        .arg(m_searchNeedle));
                       }
                   });

    emit log(QStringLiteral("recording to %1").arg(outputPath));
    return true;
}

void Recorder::stop() {
    if (!m_recording) {
        if (m_file.isOpen())
            m_file.close();
        return;
    }

    m_recording = false;

    for (const QString &id : m_breakpointIds) {
        QJsonObject params;
        params.insert(QStringLiteral("breakpointId"), id);
        m_client->send(QStringLiteral("Debugger.removeBreakpoint"), params);
    }
    m_breakpointIds.clear();

    m_client->send(QStringLiteral("Debugger.resume"));
    m_client->send(QStringLiteral("Debugger.disable"));

    if (m_file.isOpen()) {
        m_file.flush();
        m_file.close();
    }

    m_searchNeedle.clear();
    emit log(QStringLiteral("recording stopped (%1 instructions)").arg(m_seq));
    emit finished();
}

bool Recorder::isRecording() const {
    return m_recording;
}

void Recorder::onEvent(const QString &method, const QJsonObject &params) {
    if (!m_recording)
        return;

    if (method == QStringLiteral("Debugger.paused")) {
        onPaused(params);
    } else if (method == QStringLiteral("Debugger.scriptParsed")
               && !m_searchNeedle.isEmpty()) {
        const QString scriptId = params.value(QStringLiteral("scriptId")).toString();
        const QString url = params.value(QStringLiteral("url")).toString();
        searchScript(scriptId, url);
    }
}

void Recorder::onPaused(const QJsonObject &params) {
    const QJsonArray frames = params.value(QStringLiteral("callFrames")).toArray();
    if (frames.isEmpty()) {
        resume();
        return;
    }

    const QJsonObject frame = frames.at(0).toObject();
    m_callFrameId = frame.value(QStringLiteral("callFrameId")).toString();

    m_record = QJsonObject();
    m_record.insert(QStringLiteral("t"), QStringLiteral("ins"));
    m_record.insert(QStringLiteral("seq"), m_seq + 1);

    const QString reason = params.value(QStringLiteral("reason")).toString();
    if (!reason.isEmpty())
        m_record.insert(QStringLiteral("reason"), reason);

    QJsonObject vals;
    m_pending = m_fields.size();

    if (m_pending == 0) {
        writeRecord();
        resume();
        return;
    }

    for (const Field &field : m_fields) {
        QJsonObject evalParams;
        evalParams.insert(QStringLiteral("callFrameId"), m_callFrameId);
        evalParams.insert(QStringLiteral("expression"), field.expression);
        evalParams.insert(QStringLiteral("returnByValue"), true);
        evalParams.insert(QStringLiteral("silent"), true);

        m_client->send(QStringLiteral("Debugger.evaluateOnCallFrame"), evalParams,
                       [this, field](const QJsonObject &response) {
                           QJsonValue value;
                           if (response.contains(QStringLiteral("result"))) {
                               const QJsonObject result =
                                   response.value(QStringLiteral("result")).toObject();
                               value = result.value(QStringLiteral("result"))
                                           .toObject()
                                           .value(QStringLiteral("value"));
                           }

                           m_record.insert(field.name, value);
                           m_pending--;

                           if (m_pending == 0) {
                               writeRecord();
                               resume();
                           }
                       });
    }
}

void Recorder::resume() {
    if (m_client && m_client->isConnected())
        m_client->send(QStringLiteral("Debugger.resume"));
}

void Recorder::setBreakpointByUrl(const QString &urlRegex, int line, int column) {
    QJsonObject params;
    params.insert(QStringLiteral("lineNumber"), line);
    params.insert(QStringLiteral("columnNumber"), column);
    params.insert(QStringLiteral("urlRegex"), urlRegex);

    m_client->send(QStringLiteral("Debugger.setBreakpointByUrl"), params,
                   [this](const QJsonObject &response) {
                       const QJsonObject result =
                           response.value(QStringLiteral("result")).toObject();
                       const QString id =
                           result.value(QStringLiteral("breakpointId")).toString();
                       if (!id.isEmpty()) {
                           m_breakpointIds.append(id);
                           emit breakpointSet();
                       }
                   });
}

void Recorder::searchScript(const QString &scriptId, const QString &url) {
    QJsonObject params;
    params.insert(QStringLiteral("scriptId"), scriptId);

    m_client->send(QStringLiteral("Debugger.getScriptSource"), params,
                   [this, scriptId, url](const QJsonObject &response) {
                       if (!m_recording || m_searchNeedle.isEmpty())
                           return;

                       const QString source = response.value(QStringLiteral("result"))
                                                  .toObject()
                                                  .value(QStringLiteral("scriptSource"))
                                                  .toString();
                       const int index = source.indexOf(m_searchNeedle);
                       if (index < 0)
                           return;

                       const int pre = source.left(index).count(QLatin1Char('\n'));
                       const int lastNewline = source.lastIndexOf(QLatin1Char('\n'), index);
                       const int column = index - lastNewline - 1;

                       emit log(QStringLiteral("found in %1 at line %2").arg(url).arg(pre));
                       if (url.isEmpty()) {
                           setBreakpointAt(scriptId, pre, column);
                       } else {
                           QJsonObject params;
                           params.insert(QStringLiteral("lineNumber"), pre);
                           params.insert(QStringLiteral("columnNumber"), column);
                           params.insert(QStringLiteral("url"), url);
                           m_client->send(QStringLiteral("Debugger.setBreakpointByUrl"), params,
                                          [this](const QJsonObject &bpResponse) {
                                              const QString id =
                                                  bpResponse.value(QStringLiteral("result"))
                                                      .toObject()
                                                      .value(QStringLiteral("breakpointId"))
                                                      .toString();
                                              if (!id.isEmpty()) {
                                                  m_breakpointIds.append(id);
                                                  emit breakpointSet();
                                              }
                                          });
                       }
                       m_searchNeedle.clear();
                   });
}

void Recorder::setBreakpointAt(const QString &scriptId, int line, int column) {
    QJsonObject location;
    location.insert(QStringLiteral("scriptId"), scriptId);
    location.insert(QStringLiteral("lineNumber"), line);
    location.insert(QStringLiteral("columnNumber"), column);

    QJsonObject params;
    params.insert(QStringLiteral("location"), location);

    m_client->send(QStringLiteral("Debugger.setBreakpoint"), params,
                   [this](const QJsonObject &response) {
                       const QString id = response.value(QStringLiteral("result"))
                                              .toObject()
                                              .value(QStringLiteral("breakpointId"))
                                              .toString();
                       if (!id.isEmpty()) {
                           m_breakpointIds.append(id);
                           emit breakpointSet();
                       }
                   });
}

void Recorder::writeRecord() {
    ++m_seq;
    m_record.insert(QStringLiteral("seq"), m_seq);

    if (m_file.isOpen()) {
        m_file.write(QJsonDocument(m_record).toJson(QJsonDocument::Compact));
        m_file.write("\n");
        m_file.flush();
    }

    emit recorded(m_seq);
}
