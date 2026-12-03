#include "core/TraceLoader.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

static TraceRow makeRow(const QJsonObject &obj, int index) {
    TraceRow row;

    row.seq = obj.value(QStringLiteral("seq")).toInt(index);
    row.pc = quint64(obj.value(QStringLiteral("pc")).toInt());
    row.op = QString::number(obj.value(QStringLiteral("op")).toInt());

    QJsonArray argArray = obj.value(QStringLiteral("args")).toArray();
    if (argArray.isEmpty())
        argArray = obj.value(QStringLiteral("ops")).toArray();

    QStringList args;
    for (const QJsonValue &value : argArray) {
        if (value.isString())
            args.append(value.toString());
        else
            args.append(QString::number(value.toInt()));
    }
    row.args = QStringLiteral("[%1]").arg(args.join(QStringLiteral(", ")));

    row.src = obj.value(QStringLiteral("src")).toString();

    QStringList regs;
    const QJsonObject regObject = obj.value(QStringLiteral("regs")).toObject();
    for (auto it = regObject.begin(); it != regObject.end(); ++it) {
        regs.append(QStringLiteral("%1=%2")
                        .arg(it.key(), it.value().toVariant().toString()));
    }
    row.regs = regs.join(QStringLiteral("  "));

    return row;
}

static bool isInstruction(const QJsonObject &obj) {
    if (obj.contains(QStringLiteral("t")))
        return obj.value(QStringLiteral("t")).toString() == QStringLiteral("ins");
    return obj.contains(QStringLiteral("op"));
}

static QVector<TraceRow> parseRecords(const QJsonArray &records) {
    QVector<TraceRow> rows;
    int index = 0;
    for (const QJsonValue &value : records) {
        const QJsonObject obj = value.toObject();
        if (!isInstruction(obj))
            continue;
        rows.append(makeRow(obj, index));
        ++index;
    }
    return rows;
}

QVector<TraceRow> loadTraceFile(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return {};
    }

    const QByteArray data = file.readAll();
    const QByteArray trimmed = data.trimmed();

    if (trimmed.startsWith('{')) {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(trimmed, &parseError);
        if (parseError.error == QJsonParseError::NoError && document.isObject()) {
            const QJsonObject root = document.object();
            if (root.contains(QStringLiteral("trace")))
                return parseRecords(root.value(QStringLiteral("trace")).toArray());
        }
    }

    QVector<TraceRow> rows;
    int index = 0;
    const QList<QByteArray> lines = data.split('\n');
    for (const QByteArray &line : lines) {
        const QByteArray text = line.trimmed();
        if (text.isEmpty())
            continue;

        const QJsonObject obj = QJsonDocument::fromJson(text).object();
        if (!isInstruction(obj))
            continue;
        rows.append(makeRow(obj, index));
        ++index;
    }

    return rows;
}
