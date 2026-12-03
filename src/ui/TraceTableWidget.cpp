#include "TraceTableWidget.h"

#include "TraceTableModel.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QTableView>

void configureTraceTable(QTableView *table) {
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideRight);

    QHeaderView *header = table->horizontalHeader();
    header->setSectionResizeMode(TraceTableModel::SeqColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TraceTableModel::PcColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TraceTableModel::OpColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(TraceTableModel::ArgsColumn, QHeaderView::Stretch);

    table->setColumnWidth(TraceTableModel::SeqColumn, 60);
    table->setColumnWidth(TraceTableModel::PcColumn, 70);
    table->setColumnWidth(TraceTableModel::OpColumn, 50);

    QHeaderView *vertical = table->verticalHeader();
    vertical->setSectionResizeMode(QHeaderView::Fixed);
    vertical->setDefaultSectionSize(table->fontMetrics().height() + 6);
}
