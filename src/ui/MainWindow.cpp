#include "MainWindow.h"

#include "TraceTableModel.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTableView>
#include <QTextStream>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QStringList>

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

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(m_table);
    splitter->addWidget(m_details);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    setCentralWidget(splitter);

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

    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(openAction);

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