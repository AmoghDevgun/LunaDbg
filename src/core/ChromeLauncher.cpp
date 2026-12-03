#include "ChromeLauncher.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QUrl>

ChromeLauncher::ChromeLauncher(QObject *parent) : QObject(parent) {
    m_process = new QProcess(this);
    m_network = new QNetworkAccessManager(this);
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(250);
    m_port = 9222;
    m_attempts = 0;
    m_ready = false;
    m_stopping = false;

    connect(m_pollTimer, &QTimer::timeout, this, &ChromeLauncher::poll);

    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        emit errorOccurred(m_process->errorString());
    });
    connect(m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        m_pollTimer->stop();
        const bool wasReady = m_ready;
        const bool wasStopping = m_stopping;
        m_ready = false;
        m_stopping = false;

        if (!wasReady && !wasStopping) {
            const QStringList lines = QString::fromUtf8(m_process->readAllStandardError())
                                          .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            if (!lines.isEmpty())
                emit errorOccurred(QStringLiteral("Chrome exited: %1").arg(lines.first()));
        }
        emit stopped();
    });
}

QString ChromeLauncher::detectChrome() {
    const QString fromEnv = qEnvironmentVariable("LUNAR_CHROME");
    if (!fromEnv.isEmpty() && QFileInfo::exists(fromEnv))
        return fromEnv;

    const QString home = QDir::homePath();
    const QStringList caches = {
        home + QStringLiteral("/.cache/ms-playwright"),
        home + QStringLiteral("/.cache/puppeteer/chrome"),
    };
    for (const QString &cache : caches) {
        QDir dir(cache);
        const QStringList entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &entry : entries) {
            const QString path = dir.filePath(entry + QStringLiteral("/chrome-linux64/chrome"));
            if (QFileInfo::exists(path))
                return path;
            const QString legacy = dir.filePath(entry + QStringLiteral("/chrome-linux/chrome"));
            if (QFileInfo::exists(legacy))
                return legacy;
        }
    }

    const QStringList candidates = {
        QStringLiteral("/opt/google/chrome/chrome"),
        QStringLiteral("/usr/bin/google-chrome"),
        QStringLiteral("/usr/bin/google-chrome-stable"),
        QStringLiteral("/usr/bin/chromium"),
        QStringLiteral("/usr/bin/chromium-browser"),
    };
    for (const QString &path : candidates) {
        if (QFileInfo::exists(path))
            return path;
    }

    return {};
}

void ChromeLauncher::start(const QString &binary, int port, bool headless) {
    stop();

    if (binary.isEmpty() || !QFileInfo::exists(binary)) {
        emit errorOccurred(QStringLiteral("Chrome binary not found"));
        return;
    }

    m_port = port;
    m_attempts = 0;
    m_ready = false;
    m_stopping = false;

    const QString profile = QDir::tempPath() + QStringLiteral("/lunadbg-chrome-")
                            + QString::number(port);
    QDir(profile).removeRecursively();

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString libs = qEnvironmentVariable("LUNAR_CHROME_LIBS");
    if (!libs.isEmpty()) {
        const QString existing = environment.value(QStringLiteral("LD_LIBRARY_PATH"));
        environment.insert(QStringLiteral("LD_LIBRARY_PATH"),
                           existing.isEmpty() ? libs : libs + QLatin1Char(':') + existing);
    }
    m_process->setProcessEnvironment(environment);

    QStringList args;
    args << QStringLiteral("--remote-debugging-port=%1").arg(port);
    args << QStringLiteral("--user-data-dir=%1").arg(profile);
    args << QStringLiteral("--no-first-run");
    args << QStringLiteral("--no-default-browser-check");
    args << QStringLiteral("--no-sandbox");
    args << QStringLiteral("--disable-dev-shm-usage");
    if (headless)
        args << QStringLiteral("--headless=new");
    args << QStringLiteral("about:blank");

    m_process->start(binary, args);
    if (!m_process->waitForStarted(3000)) {
        emit errorOccurred(QStringLiteral("failed to start Chrome: %1")
                               .arg(m_process->errorString()));
        return;
    }

    m_pollTimer->start();
}

void ChromeLauncher::stop() {
    m_pollTimer->stop();
    m_stopping = true;
    m_ready = false;

    if (m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(1500))
            m_process->kill();
    }
}

void ChromeLauncher::fetchTargets() {
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/json").arg(m_port)));
    QNetworkReply *reply = m_network->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            if (m_ready)
                emit errorOccurred(reply->errorString());
            return;
        }

        const QJsonArray targets =
            QJsonDocument::fromJson(reply->readAll()).array();
        emit targetsReady(targets);

        if (!m_ready && !targets.isEmpty()) {
            m_ready = true;
            m_pollTimer->stop();
            emit started();
        }
    });
}

void ChromeLauncher::poll() {
    if (m_attempts >= 80) {
        m_pollTimer->stop();
        emit errorOccurred(QStringLiteral("Chrome did not answer on port %1").arg(m_port));
        return;
    }

    ++m_attempts;
    fetchTargets();
}

bool ChromeLauncher::isRunning() const {
    return m_process->state() != QProcess::NotRunning;
}
