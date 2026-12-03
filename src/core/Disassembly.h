#pragma once

#include <QString>
#include <QVector>

struct DisasmRow {
    QString address;
    quint64 pc;
    QString op;
    QString args;
    QString handler;
};

QVector<DisasmRow> loadAsmListing(const QString &path, QString *error = nullptr);
