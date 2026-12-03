#pragma once

#include "core/TraceRow.h"

#include <QString>
#include <QVector>

struct DiffResult {
    bool identical;
    bool alignedByPc;
    int index;
    QString reason;
};

DiffResult diffTraces(const QVector<TraceRow> &left, const QVector<TraceRow> &right);
