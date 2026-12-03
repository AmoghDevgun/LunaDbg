#include "TraceTableModel.h"

#include <QBrush>
#include <QColor>

TraceTableModel::TraceTableModel(QVector<Row> rows, QObject *parent)
    : QAbstractTableModel(parent) {
    m_rows = rows;
    m_highlight = -1;
}

int TraceTableModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : int(m_rows.size());
}

int TraceTableModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant TraceTableModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};

    if (role == Qt::BackgroundRole && index.row() == m_highlight)
        return QBrush(QColor(255, 200, 200));

    if (role != Qt::DisplayRole)
        return {};

    const Row &row = m_rows.at(index.row());

    switch (index.column()) {
    case SeqColumn:
        return row.seq;
    case PcColumn:
        return QString::number(row.pc);
    case OpColumn:
        return row.op;
    case ArgsColumn:
        return row.args;
    default:
        return {};
    }
}

QVariant TraceTableModel::headerData(int section, Qt::Orientation orientation,
                                     int role) const {
    if (role != Qt::DisplayRole)
        return {};

    if (orientation == Qt::Horizontal) {
        switch (section) {
        case SeqColumn:
            return QStringLiteral("seq");
        case PcColumn:
            return QStringLiteral("pc");
        case OpColumn:
            return QStringLiteral("op");
        case ArgsColumn:
            return QStringLiteral("args");
        default:
            return {};
        }
    }

    return section + 1;
}

void TraceTableModel::setRows(QVector<Row> rows) {
    beginResetModel();
    m_rows = rows;
    m_highlight = -1;
    endResetModel();
}

void TraceTableModel::setHighlightRow(int row) {
    m_highlight = row;
    if (m_rows.isEmpty())
        return;

    emit dataChanged(index(0, 0), index(int(m_rows.size()) - 1, ColumnCount - 1),
                     {Qt::BackgroundRole});
}

const TraceTableModel::Row &TraceTableModel::rowAt(int row) const {
    return m_rows.at(row);
}
