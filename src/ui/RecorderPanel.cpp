#include "RecorderPanel.h"

#include "core/CdpClient.h"
#include "core/ChromeLauncher.h"
#include "core/Recorder.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFontDatabase>
#include <QGridLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

RecorderPanel::RecorderPanel(QWidget *parent) : QWidget(parent) {
    m_launcher = new ChromeLauncher(this);
    m_cdp = new CdpClient(this);
    m_recorder = new Recorder(this);
    m_recorder->setClient(m_cdp);
    m_lastSeq = 0;

    m_chromePath = new QLineEdit(ChromeLauncher::detectChrome(), this);
    auto *browseButton = new QPushButton(QStringLiteral("Browse"), this);
    m_port = new QSpinBox(this);
    m_port->setRange(1, 65535);
    m_port->setValue(9222);
    m_headless = new QCheckBox(QStringLiteral("headless"), this);
    m_headless->setChecked(true);
    auto *startButton = new QPushButton(QStringLiteral("Start Chrome"), this);
    auto *stopButton = new QPushButton(QStringLiteral("Stop"), this);
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh targets"), this);

    m_targets = new QComboBox(this);
    m_targets->setMinimumWidth(400);
    auto *attachButton = new QPushButton(QStringLiteral("Attach"), this);

    m_navigateUrl = new QLineEdit(this);
    m_navigateUrl->setPlaceholderText(QStringLiteral("http:// or file:// URL"));
    auto *navigateButton = new QPushButton(QStringLiteral("Navigate"), this);

    m_urlRegex = new QLineEdit(QStringLiteral(".*"), this);
    m_line = new QSpinBox(this);
    m_line->setRange(0, 1000000);
    m_column = new QSpinBox(this);
    m_column->setRange(0, 1000000);
    m_needle = new QLineEdit(this);
    m_needle->setPlaceholderText(QStringLiteral("or search scripts for text"));

    m_fields = new QLineEdit(QStringLiteral("pc=pc, op=op, args=args, regs=regs"), this);
    m_output = new QLineEdit(QStringLiteral("traces/recording.jsonl"), this);
    m_outcome = new QLineEdit(this);
    m_outcome->setPlaceholderText(QStringLiteral("optional outcome / HTTP result"));
    auto *outputButton = new QPushButton(QStringLiteral("..."), this);

    m_recordButton = new QPushButton(QStringLiteral("Start recording"), this);
    auto *stopRecordButton = new QPushButton(QStringLiteral("Stop recording"), this);
    m_count = new QLabel(QStringLiteral("0 instructions"), this);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    auto *grid = new QGridLayout;
    grid->addWidget(new QLabel(QStringLiteral("Chrome:"), this), 0, 0);
    grid->addWidget(m_chromePath, 0, 1, 1, 3);
    grid->addWidget(browseButton, 0, 4);
    grid->addWidget(m_port, 0, 5);
    grid->addWidget(m_headless, 0, 6);
    grid->addWidget(startButton, 0, 7);
    grid->addWidget(stopButton, 0, 8);

    grid->addWidget(refreshButton, 1, 0);
    grid->addWidget(m_targets, 1, 1, 1, 5);
    grid->addWidget(attachButton, 1, 6);

    grid->addWidget(new QLabel(QStringLiteral("Navigate:"), this), 2, 0);
    grid->addWidget(m_navigateUrl, 2, 1, 1, 7);
    grid->addWidget(navigateButton, 2, 8);

    grid->addWidget(new QLabel(QStringLiteral("Breakpoint:"), this), 3, 0);
    grid->addWidget(m_urlRegex, 3, 1, 1, 3);
    grid->addWidget(new QLabel(QStringLiteral("line"), this), 3, 4);
    grid->addWidget(m_line, 3, 5);
    grid->addWidget(new QLabel(QStringLiteral("col"), this), 3, 6);
    grid->addWidget(m_column, 3, 7);

    grid->addWidget(new QLabel(QStringLiteral("Script search:"), this), 4, 0);
    grid->addWidget(m_needle, 4, 1, 1, 7);

    grid->addWidget(new QLabel(QStringLiteral("Fields:"), this), 5, 0);
    grid->addWidget(m_fields, 5, 1, 1, 7);

    grid->addWidget(new QLabel(QStringLiteral("Output:"), this), 6, 0);
    grid->addWidget(m_output, 6, 1, 1, 6);
    grid->addWidget(outputButton, 6, 7);
    grid->addWidget(m_recordButton, 6, 8);
    grid->addWidget(stopRecordButton, 8, 8);
    grid->addWidget(m_count, 8, 7);

    grid->addWidget(new QLabel(QStringLiteral("Outcome:"), this), 7, 0);
    grid->addWidget(m_outcome, 7, 1, 1, 7);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(m_log, 1);

    connect(browseButton, &QPushButton::clicked, this, &RecorderPanel::browseChrome);
    connect(startButton, &QPushButton::clicked, this, &RecorderPanel::startChrome);
    connect(stopButton, &QPushButton::clicked, this, &RecorderPanel::stopChrome);
    connect(refreshButton, &QPushButton::clicked, m_launcher, &ChromeLauncher::fetchTargets);
    connect(attachButton, &QPushButton::clicked, this, &RecorderPanel::attach);
    connect(navigateButton, &QPushButton::clicked, this, &RecorderPanel::navigate);
    connect(m_recordButton, &QPushButton::clicked, this, &RecorderPanel::startRecording);
    connect(stopRecordButton, &QPushButton::clicked, this, &RecorderPanel::stopRecording);
    connect(outputButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("Output trace"), m_output->text(),
            QStringLiteral("JSONL (*.jsonl);;All files (*)"));
        if (!path.isEmpty())
            m_output->setText(path);
    });

    connect(m_launcher, &ChromeLauncher::targetsReady, this, &RecorderPanel::fillTargets);
    connect(m_launcher, &ChromeLauncher::started, this,
            [this] { appendLog(QStringLiteral("Chrome is up")); });
    connect(m_launcher, &ChromeLauncher::stopped, this,
            [this] { appendLog(QStringLiteral("Chrome stopped")); });
    connect(m_launcher, &ChromeLauncher::errorOccurred, this, &RecorderPanel::appendLog);

    connect(m_cdp, &CdpClient::connected, this,
            [this] { appendLog(QStringLiteral("attached to target")); });
    connect(m_cdp, &CdpClient::disconnected, this,
            [this] { appendLog(QStringLiteral("target disconnected")); });
    connect(m_cdp, &CdpClient::errorOccurred, this, &RecorderPanel::appendLog);

    connect(m_recorder, &Recorder::log, this, &RecorderPanel::appendLog);
    connect(m_recorder, &Recorder::recorded, this, &RecorderPanel::updateCount);
    connect(m_recorder, &Recorder::breakpointSet, this, [this] {
        appendLog(QStringLiteral("breakpoint set - navigate/reload to hit it"));
    });
    connect(m_recorder, &Recorder::finished, this, [this] {
        m_recordButton->setEnabled(true);
    });

    appendLog(QStringLiteral("Chrome: %1").arg(m_chromePath->text().isEmpty()
                                                  ? QStringLiteral("not found")
                                                  : m_chromePath->text()));
}

void RecorderPanel::browseChrome() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Chrome binary"), m_chromePath->text());
    if (!path.isEmpty())
        m_chromePath->setText(path);
}

void RecorderPanel::startChrome() {
    m_launcher->start(m_chromePath->text(), m_port->value(), m_headless->isChecked());
}

void RecorderPanel::stopChrome() {
    m_launcher->stop();
}

void RecorderPanel::attach() {
    const QString url = m_targets->currentData().toString();
    if (url.isEmpty()) {
        appendLog(QStringLiteral("no target selected"));
        return;
    }

    m_cdp->connectTo(QUrl(url));
}

void RecorderPanel::navigate() {
    if (!m_cdp->isConnected()) {
        appendLog(QStringLiteral("not attached"));
        return;
    }

    QJsonObject params;
    params.insert(QStringLiteral("url"), m_navigateUrl->text());
    m_cdp->send(QStringLiteral("Page.navigate"), params);
    appendLog(QStringLiteral("navigate %1").arg(m_navigateUrl->text()));
}

void RecorderPanel::startRecording() {
    if (!m_cdp->isConnected()) {
        appendLog(QStringLiteral("attach to a target first"));
        return;
    }

    const QString output = m_output->text();
    QDir().mkpath(QFileInfo(output).absolutePath());

    QVector<Recorder::Field> fields;
    const QStringList items = m_fields->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString item : items) {
        item = item.trimmed();
        if (item.isEmpty())
            continue;

        Recorder::Field field;
        const int equals = item.indexOf(QLatin1Char('='));
        if (equals >= 0) {
            field.name = item.left(equals).trimmed();
            field.expression = item.mid(equals + 1).trimmed();
        } else {
            field.name = item;
            field.expression = item;
        }
        if (field.name == QStringLiteral("ops"))
            field.name = QStringLiteral("args");
        if (field.name == QStringLiteral("snap"))
            field.name = QStringLiteral("regs");
        fields.append(field);
    }

    if (fields.isEmpty()) {
        fields.append({QStringLiteral("pc"), QStringLiteral("pc")});
        fields.append({QStringLiteral("op"), QStringLiteral("op")});
        fields.append({QStringLiteral("args"), QStringLiteral("ops")});
        fields.append({QStringLiteral("regs"), QStringLiteral("snap")});
    }

    if (m_recorder->start(output, fields, m_urlRegex->text(), m_line->value(),
                          m_column->value(), m_needle->text().trimmed())) {
        m_recordButton->setEnabled(false);
        m_lastSeq = 0;
        appendLog(QStringLiteral("recording started"));
    }
}

void RecorderPanel::stopRecording() {
    m_recorder->stop();
    writeSession();
}

void RecorderPanel::writeSession() {
    if (m_output->text().isEmpty())
        return;

    QJsonObject session;
    session.insert(QStringLiteral("records"), m_lastSeq);
    session.insert(QStringLiteral("trace"), QFileInfo(m_output->text()).fileName());
    session.insert(QStringLiteral("outcome"), m_outcome->text());
    session.insert(QStringLiteral("note"), QStringLiteral("recorded by lunadbg"));

    const QString path = QFileInfo(m_output->text()).absolutePath()
                         + QStringLiteral("/session.json");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        appendLog(QStringLiteral("cannot write %1").arg(path));
        return;
    }
    file.write(QJsonDocument(session).toJson(QJsonDocument::Indented));
    appendLog(QStringLiteral("wrote %1").arg(path));
}

void RecorderPanel::fillTargets(const QJsonArray &targets) {
    const QString current = m_targets->currentData().toString();
    m_targets->clear();

    for (const QJsonValue &value : targets) {
        const QJsonObject target = value.toObject();
        if (target.value(QStringLiteral("type")).toString() != QStringLiteral("page"))
            continue;

        const QString ws = target.value(QStringLiteral("webSocketDebuggerUrl")).toString();
        if (ws.isEmpty())
            continue;

        QString label = target.value(QStringLiteral("title")).toString();
        if (label.isEmpty())
            label = target.value(QStringLiteral("url")).toString();
        if (label.size() > 80)
            label = label.left(80);

        m_targets->addItem(label, ws);
        if (ws == current)
            m_targets->setCurrentIndex(m_targets->count() - 1);
    }

    appendLog(QStringLiteral("%1 page targets").arg(m_targets->count()));
}

void RecorderPanel::appendLog(const QString &text) {
    m_log->appendPlainText(text);
}

void RecorderPanel::updateCount(int seq) {
    m_lastSeq = seq;
    m_count->setText(QStringLiteral("%1 instructions").arg(seq));
}
