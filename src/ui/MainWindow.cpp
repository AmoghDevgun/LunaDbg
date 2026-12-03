#include "MainWindow.h"

#include "TraceTableModel.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTableView>
#include <QTextStream>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("lunadbg");
    resize(1200, 800);

    m_model = new TraceTableModel(QVector<TraceTableModel::Row>(), this);

    m_table = new QTableView(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    
    m_details = new QPlainTextEdit(this);
    m_details->setReadOnly(true);
    m_details->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_details->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_details->setPlainText(QStringLiteral("no trace loaded"));

    m_token = new QPlainTextEdit(this);
    m_token->setReadOnly(true);
    m_token->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_token->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_token->setPlainText(QStringLiteral("no token loaded"));

    auto *rightTabs = new QTabWidget(this);
    rightTabs->addTab(m_details, QStringLiteral("Details"));
    rightTabs->addTab(m_token, QStringLiteral("Token"));

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(m_table);
    splitter->addWidget(rightTabs);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);

    auto *central = new QWidget(this);
    auto *outer = new QVBoxLayout(central);

    auto *filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel(QStringLiteral("Filter:"), central));
    m_filter = new QLineEdit(central);
    m_filter->setPlaceholderText(QStringLiteral("pc, op, args, or source"));
    filterRow->addWidget(m_filter);
    auto *findButton = new QPushButton(QStringLiteral("Find next"), central);
    filterRow->addWidget(findButton);

    outer->addLayout(filterRow);
    outer->addWidget(splitter);
    setCentralWidget(central);

    connect(m_filter, &QLineEdit::returnPressed, this, &MainWindow::findNext);
    connect(findButton, &QPushButton::clicked, this, &MainWindow::findNext);

    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex &current) {
                if (!current.isValid())
                    return;
                statusBar()->showMessage(
                    QStringLiteral("seq %1").arg(
                        m_model->index(current.row(), TraceTableModel::SeqColumn).data().toInt()));
                showRow(current.row());
            });

    auto *openAction = new QAction(QStringLiteral("&Open trace..."), this);
    auto *first = new QAction(QStringLiteral("&First"), this);
    auto *last = new QAction(QStringLiteral("&Last"), this);
    auto *previous = new QAction(QStringLiteral("&Previous"), this);
    auto *next = new QAction(QStringLiteral("&Next"), this);
    
    first->setShortcut(QKeySequence(QStringLiteral("Ctrl+Home")));
    last->setShortcut(QKeySequence(QStringLiteral("Ctrl+End")));
    previous->setShortcut(QKeySequence(QStringLiteral("F7")));
    next->setShortcut(QKeySequence(QStringLiteral("F8")));

    connect(first, &QAction::triggered, this, [this] { gotoRow(0); });
    connect(last, &QAction::triggered, this, [this] { gotoRow(m_model->rowCount() - 1); });
    connect(previous, &QAction::triggered, this, [this] { step(-1); });
    connect(next, &QAction::triggered, this, [this] { step(1); });

    connect(openAction, &QAction::triggered, this, &MainWindow::openTrace);

    auto *openTokenAction = new QAction(QStringLiteral("Open &token..."), this);
    connect(openTokenAction, &QAction::triggered, this, &MainWindow::openToken);

    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(openAction);
    fileMenu->addAction(openTokenAction);

    auto *navigateMenu = menuBar()->addMenu(QStringLiteral("&Navigate"));
    navigateMenu->addAction(first);
    navigateMenu->addAction(last);
    navigateMenu->addAction(previous);
    navigateMenu->addAction(next);

    addAction(first);
    addAction(last);
    addAction(previous);
    addAction(next);

    statusBar()->showMessage(QStringLiteral("no trace loaded"));
}

void MainWindow::openTrace() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open trace"), QString(),
        QStringLiteral("JSONL (*.jsonl);;All files (*)"));
    if (path.isEmpty())
        return;

    loadTrace(path);
}

void MainWindow::loadTrace(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("lunadbg"),
                             QStringLiteral("Cannot open %1").arg(path));
        return;
    }

    QVector<TraceTableModel::Row> rows;
    QTextStream in(&file);

    while (!in.atEnd()) {
        const QByteArray line = in.readLine().toUtf8();
        if (line.trimmed().isEmpty())
            continue;

        const QJsonObject obj = QJsonDocument::fromJson(line).object();
        if (obj.value(QStringLiteral("t")).toString() != QStringLiteral("ins"))
            continue;

        QStringList args;
        const QJsonArray argArray = obj.value(QStringLiteral("args")).toArray();
        for (const QJsonValue &value : argArray)
            args.append(QString::number(value.toInt()));

        QStringList regs;
        const QJsonObject regObject = obj.value(QStringLiteral("regs")).toObject();
        for (auto it = regObject.begin(); it != regObject.end(); ++it) {
            regs.append(QStringLiteral("%1=%2")
                            .arg(it.key(), it.value().toVariant().toString()));
        }

        rows.append({obj.value(QStringLiteral("seq")).toInt(),
                     quint64(obj.value(QStringLiteral("pc")).toInt()),
                     QString::number(obj.value(QStringLiteral("op")).toInt()),
                     QStringLiteral("[%1]").arg(args.join(QStringLiteral(", "))),
                     obj.value(QStringLiteral("src")).toString(),
                     regs.join(QStringLiteral("  "))});
    }

    m_model->setRows(rows);
    setWindowTitle(QStringLiteral("lunadbg - %1").arg(QFileInfo(path).fileName()));
    statusBar()->showMessage(QStringLiteral("%1 instructions").arg(int(rows.size())));

    const QString tokenPath = QFileInfo(path).absolutePath() + QStringLiteral("/token.txt");
    if (QFile::exists(tokenPath))
        loadToken(tokenPath);
}

void MainWindow::showRow(int row) {
    if (row < 0 || row >= m_model->rowCount())
        return;

    const TraceTableModel::Row &r = m_model->rowAt(row);

    QStringList lines;
    lines.append(QStringLiteral("seq:  %1").arg(r.seq));
    lines.append(QStringLiteral("pc:   %1").arg(r.pc));
    lines.append(QStringLiteral("op:   %1").arg(r.op));
    lines.append(QStringLiteral("args: %1").arg(r.args));
    if (!r.regs.isEmpty())
        lines.append(QStringLiteral("regs: %1").arg(r.regs));
    lines.append(QString());
    lines.append(r.src);

    m_details->setPlainText(lines.join(QStringLiteral("\n")));
}

void MainWindow::gotoRow(int row) {
    const int count = m_model->rowCount();
    if (count == 0)
        return;

    if (row < 0)
        row = 0;
    if (row >= count)
        row = count - 1;

    const QModelIndex index = m_model->index(row, 0);
    m_table->setCurrentIndex(index);
    m_table->scrollTo(index);
}

void MainWindow::step(int num) {
    const int count = m_model->rowCount();
    if (count == 0 || num == 0)
        return;

    int current = m_table->selectionModel()->currentIndex().row();
    if (current < 0)
        current = num > 0 ? -1 : count;

    gotoRow(current + num);
}
void MainWindow::findNext() {
    const QString needle = m_filter->text().trimmed();
    const int count = m_model->rowCount();
    if (needle.isEmpty() || count == 0)
        return;

    int start = m_table->selectionModel()->currentIndex().row();
    if (start < 0)
        start = -1;

    for (int i = 1; i <= count; ++i) {
        const int row = (start + i) % count;
        if (rowMatches(row, needle)) {
            gotoRow(row);
            statusBar()->showMessage(
                QStringLiteral("match at seq %1").arg(m_model->rowAt(row).seq));
            return;
        }
    }

    statusBar()->showMessage(QStringLiteral("no match for %1").arg(needle));
}

bool MainWindow::rowMatches(int row, const QString &text) const {
    const TraceTableModel::Row &r = m_model->rowAt(row);
    return QString::number(r.pc).contains(text, Qt::CaseInsensitive)
           || r.op.contains(text, Qt::CaseInsensitive)
           || r.args.contains(text, Qt::CaseInsensitive)
           || r.src.contains(text, Qt::CaseInsensitive);
}

void MainWindow::openToken() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open token"), QString(),
        QStringLiteral("Token (*.txt);;All files (*)"));
    if (path.isEmpty())
        return;

    loadToken(path);
}

void MainWindow::loadToken(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("lunadbg"),
                             QStringLiteral("Cannot open %1").arg(path));
        return;
    }

    const QByteArray text = file.readAll().trimmed();

    QByteArray body;
    for (char c : text) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
            || c == '-' || c == '_' || c == '=')
            body.append(c);
    }
    body.replace('-', '+');
    body.replace('_', '/');
    while (body.size() % 4 != 0)
        body.append('=');

    const QByteArray bytes = QByteArray::fromBase64(body);

    QString dump;
    for (int offset = 0; offset < bytes.size(); offset += 16) {
        QString hex;
        QString ascii;
        for (int i = 0; i < 16; ++i) {
            if (offset + i < bytes.size()) {
                const uchar b = uchar(bytes.at(offset + i));
                hex.append(QStringLiteral("%1 ").arg(b, 2, 16, QLatin1Char('0')));
                ascii.append(b >= 32 && b < 127 ? QChar(b) : QLatin1Char('.'));
            } else {
                hex.append(QStringLiteral("   "));
                ascii.append(QLatin1Char(' '));
            }
            if (i == 7)
                hex.append(QLatin1Char(' '));
        }
        dump.append(QStringLiteral("%1  %2 |%3|\n")
                        .arg(offset, 8, 16, QLatin1Char('0'))
                        .arg(hex)
                        .arg(ascii));
    }

    const QString summary =
        QStringLiteral("file:       %1\n"
                       "encoded:    %2 chars\n"
                       "decoded:    %3 bytes\n"
                       "provenance: none recorded\n\n")
            .arg(QFileInfo(path).fileName())
            .arg(text.size())
            .arg(bytes.size());

    m_token->setPlainText(summary + dump);
}
