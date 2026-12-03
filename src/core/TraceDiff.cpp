#include "core/TraceDiff.h"

static QString keyWithPc(const TraceRow &row) {
    return QStringLiteral("%1|%2|%3")
        .arg(QString::number(row.pc), row.op, row.args);
}

static QString keyWithoutPc(const TraceRow &row) {
    return QStringLiteral("%1|%2").arg(row.op, row.args);
}

static int firstMismatch(const QVector<TraceRow> &left, const QVector<TraceRow> &right,
                         bool usePc) {
    const int count = qMin(left.size(), right.size());
    for (int i = 0; i < count; ++i) {
        const QString a = usePc ? keyWithPc(left.at(i)) : keyWithoutPc(left.at(i));
        const QString b = usePc ? keyWithPc(right.at(i)) : keyWithoutPc(right.at(i));
        if (a != b)
            return i;
    }
    return left.size() == right.size() ? -1 : count;
}

DiffResult diffTraces(const QVector<TraceRow> &left, const QVector<TraceRow> &right) {
    DiffResult result;
    result.identical = false;
    result.alignedByPc = true;
    result.index = -1;

    int index = firstMismatch(left, right, true);

    if (index < 0) {
        result.identical = true;
        result.reason = QStringLiteral("traces are identical");
        return result;
    }

    if (index < qMin(left.size(), right.size())) {
        const TraceRow &a = left.at(index);
        const TraceRow &b = right.at(index);
        if (a.pc != b.pc && a.op == b.op && a.args == b.args) {
            result.alignedByPc = false;
            index = firstMismatch(left, right, false);
            if (index < 0) {
                result.identical = true;
                result.reason = QStringLiteral("identical apart from pc (different build)");
                return result;
            }
        }
    }

    result.index = index;
    if (index >= qMin(left.size(), right.size()))
        result.reason = QStringLiteral("length differs at the end");
    else
        result.reason = QStringLiteral("first divergence at row %1").arg(index);

    return result;
}
