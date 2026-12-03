#pragma once

#include "core/Disassembly.h"
#include "core/OpcodeTable.h"

#include <QAbstractTableModel>
#include <QVector>

class DisasmModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column { PcColumn, OpColumn, MnemonicColumn, ArgsColumn, HandlerColumn, ColumnCount };

    explicit DisasmModel(QObject *parent = nullptr);

    void setRows(QVector<DisasmRow> rows);
    void setTable(OpcodeTable *table);
    void setMismatchRow(int row);
    const DisasmRow &rowAt(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

private:
    QVector<DisasmRow> m_rows;
    OpcodeTable *m_table;
    int m_mismatch;
};
