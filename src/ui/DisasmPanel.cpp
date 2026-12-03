#include "DisasmPanel.h"

#include "core/Disassembly.h"
#include "DisasmModel.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

static QStringList argTokens(const QString &args) {
    QString text = args.trimmed();
    if (text.startsWith(QLatin1Char('[')) && text.endsWith(QLatin1Char(']')))
        text = text.mid(1, text.size() - 2);

    QStringList tokens;
    const QStringList parts = text.split(QLatin1Char(','));
    for (const QString &part : parts) {
        const QString token = part.trimmed();
        if (!token.isEmpty())
            tokens.append(token);
    }
    return tokens;
}

DisasmPanel::DisasmPanel(QWidget *parent) : QWidget(parent) {
    m_model = new DisasmModel(this);

    auto *openListingButton = new QPushButton(QStringLiteral("Open listing..."), this);
    auto *openOpcodesButton = new QPushButton(QStringLiteral("Open opcodes..."), this);
    m_status = new QLabel(QStringLiteral("no listing loaded"), this);

    m_table = new QTableView(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setWordWrap(false);
    m_table->setTextElideMode(Qt::ElideRight);

    QHeaderView *header = m_table->horizontalHeader();
    header->setSectionResizeMode(DisasmModel::PcColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(DisasmModel::OpColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(DisasmModel::MnemonicColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(DisasmModel::ArgsColumn, QHeaderView::Interactive);
    header->setSectionResizeMode(DisasmModel::HandlerColumn, QHeaderView::Stretch);
    m_table->setColumnWidth(DisasmModel::PcColumn, 70);
    m_table->setColumnWidth(DisasmModel::OpColumn, 50);
    m_table->setColumnWidth(DisasmModel::MnemonicColumn, 90);
    m_table->setColumnWidth(DisasmModel::ArgsColumn, 260);

    QHeaderView *vertical = m_table->verticalHeader();
    vertical->setSectionResizeMode(QHeaderView::Fixed);
    vertical->setDefaultSectionSize(m_table->fontMetrics().height() + 6);

    auto *topRow = new QHBoxLayout;
    topRow->addWidget(openListingButton);
    topRow->addWidget(openOpcodesButton);
    topRow->addWidget(m_status, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(topRow);
    layout->addWidget(m_table);

    connect(openListingButton, &QPushButton::clicked, this, &DisasmPanel::openListing);
    connect(openOpcodesButton, &QPushButton::clicked, this, &DisasmPanel::openOpcodes);
}

void DisasmPanel::openListing() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open listing"), QString(),
        QStringLiteral("Listings (*.asm *.json);;All files (*)"));
    if (!path.isEmpty())
        loadListing(path);
}

void DisasmPanel::openOpcodes() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open opcode table"), QString(),
        QStringLiteral("JSON (*.json);;All files (*)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!m_opcodes.load(path, &error)) {
        m_status->setText(error);
        return;
    }

    m_model->setTable(&m_opcodes);
    compare();
}

void DisasmPanel::setTrace(const QString &tracePath, const QVector<TraceRow> &rows) {
    m_traceRows = rows;
    autoLoadFor(tracePath);
    compare();
}

void DisasmPanel::autoLoadFor(const QString &tracePath) {
    const QString dir = QFileInfo(tracePath).absolutePath();

    const QString opcodePath = dir + QStringLiteral("/opcodes.json");
    if (QFileInfo::exists(opcodePath)) {
        QString error;
        if (m_opcodes.load(opcodePath, &error))
            m_model->setTable(&m_opcodes);
    }

    const QStringList candidates = {
        dir + QStringLiteral("/program.asm"),
        dir + QStringLiteral("/program.cdp.asm"),
        dir + QStringLiteral("/disasm.asm"),
    };
    for (const QString &path : candidates) {
        if (QFileInfo::exists(path)) {
            loadListing(path);
            return;
        }
    }

    m_status->setText(QStringLiteral("no listing next to the trace"));
}

void DisasmPanel::loadListing(const QString &path) {
    QString error;
    const QVector<DisasmRow> rows = loadAsmListing(path, &error);
    if (!error.isEmpty()) {
        m_status->setText(error);
        return;
    }

    m_model->setRows(rows);
    m_model->setTable(&m_opcodes);
    m_status->setText(QStringLiteral("%1 instructions").arg(rows.size()));
    compare();
}

void DisasmPanel::compare() {
    const int disasmCount = m_model->rowCount();
    if (disasmCount == 0) {
        m_status->setText(QStringLiteral("no listing loaded"));
        m_model->setMismatchRow(-1);
        return;
    }

    if (m_traceRows.isEmpty()) {
        m_status->setText(QStringLiteral("listing: %1 instructions").arg(disasmCount));
        m_model->setMismatchRow(-1);
        return;
    }

    const int count = qMin(disasmCount, int(m_traceRows.size()));
    for (int i = 0; i < count; ++i) {
        const DisasmRow &listing = m_model->rowAt(i);
        const TraceRow &trace = m_traceRows.at(i);

        const bool samePc = listing.pc == trace.pc;
        const bool sameOp = listing.op == trace.op;
        const bool sameArgs = argTokens(listing.args) == argTokens(trace.args);

        if (!samePc || !sameOp || !sameArgs) {
            m_model->setMismatchRow(i);
            m_status->setText(QStringLiteral(
                                  "first mismatch at row %1: trace pc %2 op %3 vs listing pc %4 op %5")
                                  .arg(i)
                                  .arg(trace.pc)
                                  .arg(trace.op)
                                  .arg(listing.pc)
                                  .arg(listing.op));
            return;
        }
    }

    m_model->setMismatchRow(-1);

    if (disasmCount != m_traceRows.size()) {
        m_status->setText(QStringLiteral("listing %1 vs trace %2 (length differs)")
                              .arg(disasmCount)
                              .arg(m_traceRows.size()));
        return;
    }

    m_status->setText(QStringLiteral("decoded instructions match the trace (%1/%1)")
                          .arg(disasmCount));
}

void DisasmPanel::highlightRow(int row) {
    if (row < 0 || row >= m_model->rowCount())
        return;

    const QModelIndex index = m_model->index(row, 0);
    m_table->setCurrentIndex(index);
    m_table->scrollTo(index);
}
