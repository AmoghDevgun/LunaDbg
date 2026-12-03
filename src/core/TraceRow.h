#pragma once

#include <QString>
#include <QtGlobal>

struct TraceRow {
    int seq;
    quint64 pc;
    QString op;
    QString args;
    QString src;
    QString regs;
};
