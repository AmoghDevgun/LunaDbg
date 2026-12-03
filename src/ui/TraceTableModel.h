#pragma once

#include "core/TraceRow.h"

#include <QAbstractTableModel>
#include <QString>
#include <QVector>

class TraceTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    using Row = TraceRow;

    enum Column { SeqColumn, PcColumn, OpColumn, ArgsColumn, ColumnCount };

    explicit TraceTableModel(QVector<Row> rows, QObject *parent = nullptr);

    void setRows(QVector<Row> rows);
    void setHighlightRow(int row);
    const Row &rowAt(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

private:
    QVector<Row> m_rows;
    int m_highlight;
};
