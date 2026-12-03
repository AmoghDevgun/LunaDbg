#pragma once

#include <QFile>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class CdpClient;

class Recorder : public QObject {
    Q_OBJECT

public:
    struct Field {
        QString name;
        QString expression;
    };

    explicit Recorder(QObject *parent = nullptr);

    void setClient(CdpClient *client);
    bool start(const QString &outputPath, const QVector<Field> &fields,
               const QString &urlRegex, int line, int column,
               const QString &searchNeedle);
    void stop();
    bool isRecording() const;

signals:
    void log(const QString &text);
    void recorded(int seq);
    void breakpointSet();
    void finished();

private:
    void onEvent(const QString &method, const QJsonObject &params);
    void onPaused(const QJsonObject &params);
    void resume();
    void setBreakpointByUrl(const QString &urlRegex, int line, int column);
    void searchScript(const QString &scriptId, const QString &url);
    void setBreakpointAt(const QString &scriptId, int line, int column);
    void writeRecord();

    CdpClient *m_client;
    QFile m_file;
    QVector<Field> m_fields;
    QString m_urlRegex;
    QString m_searchNeedle;
    int m_line;
    int m_column;
    QStringList m_breakpointIds;
    QJsonObject m_record;
    int m_seq;
    int m_pending;
    QString m_callFrameId;
    bool m_recording;
};
