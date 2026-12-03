#include "DisasmModel.h"

#include <QBrush>
#include <QColor>

DisasmModel::DisasmModel(QObject *parent) : QAbstractTableModel(parent) {
    m_table = nullptr;
    m_mismatch = -1;
}

int DisasmModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : int(m_rows.size());
}

int DisasmModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant DisasmModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};

    const DisasmRow &row = m_rows.at(index.row());

    if (role == Qt::BackgroundRole && index.row() == m_mismatch)
        return QBrush(QColor(255, 200, 200));

    if (role == Qt::ToolTipRole && index.column() == HandlerColumn)
        return row.handler;

    if (role != Qt::DisplayRole)
        return {};

    switch (index.column()) {
    case PcColumn:
        return row.pc;
    case OpColumn:
        return row.op;
    case MnemonicColumn:
        return m_table ? m_table->mnemonic(row.op) : QStringLiteral("op") + row.op;
    case ArgsColumn:
        return row.args;
    case HandlerColumn:
        return row.handler;
    default:
        return {};
    }
}

QVariant DisasmModel::headerData(int section, Qt::Orientation orientation,
                                 int role) const {
    if (role != Qt::DisplayRole)
        return {};

    if (orientation == Qt::Horizontal) {
        switch (section) {
        case PcColumn:
            return QStringLiteral("pc");
        case OpColumn:
            return QStringLiteral("op");
        case MnemonicColumn:
            return QStringLiteral("mnemonic");
        case ArgsColumn:
            return QStringLiteral("args");
        case HandlerColumn:
            return QStringLiteral("handler");
        default:
            return {};
        }
    }

    return section + 1;
}

void DisasmModel::setRows(QVector<DisasmRow> rows) {
    beginResetModel();
    m_rows = rows;
    m_mismatch = -1;
    endResetModel();
}

void DisasmModel::setTable(OpcodeTable *table) {
    m_table = table;
    if (!m_rows.isEmpty())
        emit dataChanged(index(0, MnemonicColumn),
                         index(int(m_rows.size()) - 1, MnemonicColumn),
                         {Qt::DisplayRole});
}

void DisasmModel::setMismatchRow(int row) {
    m_mismatch = row;
    if (m_rows.isEmpty())
        return;

    emit dataChanged(index(0, 0), index(int(m_rows.size()) - 1, ColumnCount - 1),
                     {Qt::BackgroundRole});
}

const DisasmRow &DisasmModel::rowAt(int row) const {
    return m_rows.at(row);
}
