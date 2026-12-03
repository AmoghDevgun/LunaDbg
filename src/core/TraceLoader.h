#pragma once

#include "core/TraceRow.h"

#include <QString>
#include <QVector>

QVector<TraceRow> loadTraceFile(const QString &path, QString *error = nullptr);
