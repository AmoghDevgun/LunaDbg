#pragma once

#include <QJsonArray>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class ChromeLauncher;
class CdpClient;
class Recorder;

class RecorderPanel : public QWidget {
    Q_OBJECT

public:
    explicit RecorderPanel(QWidget *parent = nullptr);

private:
    void browseChrome();
    void startChrome();
    void stopChrome();
    void attach();
    void navigate();
    void startRecording();
    void stopRecording();
    void fillTargets(const QJsonArray &targets);
    void appendLog(const QString &text);
    void updateCount(int seq);
    void writeSession();

    QLineEdit *m_chromePath;
    QSpinBox *m_port;
    QCheckBox *m_headless;
    QComboBox *m_targets;
    QLineEdit *m_navigateUrl;
    QLineEdit *m_urlRegex;
    QSpinBox *m_line;
    QSpinBox *m_column;
    QLineEdit *m_needle;
    QLineEdit *m_fields;
    QLineEdit *m_output;
    QPushButton *m_recordButton;
    QLabel *m_count;
    QLineEdit *m_outcome;
    int m_lastSeq;
    QPlainTextEdit *m_log;

    ChromeLauncher *m_launcher;
    CdpClient *m_cdp;
    Recorder *m_recorder;
};
