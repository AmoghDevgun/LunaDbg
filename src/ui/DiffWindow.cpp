#include "DiffWindow.h"

#include "core/TraceDiff.h"
#include "core/TraceLoader.h"
#include "TraceTableModel.h"
#include "TraceTableWidget.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStringList>
#include <QTableView>
#include <QVBoxLayout>

DiffWindow::DiffWindow(QWidget *parent) : QWidget(parent) {
    setWindowTitle(QStringLiteral("lunadbg - compare traces"));

    m_leftModel = new TraceTableModel(QVector<TraceRow>(), this);
    m_rightModel = new TraceTableModel(QVector<TraceRow>(), this);

    m_leftTable = new QTableView(this);
    m_leftTable->setModel(m_leftModel);
    configureTraceTable(m_leftTable);
    m_leftTable->setMinimumWidth(200);

    m_rightTable = new QTableView(this);
    m_rightTable->setModel(m_rightModel);
    configureTraceTable(m_rightTable);
    m_rightTable->setMinimumWidth(200);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(m_leftTable);
    splitter->addWidget(m_rightTable);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>{600, 600});

    m_details = new QPlainTextEdit(this);
    m_details->setReadOnly(true);
    m_details->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_details->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_details->setMaximumHeight(180);

    auto *leftButton = new QPushButton(QStringLiteral("Open left..."), this);
    auto *rightButton = new QPushButton(QStringLiteral("Open right..."), this);
    m_leftLabel = new QLabel(QStringLiteral("left: none"), this);
    m_rightLabel = new QLabel(QStringLiteral("right: none"), this);

    auto *topRow = new QHBoxLayout;
    topRow->addWidget(leftButton);
    topRow->addWidget(m_leftLabel, 1);
    topRow->addWidget(rightButton);
    topRow->addWidget(m_rightLabel, 1);

    auto *jumpButton = new QPushButton(QStringLiteral("Jump to first divergence"), this);
    m_status = new QLabel(QStringLiteral("load two traces to compare"), this);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->addWidget(jumpButton);
    bottomRow->addWidget(m_status, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(topRow);
    layout->addWidget(splitter, 1);
    layout->addWidget(m_details);
    layout->addLayout(bottomRow);

    connect(leftButton, &QPushButton::clicked, this, &DiffWindow::openLeft);
    connect(rightButton, &QPushButton::clicked, this, &DiffWindow::openRight);
    connect(jumpButton, &QPushButton::clicked, this, &DiffWindow::jumpToDivergence);
    connect(m_leftTable->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex &current) {
                if (!current.isValid())
                    return;
                showRow(current.row());
                if (current.row() < m_rightModel->rowCount())
                    m_rightTable->setCurrentIndex(m_rightModel->index(current.row(), 0));
            });

    m_divergence = -1;
}

void DiffWindow::openLeft() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open left trace"), QString(),
        QStringLiteral("Traces (*.jsonl *.json);;All files (*)"));
    if (!path.isEmpty())
        loadLeft(path);
}

void DiffWindow::openRight() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open right trace"), QString(),
        QStringLiteral("Traces (*.jsonl *.json);;All files (*)"));
    if (!path.isEmpty())
        loadRight(path);
}

void DiffWindow::loadLeft(const QString &path) {
    QString error;
    m_leftRows = loadTraceFile(path, &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("lunadbg"), error);
        return;
    }

    m_leftModel->setRows(m_leftRows);
    m_leftLabel->setText(QStringLiteral("left: %1 (%2)")
                             .arg(QFileInfo(path).fileName())
                             .arg(int(m_leftRows.size())));
    compare();
}

void DiffWindow::loadRight(const QString &path) {
    QString error;
    m_rightRows = loadTraceFile(path, &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("lunadbg"), error);
        return;
    }

    m_rightModel->setRows(m_rightRows);
    m_rightLabel->setText(QStringLiteral("right: %1 (%2)")
                              .arg(QFileInfo(path).fileName())
                              .arg(int(m_rightRows.size())));
    compare();
}

void DiffWindow::compare() {
    if (m_leftRows.isEmpty() || m_rightRows.isEmpty()) {
        m_status->setText(QStringLiteral("load two traces to compare"));
        return;
    }

    const DiffResult result = diffTraces(m_leftRows, m_rightRows);
    m_divergence = result.identical ? -1 : result.index;

    m_leftModel->setHighlightRow(m_divergence);
    m_rightModel->setHighlightRow(m_divergence);

    QString text = result.reason;
    if (!result.alignedByPc)
        text += QStringLiteral(" (aligned by op/args)");
    m_status->setText(text);

    if (m_divergence >= 0) {
        showRow(m_divergence);
        jumpToDivergence();
    }
}

void DiffWindow::jumpToDivergence() {
    if (m_divergence < 0) {
        m_status->setText(QStringLiteral("no divergence to jump to"));
        return;
    }

    if (m_divergence < m_leftModel->rowCount()) {
        const QModelIndex index = m_leftModel->index(m_divergence, 0);
        m_leftTable->setCurrentIndex(index);
        m_leftTable->scrollTo(index);
    }
    if (m_divergence < m_rightModel->rowCount()) {
        const QModelIndex index = m_rightModel->index(m_divergence, 0);
        m_rightTable->setCurrentIndex(index);
        m_rightTable->scrollTo(index);
    }
}

void DiffWindow::showRow(int row) {
    if (row < 0)
        return;

    QStringList lines;
    lines.append(QStringLiteral("LEFT"));
    lines.append(formatRow(m_leftRows, row));
    lines.append(QString());
    lines.append(QStringLiteral("RIGHT"));
    lines.append(formatRow(m_rightRows, row));

    m_details->setPlainText(lines.join(QStringLiteral("\n")));
}

QString DiffWindow::formatRow(const QVector<TraceRow> &rows, int row) const {
    if (row < 0 || row >= rows.size())
        return QStringLiteral("(missing)");

    const TraceRow &r = rows.at(row);
    QStringList lines;
    lines.append(QStringLiteral("seq:  %1").arg(r.seq));
    lines.append(QStringLiteral("pc:   %1").arg(r.pc));
    lines.append(QStringLiteral("op:   %1").arg(r.op));
    lines.append(QStringLiteral("args: %1").arg(r.args));
    if (!r.regs.isEmpty())
        lines.append(QStringLiteral("regs: %1").arg(r.regs));
    lines.append(r.src);
    return lines.join(QStringLiteral("\n"));
}
