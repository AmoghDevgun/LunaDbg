#pragma once

#include "core/OpcodeTable.h"
#include "core/TraceRow.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QTableView;
class DisasmModel;

class DisasmPanel : public QWidget {
    Q_OBJECT

public:
    explicit DisasmPanel(QWidget *parent = nullptr);

    void setTrace(const QString &tracePath, const QVector<TraceRow> &rows);
    void loadListing(const QString &path);
    void compare();
    void highlightRow(int row);

private:
    void openListing();
    void openOpcodes();
    void autoLoadFor(const QString &tracePath);

    DisasmModel *m_model;
    QTableView *m_table;
    QLabel *m_status;
    OpcodeTable m_opcodes;
    QVector<TraceRow> m_traceRows;
};
